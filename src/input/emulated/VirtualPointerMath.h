#pragma once
#include <algorithm>
#include <cmath>

namespace VirtualPointerMath
{
struct Point { float x, y; };
inline Point advance(Point p, Point direction, float dt, int speed)
{
    const float length = std::hypot(direction.x, direction.y);
    constexpr float deadzone = 0.15f;
    if (!std::isfinite(length) || !std::isfinite(dt) || length <= deadzone)
        return p;
    const float strength = (std::min(length, 1.0f) - deadzone) / (1.0f - deadzone);
    const float step = strength * strength * std::clamp(dt, 0.0f, 0.05f) * 1.25f * (std::clamp(speed,25,300) / 100.0f) / length;
    return {std::clamp(p.x + direction.x * step, 0.0f, 1.0f),
            std::clamp(p.y + direction.y * step, 0.0f, 1.0f)};
}
}
