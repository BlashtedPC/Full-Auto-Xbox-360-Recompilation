#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <d3d11_4.h>
#include <dxgi1_2.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <openxr/openxr.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr_platform.h>
#include "pointer_model.h"
#include "profiles.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <stdexcept>
#include <thread>
#include <vector>
namespace w=winrt;
namespace cap=w::Windows::Graphics::Capture;
namespace dx=w::Windows::Graphics::DirectX;
using namespace std::chrono_literals;
static std::atomic<bool> quitting=false;
BOOL WINAPI signalStop(DWORD evt) {
    if(evt!=CTRL_C_EVENT && evt!=CTRL_BREAK_EVENT) return FALSE;
    quitting.store(true); return TRUE;
}
void xrcheck(XrResult r,const char* what) {
    if(XR_FAILED(r)) throw std::runtime_error(std::string(what)+" (OpenXR "+std::to_string(r)+")");
}
#define CHECK(expr) xrcheck((expr),#expr)
struct Target {
    DWORD pid;
    HWND window=nullptr;
    static BOOL CALLBACK find(HWND h,LPARAM context) {
        auto& t=*reinterpret_cast<Target*>(context);
        DWORD p=0; GetWindowThreadProcessId(h,&p);
        RECT r{};
        if(p!=t.pid || !IsWindowVisible(h) || GetWindow(h,GW_OWNER) ||
            !GetClientRect(h,&r) || r.right<320 || r.bottom<200) return TRUE;
        t.window=h; return FALSE;
    }
    explicit Target(DWORD process):pid(process) {
        w::handle h{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid)};
        wchar_t path[4096]{}; DWORD len=DWORD(std::size(path));
        if(!h || !QueryFullProcessImageNameW(h.get(),0,path,&len))
            throw std::runtime_error("Couldn't query that process. Start Full Auto before running the VR helper.");
        auto name=std::filesystem::path(path).filename().wstring();
        if(_wcsicmp(name.c_str(),L"full_auto.exe")!=0)
            throw std::runtime_error("The specified process is not the Full Auto game.");
        // The game starts this helper before its window opens.
        for(int wait=0;wait<450 && !window && WaitForSingleObject(h.get(),100)==WAIT_TIMEOUT;++wait)
            EnumWindows(find,reinterpret_cast<LPARAM>(this));
        if(!window) throw std::runtime_error("Couldn't find the Full Auto game window.");
    }
    bool alive() const {
        DWORD p=0; GetWindowThreadProcessId(window,&p);
        return p==pid;
    }
    bool receiving() const { return alive() && IsWindowVisible(window) && !IsIconic(window) && GetForegroundWindow()==window; }
    bool crop(UINT w,UINT h,D3D11_BOX& b) const {
        RECT frame{}, client{}; POINT pt{};
        if(FAILED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof frame)) ||
            !GetClientRect(window,&client) || !ClientToScreen(window,&pt)) return false;
        const LONG x=pt.x-frame.left,y=pt.y-frame.top;
        // If Windows is between two resize sizes, drop this frame rather than aiming at stale pixels.
        if(x<0 || y<0 || client.right<=0 || client.bottom<=0 ||
           x+client.right>LONG(w) || y+client.bottom>LONG(h)) return false;
        b={UINT(x),UINT(y),0,UINT(x+client.right),UINT(y+client.bottom),1};
        return true;
    }
};
struct Capture {
    cap::GraphicsCaptureItem item{nullptr};
    cap::Direct3D11CaptureFramePool pool{nullptr};
    cap::GraphicsCaptureSession session{nullptr};
    dx::Direct3D11::IDirect3DDevice win_device{nullptr};
    w::Windows::Graphics::SizeInt32 size{};
    explicit Capture(ID3D11Device* dev, HWND target) {
        if(!cap::GraphicsCaptureSession::IsSupported()) throw std::runtime_error("Windows Graphics Capture is unavailable.");
        auto f=w::get_activation_factory<cap::GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
        w::check_hresult(f->CreateForWindow(target,w::guid_of<cap::GraphicsCaptureItem>(),w::put_abi(item)));
        w::com_ptr<IDXGIDevice> dxgi;
        w::check_hresult(dev->QueryInterface(dxgi.put()));
        w::com_ptr<::IInspectable> inspect;
        w::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(),inspect.put()));
        win_device=inspect.as<dx::Direct3D11::IDirect3DDevice>();
        size=item.Size();
        pool=cap::Direct3D11CaptureFramePool::CreateFreeThreaded(win_device,dx::DirectXPixelFormat::B8G8R8A8UIntNormalized,2,size);
        session=pool.CreateCaptureSession(item);
        if (w::Windows::Foundation::Metadata::ApiInformation::IsPropertyPresent(
                L"Windows.Graphics.Capture.GraphicsCaptureSession",L"IsCursorCaptureEnabled"))
            session.IsCursorCaptureEnabled(false);
        session.StartCapture();
    }
    ~Capture() { try { if(session) session.Close(); if(pool) pool.Close(); } catch(...) {} }
    cap::Direct3D11CaptureFrame next() {
        auto frame=pool.TryGetNextFrame();
        if(!frame) return nullptr;
        auto now=frame.ContentSize();
        if(now.Width<=0 || now.Height<=0) return nullptr;
        if(now.Width!=size.Width || now.Height!=size.Height) {
            frame.Close(); size=now;
            pool.Recreate(win_device,dx::DirectXPixelFormat::B8G8R8A8UIntNormalized,2,size);
            return nullptr;
        }
        return frame;
    }
};
enum class Mode { controller, hands, gaze };
struct VR {
    static constexpr float screen_z=-1.8f, width=2.0f;
    XrInstance app=XR_NULL_HANDLE;
    XrSystemId system=XR_NULL_SYSTEM_ID;
    XrSession session=XR_NULL_HANDLE;
    XrSpace local=XR_NULL_HANDLE;
    XrActionSet actions=XR_NULL_HANDLE;
    XrAction aim=XR_NULL_HANDLE,select=XR_NULL_HANDLE,back=XR_NULL_HANDLE;
    XrPath hands[2]{};
    XrSpace rays[2]{};
    XrSwapchain chain=XR_NULL_HANDLE;
    std::vector<XrSwapchainImageD3D11KHR> images;
    w::com_ptr<ID3D11Device> dev;
    w::com_ptr<ID3D11DeviceContext> ctx;
    w::com_ptr<ID3D11DeviceContext1> ctx1;
    w::com_ptr<ID3D11Texture2D> latest;
    int px{},py{}, ribbonHeight{}, hintHand=1;
    bool backHeld[2]{true,true},backDown=false;
    XrTime backRelease{};
    XrPath renderedProfile=XR_NULL_PATH;
    int renderedHint=-1;
    std::vector<uint32_t> ribbon;
    static constexpr LPARAM EscapeDown=1|(LPARAM(1)<<16);
    static constexpr LPARAM EscapeUp=EscapeDown|(LPARAM(3)<<30);
    bool running=false, focused=false;
    XrEnvironmentBlendMode blend=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    pointer::Click click;
    int lock=-1;
    bool previous_held[2]{true,true};
    bool gaze_down=false;
    XrTime gaze_release{};
    LPARAM last_pos{};
    HWND game;
    DWORD game_pid;
    Mode mode;
    XrHandTrackerEXT trackers[2]{};
    PFN_xrDestroyHandTrackerEXT destroyTracker{};
    PFN_xrLocateHandJointsEXT locateHand{};
    XrAction eye=XR_NULL_HANDLE;
    XrSpace eyeSpace=XR_NULL_HANDLE;
    pointer::Dwell dwell;
    explicit VR(HWND h,Mode m,int dwell_ms):game(h),mode(m),dwell(dwell_ms) { GetWindowThreadProcessId(game,&game_pid); }
    ~VR() {
        release();
        if(chain) xrDestroySwapchain(chain);
        for(auto tracker:trackers) if(tracker) destroyTracker(tracker);
        if(eyeSpace) xrDestroySpace(eyeSpace);
        for(auto r:rays) if(r) xrDestroySpace(r);
        if(local) xrDestroySpace(local);
        if(session) xrDestroySession(session);
        if(actions) xrDestroyActionSet(actions);
        if(app) xrDestroyInstance(app);
    }
    XrPath path(const char* s) { XrPath p{}; CHECK(xrStringToPath(app,s,&p)); return p; }
    void init() {
        std::vector<const char*> exts{XR_KHR_D3D11_ENABLE_EXTENSION_NAME};
        uint32_t extCount=0;
        CHECK(xrEnumerateInstanceExtensionProperties(nullptr,0,&extCount,nullptr));
        std::vector<XrExtensionProperties> props(extCount,{XR_TYPE_EXTENSION_PROPERTIES});
        CHECK(xrEnumerateInstanceExtensionProperties(nullptr,extCount,&extCount,props.data()));
        auto enable=[&](const char* name) {
            if(std::none_of(props.begin(),props.end(),[&](const auto& p){return !strcmp(p.extensionName,name);}))
                return false;
            if(std::none_of(exts.begin(),exts.end(),[&](const char* p){return !strcmp(p,name);})) exts.push_back(name);
            return true;
        };
        const char* requested=mode==Mode::hands?XR_EXT_HAND_TRACKING_EXTENSION_NAME:
            (mode==Mode::gaze?XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME:nullptr);
        if(requested && !enable(requested)) {
            std::fprintf(stderr,"Runtime does not expose %s. Switching to controller mode.\n",requested);
            mode=Mode::controller;
        }
        for(const auto& profile:vr::profiles) if(profile.extension) enable(profile.extension);
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy_s(ci.applicationInfo.applicationName,"Full Auto (2006) VR Screen");
        strcpy_s(ci.applicationInfo.engineName,"Full Auto VR Screen");
        ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
        ci.enabledExtensionCount=uint32_t(exts.size()); ci.enabledExtensionNames=exts.data();
        CHECK(xrCreateInstance(&ci,&app));
        XrSystemGetInfo sys{XR_TYPE_SYSTEM_GET_INFO};
        sys.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        CHECK(xrGetSystem(app,&sys,&system));
        XrSystemHandTrackingPropertiesEXT handProps{XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT};
        XrSystemEyeGazeInteractionPropertiesEXT eyeProps{XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
        XrSystemProperties sysProps{XR_TYPE_SYSTEM_PROPERTIES};
        if(mode==Mode::hands) sysProps.next=&handProps;
        if(mode==Mode::gaze) sysProps.next=&eyeProps;
        CHECK(xrGetSystemProperties(app,system,&sysProps));
        if(mode==Mode::hands && !handProps.supportsHandTracking) {
            std::fputs("This headset/runtime doesn't support hand tracking. Switching to controller mode.\n",stderr);
            mode=Mode::controller;
        }
        if(mode==Mode::gaze && !eyeProps.supportsEyeGazeInteraction) {
            std::fputs("This headset/runtime doesn't support eye tracking. Switching to controller mode.\n",stderr);
            mode=Mode::controller;
        }
        uint32_t n=0;
        CHECK(xrEnumerateEnvironmentBlendModes(app,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,0,&n,nullptr));
        std::vector<XrEnvironmentBlendMode> modes(n);
        CHECK(xrEnumerateEnvironmentBlendModes(app,system,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,n,&n,modes.data()));
        if(std::find(modes.begin(),modes.end(),blend)==modes.end())
            throw std::runtime_error("This headset runtime doesn't support opaque virtual-screen mode.");
        PFN_xrGetD3D11GraphicsRequirementsKHR req{};
        CHECK(xrGetInstanceProcAddr(app,"xrGetD3D11GraphicsRequirementsKHR",reinterpret_cast<PFN_xrVoidFunction*>(&req)));
        XrGraphicsRequirementsD3D11KHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
        CHECK(req(app,system,&requirements));
        w::com_ptr<IDXGIFactory1> factory;
        w::check_hresult(CreateDXGIFactory1(__uuidof(IDXGIFactory1),factory.put_void()));
        w::com_ptr<IDXGIAdapter1> adapter; bool matched=false;
        for(UINT i=0;factory->EnumAdapters1(i,adapter.put())==S_OK;++i) {
            DXGI_ADAPTER_DESC1 a{}; w::check_hresult(adapter->GetDesc1(&a));
            if(a.AdapterLuid.HighPart==requirements.adapterLuid.HighPart &&
               a.AdapterLuid.LowPart==requirements.adapterLuid.LowPart) { matched=true; break; }
            adapter=nullptr;
        }
        if(!matched) throw std::runtime_error("Cannot find the headset runtime's GPU.");
        D3D_FEATURE_LEVEL level;
        w::check_hresult(D3D11CreateDevice(adapter.get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,
                  D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,dev.put(),&level,ctx.put()));
        if(level<requirements.minFeatureLevel) throw std::runtime_error("The headset runtime requires a higher D3D feature level.");
        ctx1=ctx.as<ID3D11DeviceContext1>();
        XrGraphicsBindingD3D11KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};
        binding.device=dev.get();
        XrSessionCreateInfo si{XR_TYPE_SESSION_CREATE_INFO,&binding}; si.systemId=system;
        CHECK(xrCreateSession(app,&si,&session));
        XrReferenceSpaceCreateInfo ri{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        ri.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL; ri.poseInReferenceSpace.orientation.w=1;
        CHECK(xrCreateReferenceSpace(session,&ri,&local));
        hands[0]=path("/user/hand/left"); hands[1]=path("/user/hand/right");
        XrActionSetCreateInfo s{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy_s(s.actionSetName,"full_auto_screen"); strcpy_s(s.localizedActionSetName,"Full Auto screen");
        CHECK(xrCreateActionSet(app,&s,&actions));
        auto create=[&](const char* name,const char* label,XrActionType type,XrAction* out,bool perHand=true) {
            XrActionCreateInfo a{XR_TYPE_ACTION_CREATE_INFO};
            strcpy_s(a.actionName,name); strcpy_s(a.localizedActionName,label);
            a.actionType=type; if(perHand) { a.countSubactionPaths=2; a.subactionPaths=hands; }
            CHECK(xrCreateAction(actions,&a,out));
        };
        create("aim","Point",XR_ACTION_TYPE_POSE_INPUT,&aim);
        create("select","Click",XR_ACTION_TYPE_FLOAT_INPUT,&select);
        create("back","Back or pause",XR_ACTION_TYPE_BOOLEAN_INPUT,&back);
        for(const auto& profile:vr::profiles) {
            if(profile.extension && std::none_of(exts.begin(),exts.end(),
                [&](const char* p){return !strcmp(p,profile.extension);})) continue;
            std::vector<XrActionSuggestedBinding> b;
            auto bind=[&](XrAction action,const char* hand,const char* component) {
                if(component) b.push_back({action,path((std::string("/user/hand/")+hand+"/input/"+component).c_str())});
            };
            bind(aim,"left","aim/pose"); bind(aim,"right","aim/pose");
            bind(select,"left",profile.select); bind(select,"right",profile.select);
            bind(back,"left",profile.leftBack); bind(back,"right",profile.rightBack);
            XrInteractionProfileSuggestedBinding p{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            p.interactionProfile=path(profile.path); p.countSuggestedBindings=uint32_t(b.size()); p.suggestedBindings=b.data();
            const auto result=xrSuggestInteractionProfileBindings(app,&p);
            // Runtime families needn't implement every vendor profile.
            if(result!=XR_ERROR_PATH_UNSUPPORTED) xrcheck(result,"xrSuggestInteractionProfileBindings");
        }
        if(mode==Mode::gaze) {
            create("gaze","Eye aim",XR_ACTION_TYPE_POSE_INPUT,&eye,false);
            XrActionSuggestedBinding b{eye,path("/user/eyes_ext/input/gaze_ext/pose")};
            XrInteractionProfileSuggestedBinding p{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
            p.interactionProfile=path("/interaction_profiles/ext/eye_gaze_interaction");
            p.countSuggestedBindings=1; p.suggestedBindings=&b;
            CHECK(xrSuggestInteractionProfileBindings(app,&p));
            XrActionSpaceCreateInfo a{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            a.action=eye; a.poseInActionSpace.orientation.w=1;
            CHECK(xrCreateActionSpace(session,&a,&eyeSpace));
        }
        if(mode==Mode::hands) {
            PFN_xrCreateHandTrackerEXT createTracker{};
            CHECK(xrGetInstanceProcAddr(app,"xrCreateHandTrackerEXT",reinterpret_cast<PFN_xrVoidFunction*>(&createTracker)));
            CHECK(xrGetInstanceProcAddr(app,"xrDestroyHandTrackerEXT",reinterpret_cast<PFN_xrVoidFunction*>(&destroyTracker)));
            CHECK(xrGetInstanceProcAddr(app,"xrLocateHandJointsEXT",reinterpret_cast<PFN_xrVoidFunction*>(&locateHand)));
            for(int i=0;i<2;++i) {
                XrHandTrackerCreateInfoEXT h{XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT};
                h.hand=i?XR_HAND_RIGHT_EXT:XR_HAND_LEFT_EXT; h.handJointSet=XR_HAND_JOINT_SET_DEFAULT_EXT;
                CHECK(createTracker(session,&h,&trackers[i]));
            }
        }
        XrSessionActionSetsAttachInfo aa{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        aa.countActionSets=1; aa.actionSets=&actions;
        CHECK(xrAttachSessionActionSets(session,&aa));
        for(int i=0;i<2;++i) {
            XrActionSpaceCreateInfo a{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            a.action=aim; a.subactionPath=hands[i]; a.poseInActionSpace.orientation.w=1;
            CHECK(xrCreateActionSpace(session,&a,&rays[i]));
        }
    }
    void release() {
        dwell.reset();
        previous_held[0]=previous_held[1]=true;
        DWORD owner=0; GetWindowThreadProcessId(game,&owner);
        if((click.clear()==pointer::Click::release || gaze_down) && owner==game_pid)
            PostMessageW(game,WM_LBUTTONUP,0,last_pos);
        if(backDown && owner==game_pid) PostMessageW(game,WM_KEYUP,VK_ESCAPE,EscapeUp);
        backDown=false; backHeld[0]=backHeld[1]=true;
        gaze_down=false; lock=-1;
    }
    void events() {
        XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
        XrResult r;
        while((r=xrPollEvent(app,&e))==XR_SUCCESS) {
            if(e.type==XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) renderedHint=-1;
            if(e.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) { quitting=true; return; }
            if(e.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                auto ev=reinterpret_cast<XrEventDataSessionStateChanged*>(&e);
                focused=ev->state==XR_SESSION_STATE_FOCUSED;
                if(!focused) release();
                if(ev->state==XR_SESSION_STATE_READY && !running) {
                    XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};
                    b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    CHECK(xrBeginSession(session,&b)); running=true;
                } else if(ev->state==XR_SESSION_STATE_STOPPING && running) {
                    CHECK(xrEndSession(session)); running=false;
                } else if(ev->state==XR_SESSION_STATE_EXITING || ev->state==XR_SESSION_STATE_LOSS_PENDING)
                    quitting=true;
            }
            e=XrEventDataBuffer{XR_TYPE_EVENT_DATA_BUFFER};
        }
        xrcheck(r,"xrPollEvent");
    }
    void resize(int x,int y) {
        if(chain && px==x && py==y) return;
        if(chain) { CHECK(xrDestroySwapchain(chain)); chain=XR_NULL_HANDLE; }
        latest=nullptr;
        uint32_t n=0;
        CHECK(xrEnumerateSwapchainFormats(session,0,&n,nullptr));
        std::vector<int64_t> formats(n);
        CHECK(xrEnumerateSwapchainFormats(session,n,&n,formats.data()));
        auto fmt=std::find(formats.begin(),formats.end(),DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
        if(fmt==formats.end()) fmt=std::find(formats.begin(),formats.end(),DXGI_FORMAT_B8G8R8A8_UNORM);
        if(fmt==formats.end()) throw std::runtime_error("OpenXR runtime lacks a compatible BGRA8 virtual-screen format.");
        XrSwapchainCreateInfo s{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        s.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        ribbonHeight=std::clamp(x/20,26,68);
        ribbon.clear(); renderedHint=-1;
        s.format=*fmt; s.sampleCount=1; s.width=x; s.height=y+ribbonHeight;
        s.faceCount=s.mipCount=s.arraySize=1;
        CHECK(xrCreateSwapchain(session,&s,&chain));
        CHECK(xrEnumerateSwapchainImages(chain,0,&n,nullptr));
        images.assign(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
        CHECK(xrEnumerateSwapchainImages(chain,n,&n,reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())));
        D3D11_TEXTURE2D_DESC d{};
        d.Width=x; d.Height=y; d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        w::check_hresult(dev->CreateTexture2D(&d,nullptr,latest.put()));
        px=x; py=y;
    }
    std::optional<pointer::UV> control(const Target& target,XrTime t,float height) {
        if(!focused || !target.receiving()) { release(); return {}; }
        RECT client{};
        if(!GetClientRect(game,&client) || client.right!=px || client.bottom!=py) {release();return {};}
        XrActiveActionSet active{actions,XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO}; sync.countActiveActionSets=1; sync.activeActionSets=&active;
        auto r=xrSyncActions(session,&sync);
        if(r==XR_SESSION_NOT_FOCUSED) {release();return {};}
        xrcheck(r,"xrSyncActions");
        if(mode==Mode::gaze) {
            XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO}; g.action=eye;
            XrActionStatePose a{XR_TYPE_ACTION_STATE_POSE}; CHECK(xrGetActionStatePose(session,&g,&a));
            std::optional<pointer::UV> uv;
            if(a.isActive) {
                XrSpaceLocation l{XR_TYPE_SPACE_LOCATION}; CHECK(xrLocateSpace(eyeSpace,local,t,&l));
                const auto required=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_ORIENTATION_VALID_BIT|
                    XR_SPACE_LOCATION_POSITION_TRACKED_BIT|XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
                if((l.locationFlags&required)==required) {
                    auto v=l.pose.position; auto q=l.pose.orientation;
                    uv=pointer::project({v.x,v.y,v.z},{q.x,q.y,q.z,q.w},screen_z,width,height);
                }
            }
            const bool fire=dwell.step(uv,t/1000000,px,py);
            if(gaze_down && (t>=gaze_release || !uv)) {
                PostMessageW(game,WM_LBUTTONUP,0,last_pos);
                gaze_down=false;
            }
            if(uv && !gaze_down) {
                last_pos=MAKELPARAM(int(uv->u*px),int(uv->v*py));
                moveTo(0);
                if(fire) {
                    PostMessageW(game,WM_LBUTTONDOWN,MK_LBUTTON,last_pos);
                    gaze_down=true; gaze_release=t+50000000;
                }
            }
            return uv;
        }
        if(mode==Mode::controller) {
            if(backDown && t>=backRelease) {
                PostMessageW(game,WM_KEYUP,VK_ESCAPE,EscapeUp);
                backDown=false;
            }
            bool request=false;
            for(int i=0;i<2;++i) {
                XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO}; g.action=back; g.subactionPath=hands[i];
                XrActionStateBoolean b{XR_TYPE_ACTION_STATE_BOOLEAN}; CHECK(xrGetActionStateBoolean(session,&g,&b));
                if(b.isActive && b.currentState && !backHeld[i]) request=true;
                backHeld[i]=!b.isActive || b.currentState;
            }
            if(request && !backDown) {
                if(click.clear()==pointer::Click::release) PostMessageW(game,WM_LBUTTONUP,0,last_pos);
                lock=-1;
                PostMessageW(game,WM_KEYDOWN,VK_ESCAPE,EscapeDown);
                backDown=true; backRelease=t+50000000;
            }
            if(backDown) return {};
        }
        struct H { bool sampled{}, held{}; std::optional<pointer::UV> hit; } h[2];
        for(int i=0;i<2;++i) {
            if(mode==Mode::hands) {
                XrHandJointsLocateInfoEXT loc{XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT}; loc.baseSpace=local; loc.time=t;
                XrHandJointLocationEXT points[XR_HAND_JOINT_COUNT_EXT]{};
                XrHandJointLocationsEXT hand{XR_TYPE_HAND_JOINT_LOCATIONS_EXT};
                hand.jointCount=XR_HAND_JOINT_COUNT_EXT; hand.jointLocations=points;
                CHECK(locateHand(trackers[i],&loc,&hand));
                const auto index=points[XR_HAND_JOINT_INDEX_TIP_EXT];
                const auto thumb=points[XR_HAND_JOINT_THUMB_TIP_EXT];
                const auto proximal=points[XR_HAND_JOINT_INDEX_PROXIMAL_EXT];
                const auto mask=XR_SPACE_LOCATION_POSITION_VALID_BIT|XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
                if(!hand.isActive || (index.locationFlags&mask)!=mask || (thumb.locationFlags&mask)!=mask ||
                   (proximal.locationFlags&mask)!=mask) continue;
                const auto p=index.pose.position,b=proximal.pose.position,q=thumb.pose.position;
                h[i].sampled=true;
                const float d=std::hypot(p.x-q.x,p.y-q.y,p.z-q.z);
                h[i].held=d < ((lock==i && click.down)?0.032f:0.022f);
                h[i].hit=pointer::project_ray({b.x,b.y,b.z},{p.x-b.x,p.y-b.y,p.z-b.z},screen_z,width,height);
                continue;
            }
            XrActionStateGetInfo g{XR_TYPE_ACTION_STATE_GET_INFO};
            g.action=select; g.subactionPath=hands[i];
            XrActionStateFloat s{XR_TYPE_ACTION_STATE_FLOAT};
            CHECK(xrGetActionStateFloat(session,&g,&s));
            if(!s.isActive) continue;
            h[i].sampled=true; h[i].held=s.currentState >= ((lock==i && click.down)?0.65f:0.82f);
            g.action=aim;
            XrActionStatePose a{XR_TYPE_ACTION_STATE_POSE}; CHECK(xrGetActionStatePose(session,&g,&a));
            if(!a.isActive) continue;
            XrSpaceLocation p{XR_TYPE_SPACE_LOCATION}; CHECK(xrLocateSpace(rays[i],local,t,&p));
            const auto required=XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT |
              XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
            if((p.locationFlags&required)!=required) continue;
            auto v=p.pose.position; auto q=p.pose.orientation;
            h[i].hit=pointer::project({v.x,v.y,v.z},{q.x,q.y,q.z,q.w},screen_z,width,height);
        }
        const bool rise[2]{h[0].sampled&&h[0].held&&!previous_held[0],h[1].sampled&&h[1].held&&!previous_held[1]};
        for(int i=0;i<2;++i) previous_held[i]=!h[i].sampled||h[i].held;
        int which=lock>=0?lock:((h[1].hit && rise[1])?1:((h[0].hit && rise[0])?0:(h[1].hit?1:0)));
        auto uv=h[which].hit;
        if(uv) hintHand=which;
        const bool was_down=click.down;
        pointer::Click::Event ev=pointer::Click::none;
        if(was_down) ev=click.step(uv.has_value(),h[which].sampled&&h[which].held);
        else if(uv && rise[which]) { click.armed=true; ev=click.step(true,true); }
        if(uv) {
            last_pos=MAKELPARAM(int(uv->u*px),int(uv->v*py));
            moveTo((click.down && ev!=pointer::Click::press)?MK_LBUTTON:0);
        }
        if(ev==pointer::Click::press) { PostMessageW(game,WM_LBUTTONDOWN,MK_LBUTTON,last_pos); lock=which; }
        if(ev==pointer::Click::release) { PostMessageW(game,WM_LBUTTONUP,0,last_pos); lock=-1; }
        return uv;
    }
    // The game reads the desktop cursor as well as the window message, so move
    // both. The cursor is only touched while the game is the active window.
    void moveTo(WPARAM buttons) {
        POINT pt{GET_X_LPARAM(last_pos),GET_Y_LPARAM(last_pos)};
        if(GetForegroundWindow()==game && ClientToScreen(game,&pt)) SetCursorPos(pt.x,pt.y);
        PostMessageW(game,WM_MOUSEMOVE,buttons,last_pos);
    }
    std::wstring localizedComponent(XrAction action,int hand) {
        XrBoundSourcesForActionEnumerateInfo query{XR_TYPE_BOUND_SOURCES_FOR_ACTION_ENUMERATE_INFO};
        query.action=action;
        uint32_t count=0;
        if(XR_FAILED(xrEnumerateBoundSourcesForAction(session,&query,0,&count,nullptr)) || count>64) return {};
        std::vector<XrPath> paths(count);
        if(XR_FAILED(xrEnumerateBoundSourcesForAction(session,&query,count,&count,paths.data()))) return {};
        const std::string_view prefix=hand?"/user/hand/right/":"/user/hand/left/";
        for(auto source:paths) {
            char binding[XR_MAX_PATH_LENGTH]{}; uint32_t bytes=0;
            if(XR_FAILED(xrPathToString(app,source,sizeof binding,&bytes,binding))) continue;
            if(!std::string_view(binding).starts_with(prefix)) continue;
            XrInputSourceLocalizedNameGetInfo request{XR_TYPE_INPUT_SOURCE_LOCALIZED_NAME_GET_INFO};
            request.sourcePath=source;
            request.whichComponents=XR_INPUT_SOURCE_LOCALIZED_NAME_COMPONENT_BIT;
            char label[96]{};
            if(XR_FAILED(xrGetInputSourceLocalizedName(session,&request,sizeof label,&bytes,label)) ||
               bytes<2 || bytes>64) continue;
            wchar_t wide[64]{};
            if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,label,-1,wide,64)) continue;
            // Avoid squeezing the ribbon with a complete sentence from a driver.
            if(wcslen(wide)>20 || wcschr(wide,L'\n') || wcschr(wide,L'\r')) continue;
            return wide;
        }
        return {};
    }
    void makeRibbon() {
        XrPath active=XR_NULL_PATH;
        const vr::Profile* profile=nullptr;
        int hand=hintHand;
        if(mode==Mode::controller && focused) {
            XrInteractionProfileState state{XR_TYPE_INTERACTION_PROFILE_STATE};
            CHECK(xrGetCurrentInteractionProfile(session,hands[hand],&state));
            active=state.interactionProfile;
            if(!active) {
                hand=1-hand;
                CHECK(xrGetCurrentInteractionProfile(session,hands[hand],&state));
                active=state.interactionProfile;
            }
            if(active) {
                char name[XR_MAX_PATH_LENGTH]{}; uint32_t n=0;
                CHECK(xrPathToString(app,active,sizeof name,&n,name));
                profile=vr::find(name);
            }
        }
        if(!ribbon.empty() && active==renderedProfile && hand==renderedHint) return;
        renderedProfile=active; renderedHint=hand;
        std::wstring selectName,backName;
        if(mode==Mode::controller && active) {
            selectName=localizedComponent(select,hand);
            backName=localizedComponent(back,hand);
            if(backName.empty() && profile==&vr::profiles[0] && !hand) backName=localizedComponent(back,1);
        }
        paintRibbon(profile,hand,selectName,backName);
    }
    void paintRibbon(const vr::Profile* profile,int hand,const std::wstring& selectName={},
                     const std::wstring& backName={}) {
        BITMAPINFO bmi{}; bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth=px; bmi.bmiHeader.biHeight=-ribbonHeight;
        bmi.bmiHeader.biPlanes=1; bmi.bmiHeader.biBitCount=32; bmi.bmiHeader.biCompression=BI_RGB;
        void* data=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        if(!dc) throw std::runtime_error("Unable to initialize VR button glyphs.");
        HBITMAP bitmap=CreateDIBSection(dc,&bmi,DIB_RGB_COLORS,&data,nullptr,0);
        if(!bitmap) { DeleteDC(dc); throw std::runtime_error("Unable to allocate VR button glyphs."); }
        const HGDIOBJ oldBitmap=SelectObject(dc,bitmap);
        const auto font=CreateFontW(-(ribbonHeight*44/100),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
            DEFAULT_PITCH,L"Segoe UI");
        const HGDIOBJ oldFont=font?SelectObject(dc,font):nullptr;
        std::fill_n(static_cast<uint32_t*>(data),size_t(px)*ribbonHeight,0x00161925u);
        SetBkMode(dc,TRANSPARENT);
        int x=std::max(8,ribbonHeight/3);
        auto draw=[&](const wchar_t* label,bool key) {
            SIZE size{}; const int n=int(wcslen(label));
            GetTextExtentPoint32W(dc,label,n,&size);
            const int y=(ribbonHeight-size.cy)/2;
            if(key) {
                HGDIOBJ pen=SelectObject(dc,GetStockObject(DC_PEN));
                HGDIOBJ brush=SelectObject(dc,GetStockObject(DC_BRUSH));
                SetDCPenColor(dc,RGB(139,184,249)); SetDCBrushColor(dc,RGB(35,56,89));
                RoundRect(dc,x,y-3,x+size.cx+12,ribbonHeight-y+3,10,10);
                SelectObject(dc,pen); SelectObject(dc,brush);
            }
            SetTextColor(dc,key?RGB(230,241,255):RGB(212,221,241));
            TextOutW(dc,x+(key?6:0),y,label,n);
            x+=size.cx+(key?18:12);
        };
        if(mode==Mode::hands) { draw(L"HANDS",false); draw(L"PINCH",true); draw(L"Select",false); }
        else if(mode==Mode::gaze) { draw(L"EYE GAZE",false); draw(L"DWELL",true); draw(L"Hold gaze to select",false); }
        else if(profile) {
            draw(profile->family,false); draw(selectName.empty()?profile->selectGlyph:selectName.c_str(),true); draw(L"Select",false);
            const auto* backKey=hand?profile->rightBackGlyph:profile->leftBackGlyph;
            // Touch has right-hand B only, including when pointing with left.
            if(backKey || profile==&vr::profiles[0]) {
                draw(backName.empty()?(backKey?backKey:L"R B"):backName.c_str(),true); draw(L"Back / Pause",false);
            }
        } else {
            draw(L"VR CONTROLLER",false);
            if(!selectName.empty()) { draw(selectName.c_str(),true); draw(L"Select",false); }
            else draw(L"Point and select",false);
            if(!backName.empty()) { draw(backName.c_str(),true); draw(L"Back / Pause",false); }
        }
        GdiFlush();
        auto* begin=static_cast<uint32_t*>(data);
        ribbon.assign(begin,begin+size_t(px)*ribbonHeight);
        for(auto& color:ribbon) color|=0xFF000000u;
        if(oldFont) SelectObject(dc,oldFont);
        if(font) DeleteObject(font);
        SelectObject(dc,oldBitmap); DeleteObject(bitmap); DeleteDC(dc);
    }
    void frame(Capture& capture,const Target& target) {
        XrFrameWaitInfo wi{XR_TYPE_FRAME_WAIT_INFO}; XrFrameState fs{XR_TYPE_FRAME_STATE};
        CHECK(xrWaitFrame(session,&wi,&fs));
        XrFrameBeginInfo bi{XR_TYPE_FRAME_BEGIN_INFO}; CHECK(xrBeginFrame(session,&bi));
        XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD}, hints{XR_TYPE_COMPOSITION_LAYER_QUAD};
        const XrCompositionLayerBaseHeader* layers[]{
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad),
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&hints)};
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO}; end.displayTime=fs.predictedDisplayTime;
        end.environmentBlendMode=blend;
        if(fs.shouldRender) {
            if(auto f=capture.next()) {
                auto surf=f.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
                w::com_ptr<ID3D11Texture2D> tex;
                w::check_hresult(surf->GetInterface(__uuidof(ID3D11Texture2D),tex.put_void()));
                D3D11_TEXTURE2D_DESC desc{};
                tex->GetDesc(&desc); D3D11_BOX box{};
                if(target.crop(std::min(desc.Width,UINT(f.ContentSize().Width)),std::min(desc.Height,UINT(f.ContentSize().Height)),box)) {
                    resize(box.right-box.left,box.bottom-box.top);
                    ctx->CopySubresourceRegion(latest.get(),0,0,0,0,tex.get(),0,&box);
                }
            }
            if(chain) {
                const float height=width*float(py)/float(px);
                const auto uv=control(target,fs.predictedDisplayTime,height);
                XrSwapchainImageAcquireInfo a{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO}; uint32_t n=0;
                CHECK(xrAcquireSwapchainImage(chain,&a,&n));
                XrSwapchainImageWaitInfo w{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO}; w.timeout=XR_INFINITE_DURATION;
                CHECK(xrWaitSwapchainImage(chain,&w));
                ctx->CopySubresourceRegion(images[n].texture,0,0,0,0,latest.get(),0,nullptr);
                makeRibbon();
                const D3D11_BOX ribbonBox{0,UINT(py),0,UINT(px),UINT(py+ribbonHeight),1};
                ctx->UpdateSubresource(images[n].texture,0,&ribbonBox,ribbon.data(),px*sizeof(uint32_t),0);
                if(uv) {
                    w::com_ptr<ID3D11RenderTargetView> view;
                    w::check_hresult(dev->CreateRenderTargetView(images[n].texture,nullptr,view.put()));
                    const LONG x=LONG(uv->u*px),y=LONG(uv->v*py);
                    auto line=[&](int l,int t,int r,int b) {
                        return D3D11_RECT{std::max<LONG>(0,x+l),std::max<LONG>(0,y+t),
                            std::min<LONG>(px,x+r),std::min<LONG>(py,y+b)};
                    };
                    const D3D11_RECT outer[]{line(-10,-2,11,3),line(-2,-10,3,11)};
                    const D3D11_RECT inner[]{line(-8,-1,9,2),line(-1,-8,2,9)};
                    const FLOAT black[]{0,0,0,1},white[]{1,1,1,1};
                    ctx1->ClearView(view.get(),black,outer,2);
                    ctx1->ClearView(view.get(),white,inner,2);
                }
                XrSwapchainImageReleaseInfo rr{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
                CHECK(xrReleaseSwapchainImage(chain,&rr));
                quad.space=local; quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH;
                quad.pose.orientation.w=1; quad.pose.position.z=screen_z;
                quad.size={width,height};
                quad.subImage.swapchain=chain; quad.subImage.imageRect={{0,0},{px,py}};
                hints=quad;
                const float hintHeight=width*float(ribbonHeight)/float(px);
                hints.pose.position.y=-(height+hintHeight)/2;
                hints.size.height=hintHeight;
                hints.subImage.imageRect={{0,py},{px,ribbonHeight}};
                end.layerCount=2; end.layers=layers;
            }
        } else release();
        CHECK(xrEndFrame(session,&end));
    }
};

int doctor(Mode mode) {
    struct Instance {
        XrInstance value=XR_NULL_HANDLE;
        ~Instance() {if(value) xrDestroyInstance(value);}
    } instance;
    uint32_t n=0;
    auto result=xrEnumerateInstanceExtensionProperties(nullptr,0,&n,nullptr);
    if(result==XR_ERROR_RUNTIME_UNAVAILABLE) {
        std::fputs("No active Windows OpenXR runtime. Start Meta Horizon Link / Air Link or SteamVR, connect your headset, and set that app as the active OpenXR runtime.\n",stderr);
        return 3;
    }
    xrcheck(result,"xrEnumerateInstanceExtensionProperties");
    std::vector<XrExtensionProperties> props(n,{XR_TYPE_EXTENSION_PROPERTIES});
    CHECK(xrEnumerateInstanceExtensionProperties(nullptr,n,&n,props.data()));
    auto has=[&](const char* name) {return std::any_of(props.begin(),props.end(),[&](auto& p){return !strcmp(p.extensionName,name);});};
    std::vector<const char*> extensions{XR_KHR_D3D11_ENABLE_EXTENSION_NAME};
    if(!has(extensions[0])) {
        std::fputs("The active OpenXR runtime doesn't provide the Windows D3D11 extension Full Auto VR needs. Try another Windows runtime.\n",stderr);
        return 4;
    }
    auto optional=mode==Mode::hands?XR_EXT_HAND_TRACKING_EXTENSION_NAME:
        (mode==Mode::gaze?XR_EXT_EYE_GAZE_INTERACTION_EXTENSION_NAME:nullptr);
    if(optional && has(optional)) extensions.push_back(optional);
    XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(ci.applicationInfo.applicationName,"Full Auto (2006) VR Screen");
    ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
    ci.enabledExtensionCount=uint32_t(extensions.size()); ci.enabledExtensionNames=extensions.data();
    CHECK(xrCreateInstance(&ci,&instance.value));
    XrInstanceProperties runtime{XR_TYPE_INSTANCE_PROPERTIES};
    CHECK(xrGetInstanceProperties(instance.value,&runtime));
    XrSystemId system=XR_NULL_SYSTEM_ID;
    XrSystemGetInfo sys{XR_TYPE_SYSTEM_GET_INFO}; sys.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    result=xrGetSystem(instance.value,&sys,&system);
    if(result==XR_ERROR_FORM_FACTOR_UNAVAILABLE || result==XR_ERROR_FORM_FACTOR_UNSUPPORTED) {
        std::fprintf(stderr,"OpenXR runtime %s is active, but no compatible headset is available. Connect your PC VR headset first.\n",runtime.runtimeName);
        return 5;
    }
    xrcheck(result,"xrGetSystem");
    XrSystemHandTrackingPropertiesEXT hands{XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT};
    XrSystemEyeGazeInteractionPropertiesEXT gaze{XR_TYPE_SYSTEM_EYE_GAZE_INTERACTION_PROPERTIES_EXT};
    XrSystemProperties sysProps{XR_TYPE_SYSTEM_PROPERTIES};
    if(extensions.size()>1) {
        if(mode==Mode::hands) sysProps.next=&hands;
        if(mode==Mode::gaze) sysProps.next=&gaze;
    }
    CHECK(xrGetSystemProperties(instance.value,system,&sysProps));
    std::printf("OpenXR runtime: %s. Headset system: %s.\n",runtime.runtimeName,sysProps.systemName);
    if((mode==Mode::hands && !hands.supportsHandTracking) || (mode==Mode::gaze && !gaze.supportsEyeGazeInteraction))
        std::puts("The selected tracking mode isn't available through this connection; Full Auto VR will use controllers.");
    return 0;
}
int wmain(int argc,wchar_t** argv) {
    if(argc>=2 && argc<=3 && !wcscmp(argv[1],L"--doctor")) {
        Mode mode=Mode::controller;
        if(argc==3 && !wcscmp(argv[2],L"--hands")) mode=Mode::hands;
        else if(argc==3 && !wcscmp(argv[2],L"--gaze")) mode=Mode::gaze;
        else if(argc==3) return 2;
        try {return doctor(mode);}
        catch(const std::exception& e) {std::fprintf(stderr,"%s\n",e.what()); return 1;}
    }
    if(argc<3 || argc>5 || wcscmp(argv[1],L"--pid")) {
        std::puts("Usage: FullAutoVrScreen --pid <Full Auto game process ID> [--hands | --gaze <dwell-ms>]\n"
            "Use --doctor to check your PC OpenXR runtime and headset.\n"
            "Start Full Auto in a visible window and connect an OpenXR headset to this PC first.");
        return argc==1?0:2;
    }
    wchar_t* tail=nullptr;
    const auto pid=wcstoul(argv[2],&tail,10);
    if(!pid || *tail) return 2;
    Mode mode=Mode::controller; int dwell_ms=1250;
    if(argc==4 && !wcscmp(argv[3],L"--hands")) mode=Mode::hands;
    else if(argc==5 && !wcscmp(argv[3],L"--gaze")) {
        mode=Mode::gaze;
        auto value=wcstol(argv[4],&tail,10);
        if(*tail || value<750 || value>5000) {
            std::fputs("Choose a gaze dwell time from 750 to 5000 milliseconds.\n",stderr); return 2;
        }
        dwell_ms=int(value);
    } else if(argc!=3) return 2;
    try {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        SetConsoleCtrlHandler(signalStop,TRUE);
        w::init_apartment(w::apartment_type::multi_threaded);
        Target target{pid};
        const auto guardName=std::wstring(L"Local\\FullAuto-Recomp-VR-Window-")+std::to_wstring(pid);
        w::handle guard{CreateMutexW(nullptr,FALSE,guardName.c_str())};
        if(GetLastError()==ERROR_ALREADY_EXISTS) { std::puts("Full Auto VR is already open for this game."); return 0; }
        if(!guard) throw std::runtime_error("Unable to reserve the selected Full Auto VR session.");
        VR vr{target.window,mode,dwell_ms}; vr.init();
        Capture capture{vr.dev.get(),target.window};
        std::puts("Focus Full Auto on the desktop and use the pointer inside the headset. Ctrl+C in this console exits.");
        if(vr.mode==Mode::hands) std::puts("Point your index finger to aim and pinch thumb to index finger to click.");
        if(vr.mode==Mode::gaze) std::printf("Eye dwell is on. Hold a steady gaze for %d ms to click. Move away before clicking again.\n",dwell_ms);
        if(vr.mode==Mode::controller) std::puts("Point a controller and squeeze its trigger to click.");
        while(!quitting && target.alive()) {
            vr.events();
            if(quitting) break;
            if(vr.running) vr.frame(capture,target);
            else std::this_thread::sleep_for(20ms);
        }
        return 0;
    } catch(const w::hresult_error& e) {
        std::fwprintf(stderr,L"%ls\n",e.message().c_str());
    } catch(const std::exception& e) {
        std::fprintf(stderr,"%s\n",e.what());
    }
    return 1;
}
