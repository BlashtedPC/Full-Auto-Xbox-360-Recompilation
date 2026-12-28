#pragma once
#include "local_accessory_pair_file.h"
#include "wheel_setup_flow.h"
#include "wheel_setup_sampler.h"
#include <imgui.h>
#include <cstdio>

namespace full_auto::wheel {
class WheelSetupView {
 public:
  explicit WheelSetupView(std::filesystem::path path)
      :file_(std::move(path)),flow_(sampler_,inventory_,file_){Refresh();}
  std::string_view StatusText() const noexcept {return status_;}
  void Draw(bool focused) {
    flow_.SetVisible(true,focused);
    if(!focused){status_="Focus lost. Refresh and select a device to start again.";rows_={};return;}
    if(!flow_.Active()){ImGui::TextWrapped("Could not read local wheel settings.");return;}
    ImGui::TextWrapped("Configure separate USB pedals or a sequential shifter. The wheel does not have to be active. Save and restart Full Auto to apply changes. Closing the dialog before saving discards the draft.");
    if(ImGui::Button("Refresh devices"))Refresh();
    const bool taking_pedals=flow_.PedalStep().has_value();
    const bool taking_shifter=flow_.ShifterStep().has_value();
    if(!taking_pedals&&!taking_shifter){
      const auto* d=Pick();
      if(d&&d->axes>=2){
        ImGui::SetNextItemWidth(95);
        ImGui::SliderInt("Brake axis", &brake_, 1, static_cast<int>(d->axes));
        ImGui::SetNextItemWidth(95);
        ImGui::SliderInt("Throttle axis", &throttle_, 1, static_cast<int>(d->axes));
        ImGui::BeginDisabled(brake_==throttle_||brake_<1||throttle_<1||
                            brake_>static_cast<int>(d->axes)||throttle_>static_cast<int>(d->axes));
        if(ImGui::Button("Calibrate pedals"))
          status_=flow_.BeginPedals(d->instance,brake_-1,throttle_-1)?"":"Could not open the selected pedals. Refresh and try again.";
        ImGui::EndDisabled();
      }
      if(d&&d->buttons>=2&&ImGui::Button("Map shifter"))
        status_=flow_.BeginShifter(d->instance)?"":"Could not open the selected shifter. Refresh and try again.";
      if(flow_.Draft().pedals&&ImGui::Button("Remove separate pedals"))flow_.ClearPedals();
      if(flow_.Draft().shifter&&ImGui::Button("Remove separate shifter"))flow_.ClearShifter();
      if(ImGui::Button("Save wheel settings")){
        switch(flow_.Save()){
          case SetupResult::Saved:status_="Saved. Restart Full Auto to apply wheel settings.";break;
          case SetupResult::NoChange:status_="No changes to save.";break;
          case SetupResult::Invalid:status_="Check the selected pedals and shifter. Each must be a separate device.";break;
          case SetupResult::DeviceChanged:status_="Device changed. Refresh and repeat setup before saving.";break;
          case SetupResult::WriteFailed:status_="Could not save the wheel settings. The existing file was left in place.";break;
        }
      }
    }else{
      const char* hint="";
      if(const auto p=flow_.PedalStep()){
        using Step=PedalSetupCapture::Step;
        hint=*p==Step::Rest?"Release both pedals.":*p==Step::Brake?"Hold the brake fully down; leave the throttle released.":
             *p==Step::Throttle?"Hold the throttle fully down; leave the brake released.":"Release both pedals again to confirm the resting position.";
      }else if(const auto s=flow_.ShifterStep()){
        using Step=ShifterSetupCapture::Step;
        hint=*s==Step::Upshift?"Hold upshift.":*s==Step::Downshift?"Hold downshift.":"Release both shifter buttons.";
      }
      ImGui::TextWrapped("%s",hint);
      if(ImGui::Button("Capture position"))
        status_=flow_.Capture(GetTickCount64())?"":"Position not captured. Check the device and follow the prompt.";
      ImGui::SameLine();
      if(ImGui::Button("Cancel this capture")){flow_.CancelCapture();status_.clear();}
    }
    if(!status_.empty())ImGui::TextWrapped("%s",status_.c_str());
  }
 private:
  struct Inventory { RawAccessoryCensus operator()() const {return ScanRawSetupAccessories();} };
  void Refresh(){flow_.CancelCapture();rows_=inventory_();selected_=0;status_.clear();}
  const RawAccessoryCandidate* Pick() {
    if(!rows_.complete||!rows_.count){
      ImGui::TextDisabled("No compatible separate USB devices found.");return nullptr;
    }
    const RawAccessoryCandidate* result=nullptr;
    const auto name=[](unsigned index,const RawAccessoryCandidate& d){
      char buf[64]{};
      std::snprintf(buf,sizeof(buf),"USB device %u (%04X:%04X)",index+1,
          static_cast<unsigned>(d.vendor),static_cast<unsigned>(d.product));
      return d.display_name.empty()?std::string(buf):d.display_name+"  "+buf;
    };
    std::string display="Choose a device";
    for(unsigned i=0;i<rows_.count;++i)
      if(rows_.devices[i].instance==selected_)display=name(i,rows_.devices[i]);
    if(ImGui::BeginCombo("Separate device",display.c_str())){
      for(unsigned i=0;i<rows_.count;++i){
        const auto& candidate=rows_.devices[i];
        if(!SetupIdentity(rows_,candidate.instance))continue;
        if(ImGui::Selectable(name(i,candidate).c_str(),selected_==candidate.instance)){
          selected_=candidate.instance;brake_=1;throttle_=2;status_.clear();
        }
      }
      ImGui::EndCombo();
    }
    for(unsigned i=0;i<rows_.count;++i)
      if(rows_.devices[i].instance==selected_)result=&rows_.devices[i];
    return result;
  }
  WheelSetupSampler sampler_;
  Inventory inventory_;
  LocalAccessoryPairFile file_;
  WheelSetupFlow<WheelSetupSampler,Inventory,LocalAccessoryPairFile> flow_;
  RawAccessoryCensus rows_;
  std::string status_;
  std::uint32_t selected_{};
  int brake_{1},throttle_{2};
};
}
