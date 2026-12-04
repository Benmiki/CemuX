#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include "input/motion/MotionSample.h"

namespace WiimoteReportMath {
using Vec = std::array<float,3>;
struct Report {
    Vec acc{}, rawAcc{}, rate{}, rawRate{}, angle{};
    std::array<float,9> dir{1,0,0,0,1,0,0,0,1};
    std::array<float,2> down{1,0}, horizon{1,0};
};
// Wii SDK KPAD uses (-WPAD X, -WPAD Z, WPAD Y) for acceleration.
// SDL's Cemu sensor-fusion frame is different: raw Wii accelerometer
// axes are (sensor X, sensor Z, sensor Y), with +Z at rest face up.
// The corresponding KPAD axes are (-sensor X,-sensor Y,sensor Z).
// A real Wii Remote in Cemu's native provider is already in KPAD axes.
inline Report build(MotionSample sample, bool native=false)
{
    Report r;
    float a[3]{}, g[3]{}, qv[4]{};
    sample.getAccelerometer(a);
    sample.getGyrometer(g);
    sample.getQuaternion(qv);
    r.acc = native ? Vec{a[0],a[1],a[2]} : Vec{-a[0],-a[1],a[2]};
    for(auto& v : r.acc) if(!std::isfinite(v)) v=0;
    r.rawAcc={-r.acc[0],r.acc[2],-r.acc[1]};
    // KPAD down is a normalized tilt vector, not a linear acceleration.
    // Preserve the forward/backward sign and avoid the old abs(x+y) cancellation.
    const float h=std::hypot(r.acc[0],r.acc[1]);
    const float n=std::hypot(h,r.acc[2]);
    r.down=n>1e-5f ? std::array<float,2>{h/n,-r.acc[2]/n} : std::array<float,2>{1,0};
    // Approximate the SDK's gravity-derived horizon with its neutral
    // reference (0,-1); never leave the horizon as an invalid zero vector.
    if (h>1e-5f) r.horizon={-r.acc[1]/h,-r.acc[0]/h};
    if (native) return r; // native provider currently does not supply fused gyro/pose
    for(auto& v:g) if(!std::isfinite(v) || std::abs(v)<0.012f) v=0;
    constexpr float tau=6.28318530718f;
    r.rate={-g[0]/tau,-g[1]/tau,g[2]/tau};
    // Raw MotionPlus physical axes, pitch X, roll Y, yaw Z.
    r.rawRate={-g[0],-g[2],-g[1]};
    Quaternionf q(qv[0],qv[1],qv[2],qv[3]);
    const float norm=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    if (!std::isfinite(norm) || norm<1e-6f) return r;
    q.NormalizeXYZW();
    // Express the fused pose relative to the stock Cemu neutral pose, in
    // KPAD axes, instead of copying VPAD's offset/wrapped orientation.
    const Quaternionf inverseNeutral(.70710678f,-.70710678f,0,0);
    const Quaternionf basis(0,0,0,1), inverseBasis(0,0,0,-1);
    q=basis*(inverseNeutral*q)*inverseBasis;
    q.NormalizeXYZW();
    // Quaternionf GetVector* returns rows of the local-to-world matrix.
    // The KPAD direction vectors are basis vectors (columns).
    const auto x=q.GetVectorX(),y=q.GetVectorY(),z=q.GetVectorZ();
    r.dir={x.x,y.x,z.x, x.y,y.y,z.y, x.z,y.z,z.z};
    // Euler angles in turns, with consistent axis order and zero at neutral.
    // These are principal angles, not a continuous multi-turn integrator.
    r.angle={std::atan2(2*(q.w*q.x+q.y*q.z),1-2*(q.x*q.x+q.y*q.y))/tau,
        std::asin(std::clamp(2*(q.w*q.y-q.z*q.x),-1.f,1.f))/tau,
        std::atan2(2*(q.w*q.z+q.x*q.y),1-2*(q.y*q.y+q.z*q.z))/tau};
    return r;
}
}
