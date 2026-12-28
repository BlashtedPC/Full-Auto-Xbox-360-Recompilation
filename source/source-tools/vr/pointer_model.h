#pragma once
#include <cmath>
#include <optional>
#include <cstdint>
namespace pointer {
struct V { float x,y,z; };
struct Q { float x,y,z,w; };
inline V direction(Q q) {
    return {-2*(q.x*q.z+q.w*q.y),-2*(q.y*q.z-q.w*q.x),-1+2*(q.x*q.x+q.y*q.y)};
}
struct UV { float u,v; };
inline std::optional<UV> project_ray(V p,V d,float z,float width,float height) {
    if (!(d.z < -0.0001f && width>0 && height>0)) return {};
    float t=(z-p.z)/d.z;
    if (!(t>0)) return {};
    UV hit{0.5f+(p.x+t*d.x)/width,0.5f-(p.y+t*d.y)/height};
    if (!(hit.u>=0 && hit.u<1 && hit.v>=0 && hit.v<1)) return {};
    return hit;
}
inline std::optional<UV> project(V p,Q q,float z,float width,float height) {
    return project_ray(p,direction(q),z,width,height);
}
struct Dwell {
    explicit Dwell(int ms):ms(ms) {}
    int ms;
    bool fired{};
    std::optional<UV> anchor;
    std::int64_t started{}, last{};
    bool step(std::optional<UV> uv,std::int64_t time,int width,int height) {
        // Tracking loss leaves the completed dwell latched. Reacquiring the
        // same spot never repeats a click without deliberate movement.
        if(!uv) { if(!fired) reset(); return false; }
        if(!anchor || std::hypot((uv->u-anchor->u)*width,(uv->v-anchor->v)*height)>18.0f) {
            anchor=uv; started=last=time; fired=false; return false;
        }
        if(time<last || time-last>125) started=time;
        last=time;
        if(!fired && time-started>=ms) { fired=true; return true; }
        return false;
    }
    void reset() { anchor.reset(); fired=false; started=last=0; }
};
struct Click {
    bool down{}, armed{};
    enum Event { none, press, release };
    // Entering the surface with a trigger already held does not start a click.
    Event step(bool hit,bool held) {
        if (!hit || !held) {
            if (!held) armed=true;
            else armed=false;
            if (down) { down=false; return release; }
            return none;
        }
        if (armed && !down) { down=true; armed=false; return press; }
        return none;
    }
    Event clear() { armed=false; if(down) {down=false; return release;} return none; }
};
}
