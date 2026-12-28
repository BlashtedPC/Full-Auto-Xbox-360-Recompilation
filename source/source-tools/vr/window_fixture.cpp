#define WIN32_LEAN_AND_MEAN
#include <windows.h>
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,PWSTR,int) {
    WNDCLASSW wc{};
    wc.lpfnWndProc=[](HWND w,UINT m,WPARAM p,LPARAM l)->LRESULT {
        if(m==WM_DESTROY) {PostQuitMessage(0);return 0;}
        return DefWindowProcW(w,m,p,l);
    };
    wc.hInstance=app; wc.lpszClassName=L"VRSmokeFixture";
    if(!RegisterClassW(&wc)) return 1;
    HWND w=CreateWindowW(wc.lpszClassName,L"Full Auto VR smoke fixture (not a game)",
       WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,640,480,nullptr,nullptr,app,nullptr);
    if(!w) return 1;
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0) DispatchMessageW(&msg);
    return 0;
}
