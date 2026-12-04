#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace VirtualWPADMath {
struct Dot { uint16_t x, y, pixels; uint8_t id; };
inline std::array<Dot,4> dots(float x,float y,bool visible,bool partial=false) {
    std::array<Dot,4> out; out.fill({1023,1023,0,0xff});
    if (!visible || !std::isfinite(x) || !std::isfinite(y)) return out;
    const int cx=std::lround((1-std::clamp(x,0.f,1.f))*862+80);
    const auto cy=static_cast<uint16_t>(std::lround(std::clamp(y,0.f,1.f)*767));
    out[0]={static_cast<uint16_t>(cx-80),cy,8,0};
    if (!partial) out[1]={static_cast<uint16_t>(cx+80),cy,8,1};
    return out;
}
inline uint16_t acceleration(float g) {
    if (!std::isfinite(g)) return 0;
    return static_cast<uint16_t>(static_cast<int16_t>(std::lround(std::clamp(g,-32.f,32.f)*99.f)));
}
// CemuX's native WPAD path reports calibrated deltas around 0x1F7F.
// Its provider uses 13.768 raw counts/degree/sec at slow speed.
inline uint16_t cemuxGyro(float turnsPerSecond) {
    if (!std::isfinite(turnsPerSecond)) return 0x1F7F;
    const float delta=std::clamp(turnsPerSecond*360.f*13.768f,-8191.f,8191.f);
    return static_cast<uint16_t>(std::clamp(std::lround(0x1F7F+delta),0L,16383L));
}
// Synthetic 14-bit gyro encoding. Scale selected per axis; calibration is nominal.
struct GyroAxis { uint16_t value; bool slow; };
inline GyroAxis gyro(float radiansPerSecond) {
    if (!std::isfinite(radiansPerSecond)) radiansPerSecond=0;
    const float degrees=std::clamp(radiansPerSecond*57.2957795f,-2000.f,2000.f);
    const bool slow=std::abs(degrees)<440.f;
    return {static_cast<uint16_t>(std::clamp(std::lround(8192.f+degrees*8192.f/(slow?440.f:2000.f)),0L,16383L)),slow};
}
}
