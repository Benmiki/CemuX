#pragma once
#include <cstddef>
#include <optional>

template<class Occupied>
std::size_t SelectWiimoteSlot(std::size_t count, std::optional<std::size_t> preferred, Occupied occupied)
{
    if (preferred && *preferred < 4 && (*preferred >= count || !occupied(*preferred))) return *preferred;
    for (std::size_t i = 0; i < count; ++i) if (!occupied(i)) return i;
    return count;
}
