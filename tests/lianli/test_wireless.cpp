// TrapShack RGB test: Lian Li wireless against simulated dongles: discovery, uploads, motherboard-sync off, live colour drags, drift repair, idle silence.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiWirelessDongle.h"
#include <cstdio>
#include <cstring>
#include <thread>
#include <mutex>
#include <vector>
#include <array>
using namespace LianLiWireless;
struct Dev { uint8_t mac[6], master[6]; uint8_t type, fans, fantype, ch, rx, seq; bool mb; uint8_t eff[4]; int uploads=0, mbcmds=0, binds=0; bool on=true; std::vector<uint8_t> payload; std::vector<uint8_t> hdr; std::vector<uint8_t> raw; uint8_t pwm[4]={0,0,0,0}; int pwm_frames=0; uint8_t slot=0; };
extern std::vector<Dev> devs; std::vector<std::array<uint8_t,6>>* unused_fm; extern uint8_t MASTER[6]; extern std::mutex g; extern int rf_frames;
int fails=0; void expect(bool c,const char*m){printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++;}
int main(){
  Dev sl{}; uint8_t a[6]={1,2,3,4,5,6}; memcpy(sl.mac,a,6); memcpy(sl.master,MASTER,6); sl.type=0; sl.fans=3; sl.fantype=21; sl.ch=8; sl.rx=1; devs.push_back(sl);
  Dev st{}; uint8_t b[6]={9,9,9,9,9,1}; memcpy(st.mac,b,6); memcpy(st.master,MASTER,6); st.type=3; st.fans=0; st.ch=8; st.rx=2; st.mb=true; st.seq=7; devs.push_back(st);
  Dev tl{}; uint8_t c[6]={7,7,7,7,7,7}; memcpy(tl.mac,c,6); uint8_t other[6]={5,5,5,5,5,5}; memcpy(tl.master,other,6); tl.type=0; tl.fans=4; tl.fantype=29; tl.ch=10; tl.rx=1; devs.push_back(tl);
  auto dg = Dongle::Acquire(); expect(dg!=nullptr,"acquire");
  auto found = dg->DiscoverBoundDevices(3000);
  expect(found.size()==2,"two bound devices (foreign ignored)");
  for(auto&f:found) printf("  %s %s leds=%u fans=%u\n", f.name.c_str(), MacToString(f.mac).c_str(), f.total_leds, f.fan_count);
  EffectParams p; p.mode=EFFECT_RAINBOW; p.speed=60;
  auto u1=std::make_shared<RgbUpload>(); expect(BuildEffectUpload(p,found[0],*u1),"build rainbow SL");
  EffectParams q; q.mode=EFFECT_BREATHING; q.color={0,0,255};
  auto u2=std::make_shared<RgbUpload>(); expect(BuildEffectUpload(q,found[1],*u2),"build breathing strimer");
  Mac m0=found[0].mac, m1=found[1].mac;
  dg->SetTarget(m0,u1); dg->SetTarget(m1,u2);
  std::this_thread::sleep_for(std::chrono::milliseconds(400));
  { std::lock_guard<std::mutex> l(g); expect(devs[0].uploads==1,"SL uploaded immediately"); expect(!memcmp(devs[0].eff,u1->effect_index.data(),4),"SL effect index set");
    expect(devs[1].uploads==0,"strimer waits for MB sync off"); }
  std::this_thread::sleep_for(std::chrono::milliseconds(4000));
  { std::lock_guard<std::mutex> l(g); expect(devs[1].mbcmds>=1 && !devs[1].mb,"MB sync turned off"); expect(devs[1].uploads==1,"strimer uploaded after MB sync off");
    expect(devs[1].raw.size()==(size_t)u2->frame_count*174*3,"strimer payload decompresses to full animation"); }
  // live drag: 20 rapid static updates
  for(int i=0;i<20;i++){ EffectParams s; s.mode=EFFECT_STATIC; s.color={(uint8_t)(i*10),0,0}; auto u=std::make_shared<RgbUpload>(); BuildEffectUpload(s,found[0],*u); dg->SetTarget(m0,u); std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  { std::lock_guard<std::mutex> l(g); printf("  SL uploads after drag: %d\n",devs[0].uploads); expect(devs[0].raw.size()==120*3 && devs[0].raw[0]==190,"last drag colour landed"); }
  // drift: device forgets its effect
  { std::lock_guard<std::mutex> l(g); memset(devs[0].eff,0,4); }
  int before; { std::lock_guard<std::mutex> l(g); before=devs[0].uploads; }
  std::this_thread::sleep_for(std::chrono::milliseconds(7000));
  { std::lock_guard<std::mutex> l(g); expect(devs[0].uploads==before+1,"drift repaired by re-upload"); }
  // idle: no more traffic
  int frames0; { std::lock_guard<std::mutex> l(g); frames0=rf_frames; }
  std::this_thread::sleep_for(std::chrono::milliseconds(6000));
  { std::lock_guard<std::mutex> l(g); expect(rf_frames==frames0,"no RF traffic when settled"); }
  dg.reset(); expect(true,"clean shutdown");
  return fails; }
