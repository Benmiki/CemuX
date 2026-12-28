#pragma once
#include <cstdint>

namespace WiiPartyUVoiceGain
{
    constexpr bool Enabled(uint64_t title)
    {
        return title == 0x0005000010137d00ull || title == 0x0005000010137e00ull;
    }

    // AX gain is unsigned Q1.15 and its delta is signed. Keep the
    // accumulator in range before multiplying audio or saving next-frame gain.
    struct Ramp
    {
        int32_t gain;
        int32_t delta;
        bool clamped = false;

        constexpr float Step()
        {
            const int32_t next = gain + delta;
            if (next < 0)
            {
                gain = 0;
                clamped = true;
            }
            else if (next > 65535)
            {
                gain = 65535;
                clamped = true;
            }
            else
                gain = next;
            return static_cast<float>(gain) / 32768.0f;
        }

        constexpr uint16_t Value() const
        {
            return static_cast<uint16_t>(gain);
        }
    };
}
