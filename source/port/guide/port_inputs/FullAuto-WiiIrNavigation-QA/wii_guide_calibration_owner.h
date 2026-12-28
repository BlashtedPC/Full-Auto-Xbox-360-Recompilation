#pragma once
#include "windows_ir_selection.h"
#include "wii_ir_menu_session.h"
#include "wii_ir_calibration_flow.h"
#include "wii_ir_applied_calibration.h"
#include "wii_ir_protected_file.h"

namespace full_auto::wii {
class WiiGuideCalibrationOwner {
 public:
  using Status=WiiIrCalibrationFlow::Status;
  bool RefreshDriver(){return selector_.Attach();}
  auto Describe(std::uint32_t choice)const {return selector_.Get(choice);}
  bool Begin(std::uint32_t choice,std::uint64_t owner,std::uint64_t title,bool foreground){
    const auto selected=selector_.Get(choice);
    if(!selected||!flow_.Begin(selected->route,owner,title,true,foreground))return false;
    route_=selected->route;owner_=owner;title_=title;collecting_=true;return true;
  }
  void Stop(){
    collecting_=false;route_={};owner_=title_=0;flow_.Cancel();
  }
  Status Pump(std::uint64_t owner,std::uint64_t title,std::uint64_t now,bool focused,
              bool popup_visible,bool confirm) {
    auto selected=selector_.Get(static_cast<std::uint32_t>(route_.device));
    const bool good=focused&&popup_visible&&collecting_&&owner&&owner==owner_&&title&&title==title_&&
                    selected&&selected->route==route_;
    if(good)last_=selected;
    // Preserve the exact live identity, when available, while asking the
    // driver's owner to withdraw the camera and return to stock reports.
    if(!selected&&last_)selected=selector_.Get(last_->instance);
    session_.Tick({ScopeKind::guide,title,now,focused,good,good,false,0,0},
                  selected?&*selected:nullptr,nullptr);
    if(!good){if(collecting_)Stop();return Status::Unknown;}
    const auto sample=session_.CalibrationSample();
    const auto status=flow_.Frame(route_,owner,title,sample?&*sample:nullptr,now,focused);
    if(confirm&&status==Status::Ready) {
      const auto captured=flow_.Confirm(route_,owner,title,now,focused);
      if(captured==Status::Calibrated&&flow_.Result())
        (void)applied_.Apply(route_,owner,title,*flow_.Result());
      if(captured==Status::Calibrated||captured==Status::Failed)collecting_=false;
      return captured;
    }
    return status;
  }
  SensorRoute AppliedRoute(std::uint64_t owner,std::uint64_t title)const {
    return applied_.Route(owner,title);
  }
  IrGuideResult PumpMenu(std::uint64_t owner,std::uint64_t title,
                        std::uint64_t scene,std::uint64_t now,bool foreground,
                        bool enabled,bool competing) {
    if(collecting_)return {};
    const auto r=applied_.Route(owner,title);
    const auto selection=selector_.Get(static_cast<std::uint32_t>(r.device));
    const auto* cal=selection&&selection->route==r?applied_.Get(r,owner,title):nullptr;
    return session_.Tick({ScopeKind::guide,scene,now,foreground,enabled&&cal,false,competing,0,0},
                         selection?&*selection:nullptr,cal);
  }
  bool SaveTo(const std::filesystem::path& folder,std::uint64_t owner,std::uint64_t title)const {
    try {
      const auto route=applied_.Route(owner,title);
      const auto* value=applied_.Get(route,owner,title);
      auto key=selector_.Stable(route);
      if(!value||!key)return false;
      ClearSerial keep_local{*key};
      ProtectedWiiIrFile file;
      return file.Open(folder)&&file.Save(*value,route,owner,*key);
    }catch(...){return false;}
  }
  bool LoadFrom(const std::filesystem::path& folder,std::uint32_t choice,
                std::uint64_t owner,std::uint64_t title,bool foreground) {
    if(!choice||!owner||!title||!foreground||collecting_)return false;
    try {
      const auto selected=selector_.Get(choice);
      if(!selected)return false;
      auto key=selector_.Stable(selected->route);
      if(!key)return false;
      ClearSerial keep_local{*key};
      ProtectedWiiIrFile file;
      if(!file.Open(folder))return false;
      const auto value=file.Read(selected->route,owner,*key);
      const auto still=selector_.Get(choice);
      return value&&still&&still->route==selected->route&&applied_.Apply(still->route,owner,title,*value);
    }catch(...){return false;}
  }
  bool Collecting()const {return collecting_;}
  auto Target(WiiViewport v)const {return flow_.Target(v);}
  const auto& Result()const {return flow_.Result();}
 private:
  struct ClearSerial {StableIrIdentity& key;~ClearSerial(){SecureZeroMemory(key.serial.data(),key.serial.size());}};
  WindowsIrSelection selector_;
  WiiIrMenuSession<> session_;
  WiiIrCalibrationFlow flow_;
  AppliedIrCalibration applied_;
  std::optional<SdlWiiIrSelection> last_;
  SensorRoute route_{};
  std::uint64_t owner_{},title_{};
  bool collecting_{};
};
}