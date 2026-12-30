#pragma once

#include <algorithm>
#include <cmath>
#include "input/motion/MotionSample.h"

namespace WiimoteMotionSensitivity
{
constexpr int minimum = 50;
constexpr int maximum = 400;
constexpr int normal = 100;
constexpr int clampPercent(int percent) { return std::clamp(percent, minimum, maximum); }

// Keep small stationary sensor discrepancies at their original amplitude. Apply
// the full gain to deliberate gestures with at least 0.08 g of linear motion.
inline float accelerationGain(float magnitude, float gain)
{
    const float weight = std::clamp((magnitude - 0.03f) / 0.05f, 0.0f, 1.0f);
    return 1.0f + (gain - 1.0f) * weight;
}

// Only use on the virtual Wii Remote report, NEVER on the sensor fusion or IR
// pointer input. Gravity and fused attitude are not sensitivity controls.
inline MotionSample apply(MotionSample sample, int percent)
{
    percent = clampPercent(percent);
    if (percent == normal)
        return sample; // preserve the original 100% report exactly

    float acc[3]{}, gyro[3]{}, orientation[3]{}, qv[4]{};
    sample.getAccelerometer(acc);
    sample.getGyrometer(gyro);
    sample.getVPADOrientation(orientation);
    sample.getQuaternion(qv);
    Quaternionf q(qv[0], qv[1], qv[2], qv[3]);
    const float norm = q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z;
    float speed = sample.getVPADAccAcceleration();
    // Do not turn a disconnected/uninitialized sensor into a fake free fall.
    if (!std::isfinite(norm) || norm < 1e-6f || !std::isfinite(speed))
        return sample;
    for (int i = 0; i < 3; ++i)
        if (!std::isfinite(acc[i]) || !std::isfinite(gyro[i]))
            return sample;

    q.NormalizeXYZW();
    const auto gravity = q.GetVectorZ(); // same gravity convention as the IMU
    const float linear[3]{acc[0] - gravity.x, acc[1] - gravity.y, acc[2] - gravity.z};
    const float g = static_cast<float>(percent) / 100.0f;
    // A settled one-g reading may precede the IMU catching up after tilt.
    // Do not magnify that pose disagreement into a synthetic shake.
    const bool settled = std::abs(std::hypot(acc[0], acc[1], acc[2]) - 1.0f) < 0.04f &&
        std::abs(speed) < 0.04f;
    const float accGain = settled ? 1.0f : accelerationGain(std::hypot(linear[0], linear[1], linear[2]), g);
    const float grav[3]{gravity.x, gravity.y, gravity.z};
    for (int i = 0; i < 3; ++i)
    {
        // Bound boosted samples to the existing raw WPAD acceleration range.
        if (accGain != 1.0f)
            acc[i] = std::clamp(grav[i] + linear[i] * accGain, -32.0f, 32.0f);
        // Retain the report's existing small-rate noise cutoff. The gyro
        // boost affects velocity only, not the fused angle or quaternion.
        if (std::abs(gyro[i]) >= 0.012f)
            gyro[i] = std::clamp(gyro[i] * g, -34.906585f, 34.906585f);
    }
    speed = std::clamp(speed * accelerationGain(std::abs(speed), g), 0.0f, 64.0f);
    return MotionSample(acc, speed, gyro, orientation, qv);
}
}
