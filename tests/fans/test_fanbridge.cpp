// TrapShack RGB test: fan bridge routing to driver fans, hand-back when Fan Control goes quiet, and the UNI HUB protocol bytes.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "TrapShackFanBridge.h"
#include "TrapShackFanRegistry.h"
#include "TrapShackUniHubFans.h"
#include "nlohmann/json.hpp"
#include <cstdio>
#include <map>
#include <thread>
#include <hidapi.h>
// hidapi is not needed here (no hubs are opened); link stubs
extern "C" {
hid_device_info* HID_API_CALL hid_enumerate(unsigned short, unsigned short){ return nullptr; }
void HID_API_CALL hid_free_enumeration(hid_device_info*){}
hid_device* HID_API_CALL hid_open_path(const char*){ return nullptr; }
int HID_API_CALL hid_write(hid_device*, const unsigned char*, size_t){ return 0; }
int HID_API_CALL hid_get_input_report(hid_device*, unsigned char*, size_t){ return 0; }
void HID_API_CALL hid_close(hid_device*){}
}
int fails=0; void expect(bool c,const char*m){printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++;}
struct FakeController : TrapShackFanProvider {
  std::map<std::string,int> speed; std::map<std::string,int> released;
  std::vector<TrapShackFanChannel> FanChannels() override { TrapShackFanChannel c; c.id="fake:1:0"; c.name="Fan 1"; c.hardware="Fake Commander"; c.rpm=900; c.percent=speed.count("fake:1:0")?speed["fake:1:0"]:-1; c.min_percent=25; TrapShackFanChannel p=c; p.id="fake:1:1"; p.name="Pump"; p.pump=true; return {c,p}; }
  void SetFanPercent(const std::string& id, unsigned int pct) override { if(id.rfind("fake:",0)==0) speed[id]=(int)pct; }
  void ReleaseFan(const std::string& id) override { if(id.rfind("fake:",0)==0) released[id]++; }
};
using namespace TrapShackUniHub;
int main(){
  // UNI HUB protocol (values as documented by uni-sync / liquidctl)
  Model m; expect(ModelFromPid(0xA100,m)&&m==MODEL_SL && ModelFromPid(0xA104,m)&&m==MODEL_V2 && !ModelFromPid(0x7750,m),"hub models from product id");
  expect(SpeedByte(MODEL_SL,50)==71 && SpeedByte(MODEL_SL,100)==100 && SpeedByte(MODEL_SL,0)==42,"SL/AL speed byte (800-1900 rpm range)");
  expect(SpeedByte(MODEL_SL_INF,50)==54 && SpeedByte(MODEL_V2,50)==56 && SpeedByte(MODEL_V2,100)==100,"SL-Infinity and V2 speed bytes");
  auto a=ManualCommand(MODEL_SL,2); expect(a[0]==0xE0&&a[1]==0x10&&a[2]==0x31&&a[3]==0x40,"manual mode command, channel 3 on SL");
  auto b=PwmSyncCommand(MODEL_AL,1); expect(b[2]==0x42&&b[3]==0x22,"motherboard PWM hand-back on AL");
  auto c=SpeedCommand(MODEL_V2,3,50); expect(c[1]==0x23&&c[2]==0&&c[3]==56,"speed command addresses the channel");
  unsigned char r[16]={0xE0, 0x03,0x20, 0x04,0x10, 0,0, 0,0};
  expect(RpmFromReport(MODEL_SL,r,0)==0x0320 && RpmFromReport(MODEL_SL,r,1)==0x0410,"RPM from the input report (SL)");
  unsigned char r2[16]={0xE0, 0x00, 0x03,0x20};
  expect(RpmFromReport(MODEL_V2,r2,0)==0x0320,"RPM offset on V2 hubs");

  // bridge routing to a registered driver
  FakeController fake; TrapShackFanRegistry::Register(&fake);
  auto list=nlohmann::json::parse(TrapShackFanBridge::Handle("{\"cmd\":\"list\"}"));
  expect(list["fans"].size()==2 && list["fans"][1]["pump"]==true && list["fans"][0]["min"]==25,"bridge lists driver fans with pump flag and minimum");
  TrapShackFanBridge::Handle("{\"cmd\":\"set\",\"id\":\"fake:1:0\",\"percent\":42}");
  expect(fake.speed["fake:1:0"]==42,"set reaches the right driver");
  TrapShackFanBridge::Handle("{\"cmd\":\"set\",\"id\":\"fake:1:0\",\"percent\":250}");
  expect(fake.speed["fake:1:0"]==100,"speeds are clamped to 100%");
  TrapShackFanBridge::Housekeeping();
  expect(fake.released.empty(),"an active fan is left alone");
  std::this_thread::sleep_for(std::chrono::milliseconds(10500));
  TrapShackFanBridge::Housekeeping();
  expect(fake.released["fake:1:0"]==1,"fan handed back after 10 s without requests");
  TrapShackFanBridge::Housekeeping();
  expect(fake.released["fake:1:0"]==1,"handed back only once");
  TrapShackFanRegistry::Unregister(&fake);
  list=nlohmann::json::parse(TrapShackFanBridge::Handle("{\"cmd\":\"list\"}"));
  expect(list["fans"].empty(),"unplugged driver disappears");
  printf("%s\n", fails?"FAILURES":"all fan bridge tests passed"); return fails; }
