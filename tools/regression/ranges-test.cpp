#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "Cafe/HW/Espresso/Recompiler/PPCRecompilerRanges.h"
#include "util/containers/RangeStore.h"
struct Tracked {uint32_t startAddress,length;};
struct Recorded {uint32_t ppcAddress{},ppcSize{};void* storedRange{};};
struct Function {std::vector<Recorded> list_ranges;};
void Check(bool condition){if(!condition)throw std::runtime_error("range invalidation regression");}
int main(){
    RangeStore<Function*,uint32_t,7703,0x2000> store;
    const std::array tracked{Tracked{0x038f923c,0x14},Tracked{0x038510ac,8},Tracked{0x022d85a8,0x20}};
    for(int cycle=0;cycle<10000;++cycle){
        Function function;PPCRecompilerRecordRanges(function,tracked);
        Check(function.list_ranges.size()==3);
        for(auto& r:function.list_ranges)r.storedRange=store.storeRange(&function,r.ppcAddress,r.ppcAddress+r.ppcSize);
        uint32_t start{},end{};Function* hit{};
        for(const auto& range:tracked){Check(store.findFirstRange(range.startAddress,range.startAddress+4,start,end,hit));Check(hit==&function);}
        Check(!store.findFirstRange(0x03860000,0x03860004,start,end,hit));
        Check(!store.findFirstRange(0x038510b4,0x038510b8,start,end,hit));
        Check(store.findFirstRange(0x03851000,0x03852000,start,end,hit));
        for(auto& r:hit->list_ranges)store.deleteRange(r.storedRange);
        for(const auto& range:tracked)Check(!store.findFirstRange(range.startAddress,range.startAddress+4,start,end,hit));
    }
    Function single;PPCRecompilerRecordRanges(single,std::array{Tracked{0x1000,4}});
    Check(single.list_ranges.size()==1&&single.list_ranges[0].ppcAddress==0x1000);
    std::cout<<"PASS: real RangeStore, secondary RPL/import ranges, half-open boundaries, gaps and 10000 reload/invalidation cycles\n";
}
