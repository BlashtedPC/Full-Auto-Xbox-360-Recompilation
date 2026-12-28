#define wmain full_auto_vr_production_entry
#include "screen.cpp"
#undef wmain
#include <set>
int main() {
    VR v(nullptr,Mode::controller,1250);
    v.px=840; v.ribbonHeight=42;
    std::set<std::vector<uint32_t>> distinct;
    auto record=[&](const vr::Profile* p,int hand) {
        v.paintRibbon(p,hand);
        if (v.ribbon.size()!=840*42) return false;
        const auto bg=v.ribbon.back();
        if (bg!=0xff161925u) return false;
        if (std::count_if(v.ribbon.begin(),v.ribbon.end(),[&](auto c){return c!=bg;})<80) return false;
        if (std::any_of(v.ribbon.begin(),v.ribbon.end(),[](auto c){return (c>>24)!=255;})) return false;
        return distinct.insert(v.ribbon).second;
    };
    for(const auto& p:vr::profiles) if(!record(&p,1)) return 1;
    if(!record(&vr::profiles[0],0)) return 2;
    if(!record(nullptr,1)) return 3;
    v.paintRibbon(nullptr,1,L"R2",L"Circle");
    if(!distinct.insert(v.ribbon).second) return 6;
    v.mode=Mode::hands;
    if(!record(nullptr,1)) return 4;
    v.mode=Mode::gaze;
    if(!record(nullptr,1)) return 5;
    return 0;
}
