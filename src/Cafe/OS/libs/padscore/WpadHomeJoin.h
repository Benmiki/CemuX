#pragma once
#include <cstdint>

namespace WpadLifecycle
{
inline bool NeedsHomeJoin(std::uint64_t title)
{
    // Private coverage is the user's US Mario Party 10 dump. Do not change
    // other titles' HOME policy on the strength of that one observation.
    return title == 0x0005000010162d00ull;
}
struct HomeJoin
{
    bool down = false, pending = false;
    std::uint64_t resume = 0;
    bool Poll(bool live, bool pressed, bool allowed, bool nativeHome, bool suspended, std::uint64_t generation)
    {
        if (!live || !allowed) { down = pressed; pending = false; return false; }
        if (pressed && !down) { pending = true; resume = generation; }
        down = pressed;
        if (!pending || pressed || suspended || (nativeHome && generation == resume)) return false;
        pending = false;
        return true;
    }
};
}
