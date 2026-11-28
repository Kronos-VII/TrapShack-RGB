// TrapShack RGB test: Lian Li wireless pairing against simulated dongles: late power-on, pair, refuse foreign, unpair.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiWirelessDongle.h"
#include <cstdio>
#include <cstring>
#include <thread>
#include <mutex>
#include <atomic>
#include <array>
#include <vector>
using namespace LianLiWireless;
struct Dev { uint8_t mac[6], master[6]; uint8_t type, fans, fantype, ch, rx, seq; bool mb; uint8_t eff[4]; int uploads=0, mbcmds=0, binds=0; bool on=true; std::vector<uint8_t> payload; std::vector<uint8_t> hdr; std::vector<uint8_t> raw; uint8_t pwm[4]={0,0,0,0}; int pwm_frames=0; uint8_t slot=0; };
extern std::vector<Dev> devs; extern std::vector<std::array<uint8_t,6>> foreign_masters; extern uint8_t MASTER[6]; extern std::mutex g;
int fails=0; void expect(bool c,const char*m){printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++;}
Dev mk(std::initializer_list<uint8_t> mac, const uint8_t* master, uint8_t type, uint8_t fans, uint8_t ft){ Dev d{}; std::copy(mac.begin(),mac.end(),d.mac); memcpy(d.master,master,6); d.type=type; d.fans=fans; d.fantype=ft; d.ch=8; d.rx=1; return d; }
int main(){
  uint8_t zero[6]={0}; uint8_t other[6]={5,5,5,5,5,5};
  devs.push_back(mk({1,1,1,1,1,1},MASTER,0,3,21));          // SL, paired
  devs.push_back(mk({2,2,2,2,2,2},MASTER,0,4,29)); devs[1].on=false; devs[1].rx=2;  // TL paired, powered later
  devs.push_back(mk({3,3,3,3,3,3},zero,3,0,0));               // Strimer, unpaired
  devs.push_back(mk({4,4,4,4,4,4},other,0,4,29));             // TL on another PC that is on
  foreign_masters.push_back({5,5,5,5,5,5});
  std::mutex m; std::vector<Mac> added, removed; std::atomic<int> changes{0};
  auto dg=Dongle::Acquire(); expect(dg!=nullptr,"acquire");
  dg->SetCallbacks([&](const DeviceInfo& i){ std::lock_guard<std::mutex> l(m); added.push_back(i.mac);},
                   [&](const Mac& mac){ std::lock_guard<std::mutex> l(m); removed.push_back(mac);},
                   [&](){ changes++; });
  dg->BeginDetection(); auto found=dg->DiscoverBoundDevices(3000); dg->EndDetection(found);
  expect(found.size()==1,"detection finds only the powered, paired SL");
  { std::lock_guard<std::mutex> l(g); devs[1].on=true; }
  std::this_thread::sleep_for(std::chrono::seconds(12));
  { std::lock_guard<std::mutex> l(m); expect(added.size()==1 && added[0][0]==2,"TL switched on later is reported once"); }
  auto snap=dg->GetSnapshot(); int avail=0, other_pc=0, paired=0; for(auto&n:snap.nearby){ if(n.state==Dongle::PAIR_STATE_AVAILABLE)avail++; if(n.state==Dongle::PAIR_STATE_OTHER_PC)other_pc++; if(n.state==Dongle::PAIR_STATE_PAIRED)paired++; }
  printf("  nearby: paired=%d available=%d other=%d changes=%d\n",paired,avail,other_pc,(int)changes);
  expect(paired==2 && avail==1 && other_pc==1,"pairing states correct");
  Mac strimer; strimer.fill(3); Mac foreign; foreign.fill(4);
  dg->WatchClosely(30);
  dg->QueueCommand(7,true,foreign); std::this_thread::sleep_for(std::chrono::milliseconds(800));
  snap=dg->GetSnapshot(); printf("  result %d: %s\n",snap.result_id,snap.result_message.c_str()); expect(snap.result_id==7 && !snap.result_ok,"refuses device owned by a PC that is on");
  dg->QueueCommand(8,true,strimer); for(int i=0;i<60 && dg->GetSnapshot().result_id!=8;i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  snap=dg->GetSnapshot(); printf("  result %d: %s\n",snap.result_id,snap.result_message.c_str()); expect(snap.result_ok,"strimer paired");
  { std::lock_guard<std::mutex> l(g); expect(!memcmp(devs[2].master,MASTER,6) && devs[2].rx==3,"strimer bound to us on a free slot"); }
  std::this_thread::sleep_for(std::chrono::seconds(4));
  { std::lock_guard<std::mutex> l(m); expect(added.size()==2 && added[1][0]==3,"newly paired strimer reported for lighting"); }
  Mac sl; sl.fill(1);
  dg->QueueCommand(9,false,sl); for(int i=0;i<60 && dg->GetSnapshot().result_id!=9;i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  snap=dg->GetSnapshot(); expect(snap.result_ok,"SL unpaired");
  { std::lock_guard<std::mutex> l(m); expect(removed.size()==1 && removed[0][0]==1,"unpair reported for removal"); }
  { std::lock_guard<std::mutex> l(g); expect(!memcmp(devs[0].master,zero,6),"SL now masterless"); }
  dg.reset(); expect(true,"clean shutdown"); return fails; }
