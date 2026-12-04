#pragma once
#include <algorithm>
#include <cmath>
#include "VirtualPointerMath.h"
namespace GyroPointerMath {
struct Quaternion { float w=1,x=0,y=0,z=0; };
struct Vec { float x,y,z; };
inline bool normalize(Quaternion& q) {
    const float n=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
    if (!std::isfinite(n) || n<0.0001f) return false;
    q={q.w/n,q.x/n,q.y/n,q.z/n}; return true;
}
inline Vec rotate(Quaternion q, Vec v) {
    const Vec t{2*(q.y*v.z-q.z*v.y),2*(q.z*v.x-q.x*v.z),2*(q.x*v.y-q.y*v.x)};
    return {v.x+q.w*t.x+q.y*t.z-q.z*t.y,v.y+q.w*t.y+q.z*t.x-q.x*t.z,v.z+q.w*t.z+q.x*t.y-q.y*t.x};
}
struct Aim { VirtualPointerMath::Point point{.5f,.5f}; bool visible=false; VirtualPointerMath::Point horizon{1.f,0.f}; };
// Cemu's SDL fusion frame has world +Z aligned with gravity (DOWN).
// The controller's top edge is local +Z, face normal is local -Y.
// Choose a stable aiming ray once at recenter, independent of Wii report axes.
inline Aim project(Quaternion center, Quaternion pose, int speedX, int speedY, bool invertX, bool invertY) {
    if (!normalize(center) || !normalize(pose)) return {};
    const auto top=rotate(center,{0,0,1});
    const Vec local=std::abs(top.z)>.70710678f ? Vec{0,top.z>0.f?-1.f:1.f,0} : Vec{0,0,1};
    const auto forward=rotate(center,local), ray=rotate(pose,local), right=rotate(center,{1,0,0});
    const float length=std::hypot(forward.x,forward.y);
    if(length<.0001f) return {};
    const float fx=forward.x/length,fy=forward.y/length;
    float rx=-fy,ry=fx;
    if(rx*right.x+ry*right.y<0) { rx=-rx;ry=-ry; }
    const float ahead=ray.x*fx+ray.y*fy;
    const float horizontal=std::atan2(ray.x*rx+ray.y*ry,ahead);
    const float vertical=std::atan2(ray.z,std::hypot(ray.x,ray.y))-std::atan2(forward.z,length);
    const float px=horizontal*std::clamp(speedX,25,300)/100.f/1.04719755f;
    const float py=vertical*std::clamp(speedY,25,300)/100.f/.6981317f;
    const auto currentRight=rotate(pose,{1,0,0});
    const float hx=currentRight.x*rx+currentRight.y*ry, hy=currentRight.z;
    const float hn=std::hypot(hx,hy);
    const auto horizon=hn>.0001f ? VirtualPointerMath::Point{hx/hn,hy/hn} : VirtualPointerMath::Point{1.f,0.f};
    return {{std::clamp(.5f+(invertX?-px:px),0.f,1.f),std::clamp(.5f+(invertY?-py:py),0.f,1.f)},ahead>0 && std::abs(px)<=.5f && std::abs(py)<=.5f,horizon};
}
}
