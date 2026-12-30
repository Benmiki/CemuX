#pragma once
#include <cstdint>

namespace MiiClearTracking
{
constexpr bool NeedsFreshBaseline(uint64_t title, unsigned version, uint32_t rpx,
    unsigned format, unsigned width, unsigned height, unsigned depth,
    unsigned pitch, unsigned mipLevels, unsigned tileMode)
{
    // Wii Party U (US): the FFL library clears RGBA8 face/mask scratch
    // targets, and NdModMii creates 64/128/256-pixel portrait targets.
    // Apply the existing Mii Maker GPU-clear baseline workaround to
    // these small render targets only. Do not compare the graphic pack
    // module checksum here: it is not the CafeSystem RPX hash.
    if (title == 0x0005000010137d00ULL)
    {
        const bool faceSize = (height == 64 || height == 128 || height == 256 || height == 512) &&
            (width == height || width * 2u == height);
        return faceSize && (format == 0x1a || format == 0x41a) &&
            depth == 1 && mipLevels == 1 && (tileMode == 2 || tileMode == 4) &&
            pitch >= width && pitch <= height;
    }

    // Original Mii Maker workaround, unchanged.
    return title == 0x000500101004a100ULL && version == 50 && rpx == 0xdfe380d3 &&
        format == 0x1a && height == 256 && depth == 1 && mipLevels == 1 &&
        tileMode == 4 && ((width == 128 && pitch == 128) || (width == 256 && pitch == 256));
}
}
