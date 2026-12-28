#pragma once
#include <string_view>

namespace vr {
struct Profile {
    const char* path;
    const char* name;
    const char* select;
    const char* leftBack;
    const char* rightBack;
    const wchar_t* family;
    const wchar_t* selectGlyph;
    const wchar_t* leftBackGlyph;
    const wchar_t* rightBackGlyph;
    const char* extension=nullptr;
};
inline constexpr Profile profiles[]{
    {"/interaction_profiles/oculus/touch_controller","Oculus Touch","trigger/value",nullptr,"b/click",L"TOUCH",L"TRIGGER",nullptr,L"B"},
    {"/interaction_profiles/valve/index_controller","Valve Index","trigger/value","b/click","b/click",L"INDEX",L"TRIGGER",L"B",L"B"},
    {"/interaction_profiles/htc/vive_controller","Vive wand","trigger/value","menu/click","menu/click",L"VIVE",L"TRIGGER",L"MENU",L"MENU"},
    {"/interaction_profiles/microsoft/motion_controller","Motion controller","trigger/value","menu/click","menu/click",L"MOTION",L"TRIGGER",L"MENU",L"MENU"},
    {"/interaction_profiles/khr/simple_controller","Simple controller","select/click","menu/click","menu/click",L"SIMPLE",L"SELECT",L"MENU",L"MENU"},
    {"/interaction_profiles/htc/vive_focus3_controller","Vive Focus 3","trigger/value","menu/click","b/click",L"VIVE FOCUS",L"TRIGGER",L"MENU",L"B","XR_HTC_vive_focus3_controller_interaction"},
    {"/interaction_profiles/htc/vive_cosmos_controller","Vive Cosmos","trigger/value","menu/click","b/click",L"VIVE COSMOS",L"TRIGGER",L"MENU",L"B","XR_HTC_vive_cosmos_controller_interaction"},
    {"/interaction_profiles/bytedance/pico_neo3_controller","PICO Neo3","trigger/value","menu/click","b/click",L"PICO NEO 3",L"TRIGGER",L"MENU",L"B","XR_BD_controller_interaction"},
    {"/interaction_profiles/bytedance/pico4_controller","PICO 4","trigger/value","menu/click","b/click",L"PICO 4",L"TRIGGER",L"MENU",L"B","XR_BD_controller_interaction"},
    {"/interaction_profiles/bytedance/pico_g3_controller","PICO G3","trigger/value","menu/click","menu/click",L"PICO G3",L"TRIGGER",L"MENU",L"MENU","XR_BD_controller_interaction"},
    {"/interaction_profiles/bytedance/pico_ultra_controller_bd","PICO Ultra","trigger/value","menu/click","b/click",L"PICO ULTRA",L"TRIGGER",L"MENU",L"B","XR_BD_ultra_controller_interaction"}
};
inline constexpr const Profile* find(std::string_view name) {
    for(const auto& p:profiles) if(p.path==name) return &p;
    return nullptr;
}
}
