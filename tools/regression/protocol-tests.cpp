#include "input/api/Wiimote/usb/UsbBluetoothProtocol.h"
#include "input/api/Wiimote/usb/UsbBluetoothBonds.h"
#include "input/api/Wiimote/usb/UsbBluetoothPcm.h"
#include "input/api/Wiimote/WiimoteSlot.h"
#include "input/api/Wiimote/WiimoteAutoSlots.h"
#include "Cafe/OS/libs/padscore/WpadHomeJoin.h"
#include "Cafe/OS/libs/padscore/WpadLifecycle.h"
#include <iostream>
#include <stdexcept>
using namespace UsbBluetooth;
void Check(bool condition, const char* reason) { if (!condition) throw std::runtime_error(reason); }
void Event(Session& s, unsigned code, Bytes body) {
    Bytes b{static_cast<std::uint8_t>(code),static_cast<std::uint8_t>(body.size())};
    b.insert(b.end(),body.begin(),body.end()); s.Event(b);
}
Bytes Command(Session& s, unsigned op) {
    auto b=s.TakeCommand(); Check(b && Read16(*b,0)==op,"unexpected HCI command"); return *b;
}
void Status(Session& s, unsigned op, unsigned status=0) {
    Event(s,0x0f,{static_cast<std::uint8_t>(status),1,static_cast<std::uint8_t>(op),static_cast<std::uint8_t>(op>>8)});
}
void Complete(Session& s, unsigned op, Bytes response={0}) {
    Bytes b{1,static_cast<std::uint8_t>(op),static_cast<std::uint8_t>(op>>8)};
    b.insert(b.end(),response.begin(),response.end()); Event(s,0x0e,b);
}
const Address Host{1,2,3,4,5,6};
Address Addr(unsigned n) { return {static_cast<std::uint8_t>(n),0x20,0x30,0x40,0x50,0x60}; }
Session Boot(const std::vector<Bond>& bonds={}) {
    Session s; s.Start(0);
    Command(s,0x0c03); Complete(s,0x0c03);
    Command(s,0x1001); Complete(s,0x1001,{0,6,0,0,6,15,0,0,0});
    Command(s,0x1005); Complete(s,0x1005,{0,0xfb,3,0,32,0,0,0});
    Command(s,0x1009); Bytes local{0}; local.insert(local.end(),Host.begin(),Host.end()); Complete(s,0x1009,local);
    for(auto op:{0x0c01,0x0c20,0x0c45,0x0c1a}) {Command(s,op); Complete(s,op);}
    Check(s.Ready() && s.RestoreBonds(bonds),"bootstrap/bond restore failed"); return s;
}
void Page(Session& s, Address a, unsigned cod=0x0508) {
    Bytes p(a.begin(),a.end()); p.insert(p.end(),{static_cast<std::uint8_t>(cod),static_cast<std::uint8_t>(cod>>8),static_cast<std::uint8_t>(cod>>16),1});
    Event(s,4,p);
}
void Connected(Session& s, Address a, unsigned handle) {
    Bytes p{0,static_cast<std::uint8_t>(handle),static_cast<std::uint8_t>(handle>>8)};
    p.insert(p.end(),a.begin(),a.end()); p.insert(p.end(),{1,0}); Event(s,3,p);
}
void Name(Session& s, Address a, std::string name) {
    Bytes p{0}; p.insert(p.end(),a.begin(),a.end()); p.insert(p.end(),name.begin(),name.end()); p.push_back(0); Event(s,7,p);
}
void Auth(Session& s, unsigned handle, unsigned result=0) {
    Event(s,6,{static_cast<std::uint8_t>(result),static_cast<std::uint8_t>(handle),static_cast<std::uint8_t>(handle>>8)});
}
void Signal(Session& s, unsigned handle, unsigned code, unsigned id, Bytes data) {
    Bytes p{static_cast<std::uint8_t>(code),static_cast<std::uint8_t>(id)}; Put16(p,static_cast<std::uint16_t>(data.size())); p.insert(p.end(),data.begin(),data.end());
    Bytes l; Put16(l,static_cast<std::uint16_t>(p.size())); Put16(l,1); l.insert(l.end(),p.begin(),p.end());
    Bytes acl; Put16(acl,static_cast<std::uint16_t>(handle|0x2000)); Put16(acl,static_cast<std::uint16_t>(l.size())); acl.insert(acl.end(),l.begin(),l.end()); s.AclInput(acl);
}
void Channels(Session& s, std::size_t index) {
    const auto handle=s.Remotes()[index].handle;
    for(unsigned k=0;k<2;++k) {
        Bytes connect; Put16(connect,k?0x13:0x11); Put16(connect,static_cast<std::uint16_t>(0x60+k)); Signal(s,handle,2,1+k,connect);
        const auto c=k?s.Remotes()[index].interrupt:s.Remotes()[index].control;
        Bytes config; Put16(config,c.local); Put16(config,0); config.insert(config.end(),{1,2,185,0}); Signal(s,handle,4,3+k,config);
        Bytes result; Put16(result,c.local); Put16(result,0); Put16(result,0); Signal(s,handle,5,c.configId,result);
    }
    Check(s.Remotes()[index].Ready(),"HID channels did not become ready");
}
Bond BondFor(unsigned n) { Bond b; b.address=Addr(n); b.name="Nintendo RVL-CNT-01-TR"; b.key.fill(static_cast<std::uint8_t>(n)); return b; }
void Reconnect(Session& s, unsigned n) {
    Page(s,Addr(n)); Command(s,0x0409); Status(s,0x0409); Connected(s,Addr(n),n);
    Command(s,0x0411); Status(s,0x0411); Auth(s,n);
}
void Discover(Session& s, Address a) {
    Bytes p{1}; p.insert(p.end(),a.begin(),a.end()); p.insert(p.end(),{1,0,0,8,5,0,0,0}); Event(s,2,p);
    Command(s,0x0419); Status(s,0x0419); Name(s,a,"Nintendo RVL-CNT-01-TR");
    Command(s,0x0405); Status(s,0x0405);
}
void HomeTests() {
    using namespace WpadLifecycle;
    Check(NeedsHomeJoin(0x0005000010162d00ull) && !NeedsHomeJoin(0x000500001010ec00ull),"title scope changed");
    HomeJoin join;
    Check(!join.Poll(true,true,true,true,false,7),"HOME press prematurely reconnected");
    Check(!join.Poll(true,false,true,true,false,7),"HOME release bypassed native UI");
    Check(!join.Poll(true,false,true,true,true,7),"suspended callback escaped");
    Check(join.Poll(true,false,true,true,false,8),"resume did not deliver join");
    Check(!join.Poll(true,false,true,true,false,8),"duplicate join");
    Check(!join.Poll(true,true,false,false,false,8),"disabled HOME triggered join");
    Check(!join.Poll(true,false,true,false,false,8),"disabled press was retained");
    Check(!join.Poll(true,true,true,false,false,8),"held HOME triggered early");
    Check(join.Poll(true,false,true,false,false,8),"fallback join missing");
    join.Poll(true,true,true,true,false,8); join.Poll(false,false,true,true,false,8);
    Check(!join.Poll(true,false,true,true,false,9),"real disconnect retained synthetic event");
    Connection c; Check(c.Update(true) && !c.Update(true) && c.Update(false) && c.Update(true),"physical lifecycle regressed");
    Check(MotionPlusStatus(4,true,6)==5 && MotionPlusStatus(4,true,7)==7,"extension passthrough regressed");
    std::cout<<"PASS native HOME/resume ordering, held/disabled HOME, physical disconnect and MotionPlus lifecycle\n";
}
void SlotsAndFourRemotes() {
    std::array<bool,8> seats{}; seats[0]=true;
    for(unsigned i=1;i<=4;++i) {
        const auto seat=WiimoteAutoSlots::FirstFree(seats);
        Check(seat && *seat==i,"GamePad seat displaced a Wii Remote"); seats[*seat]=true;
    }
    std::array<unsigned,4> order{0,1,2,3}; unsigned permutations=0;
    do {
        std::vector<bool> occupied;
        for(auto preferred:order) {
            const auto slot=SelectWiimoteSlot(occupied.size(),preferred,[&](std::size_t i){return occupied[i];});
            Check(slot==preferred,"provider order changed remote identity");
            if(occupied.size()<=slot)occupied.resize(slot+1); occupied[slot]=true;
        }
        ++permutations;
    } while(std::next_permutation(order.begin(),order.end()));
    Check(SelectWiimoteSlot(2,0,[](std::size_t i){return i==0;})==1,"occupied physical profile replaced");
    Check(SelectWiimoteSlot(1,999,[](std::size_t){return false;})==0,"unbounded preferred index");
    auto s=Boot({BondFor(1),BondFor(2),BondFor(3),BondFor(4)});
    for(unsigned n=4;n>0;--n) {Reconnect(s,n); Channels(s,n-1); Check(s.Remotes()[n-1].address==Addr(n),"bond order changed");}
    Check(std::all_of(s.Remotes().begin(),s.Remotes().end(),[](const auto& r){return r.Ready();}),"not all four remotes live");
    for(unsigned n=1;n<=4;++n) Check(s.WriteReport(Addr(n),Bytes{0x18,8,0},1000),"speaker scheduling rejected live remote");
    unsigned acl=0;
    while(const auto packet=s.TakeAcl(1000)) {
        const auto handle=Read16(*packet,0)&0xfff;
        Event(s,0x13,{1,static_cast<std::uint8_t>(handle),static_cast<std::uint8_t>(handle>>8),1,0}); ++acl;
    }
    Check(acl>=4 && s.AudioQueued()==4 && s.AudioRejected()==0 && s.InflightAcl()==0,"speaker credits or per-remote queue regressed");
    const auto wire=EncodeBonds(Host,s.Bonds()); const auto saved=DecodeBonds(wire,Host);
    Check(saved && saved->size()==4 && (*saved)[0].address==Addr(1) && (*saved)[3].address==Addr(4),"persistent bond order changed");
    Page(s,Addr(5)); Command(s,0x040a); Status(s,0x040a); Check(s.Remotes().size()==4,"fifth remote exceeded capacity");
    s.BeginShutdown();
    for(unsigned i=0;i<4;++i){Command(s,0x0406);Status(s,0x0406);}
    std::cout<<"PASS "<<permutations<<" provider orders, four authenticated reverse reconnects, persistent identity, fifth rejection and shutdown\n";
}
void PairingTests() {
    Check(CanonicalWiiName("Thirdparty RVL-CNT-01-TR extra")=="Nintendo RVL-CNT-01-TR","clone name rejected");
    Check(CanonicalWiiName("Nintendo RVL-CNT-01-UC").empty() && CanonicalWiiName("keyboard").empty(),"non-Wii identity accepted");
    auto s=Boot(); Page(s,Addr(1)); Command(s,0x0409); Status(s,0x0409); Connected(s,Addr(1),1);
    Command(s,0x0419); Status(s,0x0419); Check(!s.Remotes()[0].authenticated,"unauthenticated caller admitted");
    Name(s,Addr(1),"Thirdparty RVL-CNT-01-TR"); Command(s,0x0411); Status(s,0x0411);
    const auto a=Addr(1); Bytes pin(a.begin(),a.end()); Event(s,0x16,pin);
    const auto hostPin=Command(s,0x040d); Check(std::equal(Host.begin(),Host.end(),hostPin.begin()+10),"SYNC PIN changed"); Complete(s,0x040d);
    Auth(s,1,5); Command(s,0x0406); Status(s,0x0406);
    Page(s,a); Command(s,0x0409); Status(s,0x0409); Connected(s,a,1); Command(s,0x0411); Status(s,0x0411);
    Event(s,0x16,pin); const auto alt=Command(s,0x040d); Check(std::equal(a.begin(),a.end(),alt.begin()+10),"alternate PIN not retried"); Complete(s,0x040d); Auth(s,1); Channels(s,0);
    auto bad=Boot(); Page(bad,Addr(2)); Command(bad,0x0409); Status(bad,0x0409); Connected(bad,Addr(2),2);
    Command(bad,0x0419); Status(bad,0x0419); Name(bad,Addr(2),"Bluetooth Keyboard"); Command(bad,0x0406); Status(bad,0x0406);
    Check(bad.Bonds().empty() && !bad.Remotes()[0].Ready(),"rejected name bonded");
    Session cold; cold.Start(0); Page(cold,Addr(2)); Command(cold,0x0c03); Check(!cold.TakeCommand(),"initialization accepted unsolicited link");
    auto shortScan=Boot(); shortScan.Tick(1); Check(Command(shortScan,0x0401)[6]==1,"background inquiry changed");
    auto longScan=Boot(); longScan.RequestSync(); longScan.Tick(1); Check(Command(longScan,0x0401)[6]==4,"explicit sync did not extend inquiry");
    auto recover=Boot({BondFor(1)}); Reconnect(recover,1); Channels(recover,0);
    Page(recover,Addr(2)); Command(recover,0x0409); Status(recover,0x0409,0x0c);
    Check(recover.Ready() && recover.Remotes()[0].Ready(),"per-link rejection killed adapter or another player");
    Page(recover,Addr(2)); Command(recover,0x0409); Status(recover,0x0409); Connected(recover,Addr(2),2);
    Command(recover,0x0419); Complete(recover,0x0419,{0x0c}); Command(recover,0x0406); Status(recover,0x0406);
    Check(recover.Ready() && recover.Remotes()[0].Ready(),"command-complete link error killed another player");
    for(unsigned type=0;type<7;++type) {
        auto keySession=Boot({BondFor(1)}); Reconnect(keySession,1);
        Bytes notification;const auto address=Addr(1);notification.assign(address.begin(),address.end());notification.insert(notification.end(),16,0x55);notification.push_back(static_cast<std::uint8_t>(type));
        Event(keySession,0x18,notification);
        const bool accepted=type==0 || type==4 || type==5 || type==6;
        Check(keySession.Bonds()[0].key[0]==(accepted?0x55:1),"wrong link-key type stored");
    }
    auto keys=Boot({BondFor(1)}); Reconnect(keys,1); Auth(keys,1,5); Command(keys,0x0406); Status(keys,0x0406);
    Check(keys.Bonds().size()==1,"transient key rejection erased bond");
    Discover(keys,Addr(1)); Check(keys.Bonds().size()==1,"background rediscovery erased key");
    Connected(keys,Addr(1),1); Command(keys,0x0411); Status(keys,0x0411); Auth(keys,1,5); Command(keys,0x0406); Status(keys,0x0406);
    keys.RequestSync(); Discover(keys,Addr(1)); Check(keys.Bonds().empty(),"explicit fresh sync retained rejected key");
    Check(s.MalformedPackets()==0 && keys.MalformedPackets()==0,"valid pairing fixture malformed");
    std::cout<<"PASS caller/name validation, alternate PIN, initialization guard, scan lengths, link failure isolation and saved-key recovery\n";
}
int main() {
    try { HomeTests(); SlotsAndFourRemotes(); PairingTests(); }
    catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
