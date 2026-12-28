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
// Only the virtual pointer uses this state. All game motion reports retain the
// original SDL sample. Threshold units are tenths of a degree per second.
inline constexpr int maxDeadzone=50;
inline constexpr int clampDeadzone(int value) { return std::clamp(value,0,maxDeadzone); }
inline Quaternion multiply(Quaternion a, Quaternion b) {
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
            a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
inline Quaternion conjugate(Quaternion q) { return {q.w,-q.x,-q.y,-q.z}; }
struct DeadzoneFilter {
    Quaternion previous{}, filtered{};
    int setting=0;
    bool moving=false;

    void reset(Quaternion pose, int level=0) {
        previous=filtered=pose;
        setting=clampDeadzone(level);
        moving=false;
    }

    // pose is the normalized, fused SDL quaternion; gyro is radians/second.
    Quaternion update(Quaternion pose, Vec gyro, int level) {
        level=clampDeadzone(level);
        if (level==0) {
            // Exactly the previous absolute pointer path when disabled.
            reset(pose);
            return pose;
        }
        if (setting==0) {
            reset(pose,level);
            return pose;
        }
        if (setting!=level) {
            setting=level;
            moving=false;
        }
        const float angularSpeed=std::hypot(gyro.x,gyro.y,gyro.z);
        const float threshold=level*(.1f*3.14159265358979323846f/180.f);
        auto delta=multiply(conjugate(previous),pose);
        previous=pose; // discard idle drift rather than replay it later
        if (!normalize(delta)) return filtered;
        // A meaningful pose step can have occurred between report polls
        // (e.g. a brief flick whose current gyro reading is already quiet).
        // Recover those steps without letting tiny idle drift through.
        const float stepAngle=2.f*std::atan2(std::hypot(delta.x,delta.y,delta.z),std::abs(delta.w));
        constexpr float quickStep=.5f*3.14159265358979323846f/180.f;
        const bool active=std::isfinite(angularSpeed) &&
            (angularSpeed>=(moving?.7f:1.f)*threshold || stepAngle>=quickStep);
        moving=active;
        if (active) {
            auto next=multiply(filtered,delta);
            if (normalize(next)) filtered=next;
        }
        return filtered;
    }
};
struct Aim { VirtualPointerMath::Point point{.5f,.5f}; bool visible=false; VirtualPointerMath::Point horizon{1.f,0.f}; VirtualPointerMath::Point raw{.5f,.5f}; bool forward=false; };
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
    const VirtualPointerMath::Point raw{.5f+(invertX?-px:px),.5f+(invertY?-py:py)};
    return {{std::clamp(raw.x,0.f,1.f),std::clamp(raw.y,0.f,1.f)},ahead>0 && std::abs(px)<=.5f && std::abs(py)<=.5f,horizon,raw,ahead>0};
}
// Keep tracking through the exact border and until the displayed (smoothed)
// pointer catches up to an off-screen aim. No change to the aiming filter.
inline bool edgeVisible(const Aim& aim, VirtualPointerMath::Point displayed) {
    if (!aim.forward || !std::isfinite(aim.raw.x) || !std::isfinite(aim.raw.y)) return false;
    constexpr float tolerance=.01f, reached=.005f;
    const auto outside=[](float raw,float shown) {
        return (raw < -tolerance && shown <= reached) ||
               (raw > 1.f+tolerance && shown >= 1.f-reached);
    };
    return !outside(aim.raw.x,displayed.x) && !outside(aim.raw.y,displayed.y);
}
// Avoid exact +/-1 in the high-level report; some games use strict bounds.
inline float reportCoordinate(float v, bool holdEdges=false) {
    const float margin = holdEdges ? .035f : .001f;
    return std::clamp(v, margin, 1.f-margin);
}
// With edge hold enabled, crossing the virtual screen rectangle is not a
// tracking loss. Still hide if the controller points away or pose is invalid.
inline bool trackingVisible(const Aim& aim, VirtualPointerMath::Point displayed, bool holdEdges) {
    if (!aim.forward || !std::isfinite(aim.raw.x) || !std::isfinite(aim.raw.y)) return false;
    return holdEdges || edgeVisible(aim, displayed);
}
}
