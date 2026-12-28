#include "pointer_model.h"
#include "profiles.h"
#include <cstdlib>
using namespace pointer;
int main() {
#define REQUIRE(x) do { if (!(x)) return __LINE__; } while(false)
    const Q forward{0,0,0,1}, right{0,0.70710678f,0,0.70710678f};
    auto center=project({0,0,0},forward,-2,2,1);
    auto top=project({0,0.25f,0},forward,-2,2,1);
    REQUIRE(center && center->u==0.5f && center->v==0.5f);
    REQUIRE(top && top->v==0.25f);
    REQUIRE(!project({0,0,0},right,-2,2,1));
    REQUIRE(!project({-1.5f,0,0},forward,-2,2,1));
    REQUIRE(!project({0,0,-3},forward,-2,2,1));
    auto ray=project_ray({0,0,0},{0.1f,0,-0.2f},-1,2,1);
    REQUIRE(ray && ray->u==0.75f);
    Dwell dwell(1000);
    REQUIRE(!dwell.step(center,0,1000,500));
    for(int t=100;t<1000;t+=100) REQUIRE(!dwell.step(center,t,1000,500));
    REQUIRE(dwell.step(center,1000,1000,500));
    REQUIRE(!dwell.step(center,1100,1000,500));
    REQUIRE(!dwell.step({},1200,1000,500));
    REQUIRE(!dwell.step(center,1300,1000,500));
    REQUIRE(!dwell.step(top,1400,1000,500));
    REQUIRE(!dwell.step(top,2400,1000,500)); // gap must not trigger
    for(int t=2500;t<3400;t+=100) REQUIRE(!dwell.step(top,t,1000,500));
    REQUIRE(dwell.step(top,3400,1000,500));
    const auto touch=vr::find("/interaction_profiles/oculus/touch_controller");
    const auto index=vr::find("/interaction_profiles/valve/index_controller");
    const auto vive=vr::find("/interaction_profiles/htc/vive_controller");
    REQUIRE(touch && !touch->leftBack && std::string_view(touch->rightBack)=="b/click");
    REQUIRE(index && std::string_view(index->leftBack)=="b/click");
    REQUIRE(vive && std::string_view(vive->rightBack)=="menu/click");
    REQUIRE(!vr::find("/interaction_profiles/unknown"));
    for(const auto& profile:vr::profiles) {
        REQUIRE(profile.family && profile.selectGlyph);
        REQUIRE(bool(profile.leftBack)==bool(profile.leftBackGlyph));
        REQUIRE(bool(profile.rightBack)==bool(profile.rightBackGlyph));
    }
    Click c;
    REQUIRE(c.step(true,true)==Click::none);
    REQUIRE(c.step(true,false)==Click::none);
    REQUIRE(c.step(true,true)==Click::press);
    REQUIRE(c.step(true,true)==Click::none);
    REQUIRE(c.step(false,true)==Click::release);
    REQUIRE(c.step(true,true)==Click::none);
    REQUIRE(c.step(true,false)==Click::none);
    REQUIRE(c.step(true,true)==Click::press);
    REQUIRE(c.clear()==Click::release);
    REQUIRE(c.clear()==Click::none);
}
