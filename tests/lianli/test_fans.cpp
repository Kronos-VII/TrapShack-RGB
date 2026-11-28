// TrapShack RGB test: Lian Li wireless fan speed against simulated dongles: frame layout, minimum duty, RPM, keepalive, hand-back.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiWirelessDongle.h"
#include "TrapShackFanBridge.h"
#include "nlohmann/json.hpp"
#include <cstdio>
#include <cstring>
#include <thread>
#include <mutex>
#include <array>
#include <vector>
using namespace LianLiWireless;
struct Dev { uint8_t mac[6], master[6]; uint8_t type, fans, fantype, ch, rx, seq; bool mb; uint8_t eff[4]; int uploads=0, mbcmds=0, binds=0; bool on=true; std::vector<uint8_t> payload; std::vector<uint8_t> hdr; std::vector<uint8_t> raw; uint8_t pwm[4]={0,0,0,0}; int pwm_frames=0; uint8_t slot=0; };
extern std::vector<Dev> devs; extern std::vector<std::array<uint8_t,6>> foreign_masters; extern uint8_t MASTER[6]; extern std::mutex g;
int fails=0; void expect(bool c,const char*m){printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++;}
Dev mk(std::initializer_list<uint8_t> mac, const uint8_t* master, uint8_t type, uint8_t fans, uint8_t ft, uint8_t rx){ Dev d{}; std::copy(mac.begin(),mac.end(),d.mac); memcpy(d.master,master,6); d.type=type; d.fans=fans; d.fantype=ft; d.ch=8; d.rx=rx; return d; }
using namespace std::chrono_literals;
template<class F> bool wait_for(F f, int ms){ for(int i=0;i<ms/50;i++){ if(f()) return true; std::this_thread::sleep_for(50ms);} return f(); }
int main(){
  uint8_t zero[6]={0};
  devs.push_back(mk({1,1,1,1,1,1},MASTER,0,3,21,1));   // SL wireless, 3 fans
  devs.push_back(mk({2,2,2,2,2,2},MASTER,0,4,29,2));   // TL wireless, 4 fans
  devs.push_back(mk({3,3,3,3,3,3},MASTER,3,0,0,3));    // Strimer: no fans
  devs.push_back(mk({4,4,4,4,4,4},zero,0,4,29,0));     // TL not paired to us
  auto dg=Dongle::Acquire(); expect(dg!=nullptr,"acquire");
  dg->BeginDetection(); auto found=dg->DiscoverBoundDevices(3000); dg->EndDetection(found);

  auto fans=dg->GetFanDevices();
  expect(fans.size()==2,"only our devices with fans are offered (no strimer, no foreign TL)");

  dg->SetFanSpeed(fans[0].mac,50,100);
  bool got=wait_for([&]{ std::lock_guard<std::mutex> l(g); return devs[0].pwm_frames>0; },2000);
  { std::lock_guard<std::mutex> l(g);
    expect(got,"speed frame sent");
    expect(devs[0].pwm[0]==128 && devs[0].pwm[1]==128 && devs[0].pwm[2]==128 && devs[0].pwm[3]==0,"50% on the 3 fans, unused slot left at 0");
    expect(!memcmp(devs[0].master,MASTER,6) && devs[0].rx==1,"stays bound to this receiver");
    expect(devs[0].slot==1,"addressed by its position among bound devices"); }

  dg->SetFanSpeed(fans[1].mac,2,100);
  wait_for([&]{ std::lock_guard<std::mutex> l(g); return devs[1].pwm_frames>0; },2000);
  { std::lock_guard<std::mutex> l(g); expect(devs[1].pwm[0]==28 && devs[1].pwm[3]==28,"TL never below its 11% minimum"); expect(devs[1].slot==2,"second bound device is slot 2"); }

  // keepalive: wireless fans fall back to default if PWM goes quiet
  int f0; { std::lock_guard<std::mutex> l(g); f0=devs[0].pwm_frames; }
  std::this_thread::sleep_for(3200ms);
  dg->SetFanSpeed(fans[0].mac,50,100); dg->SetFanSpeed(fans[1].mac,2,100);
  { std::lock_guard<std::mutex> l(g); printf("  keepalive frames in 3.2 s: %d\n",devs[0].pwm_frames-f0); expect(devs[0].pwm_frames-f0>=2 && devs[0].pwm_frames-f0<=6,"speed re-sent about once a second"); }

  // RPM read back from the status records
  bool rpm=wait_for([&]{ auto list=dg->GetFanDevices(); return !list.empty() && list[0].fan_rpm[0]==128*8; },3000);
  expect(rpm,"RPM parsed from status records");

  // hand back: SL supports motherboard PWM sync
  dg->ReleaseFans(fans[0].mac);
  wait_for([&]{ std::lock_guard<std::mutex> l(g); return devs[0].pwm[0]==6; },2000);
  { std::lock_guard<std::mutex> l(g); expect(devs[0].pwm[0]==6 && devs[0].pwm[1]==6 && devs[0].pwm[2]==6 && devs[0].pwm[3]==6,"released SL goes back to motherboard PWM"); f0=devs[0].pwm_frames; }
  std::this_thread::sleep_for(2500ms);
  { std::lock_guard<std::mutex> l(g); expect(devs[0].pwm_frames==f0,"no more frames once released"); }

  // fan engine goes quiet: after 10 s the TL target is dropped
  int t0; { std::lock_guard<std::mutex> l(g); t0=devs[1].pwm_frames; }
  std::this_thread::sleep_for(11500ms);
  int t1; { std::lock_guard<std::mutex> l(g); t1=devs[1].pwm_frames; }
  std::this_thread::sleep_for(2500ms);
  { std::lock_guard<std::mutex> l(g); printf("  TL frames: %d during timeout, %d after\n",t1-t0,devs[1].pwm_frames-t1); expect(t1>t0 && devs[1].pwm_frames==t1,"stops driving a fan the engine stopped asking for"); }

  // through the service bridge, the way the fan engine sees it
  { auto list=nlohmann::json::parse(TrapShackFanBridge::Handle("{\"cmd\":\"list\"}"));
    expect(list["ok"]==true && list["fans"].size()==2,"bridge lists both wireless fan groups");
    std::string id=list["fans"][0]["id"]; expect(id=="lianli:010101010101","stable id from the MAC");
    expect(list["fans"][0]["min"]==14 && list["fans"][0]["name"]=="Lian Li UNI FAN SL Wireless (3 fans)","name and minimum from the fan model");
    TrapShackFanBridge::Handle("{\"cmd\":\"set\",\"id\":\"lianli:010101010101\",\"percent\":100}");
    bool full=wait_for([&]{ std::lock_guard<std::mutex> l(g); return devs[0].pwm[0]==255; },2000);
    expect(full,"bridge set drives the fans");
    TrapShackFanBridge::Handle("{\"cmd\":\"release\",\"id\":\"lianli:010101010101\"}");
    bool back=wait_for([&]{ std::lock_guard<std::mutex> l(g); return devs[0].pwm[0]==6; },2000);
    expect(back,"bridge release hands back to the motherboard");
    expect(TrapShackFanBridge::Handle("{\"cmd\":\"set\",\"id\":\"nope\"}").find("unknown fan")!=std::string::npos,"unknown ids refused"); }

  dg.reset(); expect(true,"clean shutdown");
  printf("%s\n", fails?"FAILURES":"all fan tests passed"); return fails; }
