// SPDX-License-Identifier: MPL-2.0
#pragma once

template<class Function, class Ranges>
void PPCRecompilerRecordRanges(Function& function, const Ranges& tracked)
{
    for (const auto& range : tracked)
    {
        auto& record = function.list_ranges.emplace_back();
        record.ppcAddress = range.startAddress;
        record.ppcSize = range.length;
    }
}
