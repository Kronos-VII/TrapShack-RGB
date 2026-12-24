// TrapShack RGB test: fan bridge routing to driver fans, hand-back when Fan Control goes quiet, and the UNI HUB protocol bytes.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "TrapShackFanBridge.h"
#include "TrapShackFanRegistry.h"
#include "TrapShackUniHubFans.h"
#include "TrapShackLianLiCommandFans.h"
#include "LianLiWirelessProtocol.h"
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
int HID_API_CALL hid_send_feature_report(hid_device*, const unsigned char*, size_t){ return 0; }
int HID_API_CALL hid_read_timeout(hid_device*, unsigned char*, size_t, int){ return 0; }
void HID_API_CALL hid_close(hid_device*){}
}
int fails=0; void expect(bool c,const char*m){printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++;}
struct FakeController : TrapShackFanProvider {
  std::map<std::string,int> speed; std::map<std::string,int> released;
  std::vector<TrapShackFanChannel> FanChannels() override { TrapShackFanChannel c; c.id="fake:1:0"; c.name="Fan 1"; c.hardware="Fake Commander"; c.rpm=900; c.percent=speed.count("fake:1:0")?speed["fake:1:0"]:-1; c.min_percent=25; TrapShackFanChannel p=c; p.id="fake:1:1"; p.name="Pump"; p.pump=true; p.liquid_celsius=33.5f; return {c,p}; }
  void SetFanPercent(const std::string& id, unsigned int pct) override { if(id.rfind("fake:",0)==0) speed[id]=(int)pct; }
  void ReleaseFan(const std::string& id) override { if(id.rfind("fake:",0)==0) released[id]++; }
};
using namespace TrapShackUniHub;
int main(){
  // UNI HUB protocol (as L-Connect 3 sends it)
  Model m; expect(ModelFromPid(0xA100,m)&&m==MODEL_SL && ModelFromPid(0xA104,m)&&m==MODEL_V2 && ModelFromPid(0x7750,m)&&m==MODEL_SL && ModelFromPid(0xA106,m)&&m==MODEL_SL && !ModelFromPid(0xA200,m),"hub models from product id, first UNI HUB and Redragon included");
  expect(SpeedByte(MODEL_SL,50)==50 && SpeedByte(MODEL_SL,100)==100 && SpeedByte(MODEL_SL,0)==0,"SL/AL speed byte is the percent");
  expect(SpeedByte(MODEL_SL_INF,0)==1 && SpeedByte(MODEL_SL_INF,5)==10 && SpeedByte(MODEL_V2,50)==50 && SpeedByte(MODEL_V2,100)==100,"SL-Infinity and V2: at least 10, 0 sent as 1");
  auto a=ManualCommand(MODEL_SL,2); expect(a[0]==0xE0&&a[1]==0x10&&a[2]==0x31&&a[3]==0x40,"manual mode command, channel 3 on SL");
  auto b=PwmSyncCommand(MODEL_AL,1); expect(b[2]==0x42&&b[3]==0x22,"motherboard PWM hand-back on AL");
  auto c=SpeedCommand(MODEL_V2,3,50); expect(c[1]==0x23&&c[2]==0&&c[3]==50,"speed command addresses the channel");
  auto d=ManualCommand(MODEL_V2,3); expect(d[2]==0x62&&d[3]==0x80,"channel 4 selector is 0x80, not 0x60");

  // Lian Li wireless: floors per L-Connect 2.1.29, and the cases' front / rear fans
  {
    using namespace LianLiWireless;
    DeviceInfo i; i.family=FAMILY_TL; i.fan_types={28,28,28,0}; i.fan_count=3;
    expect(MinDutyPercent(i)==11,"TL V2 LED group floors at 11%");
    i.fan_types={28,23,0,0}; expect(MinDutyPercent(i)==10,"a TL V2 group with an LCD fan floors at 10%");
    i.family=FAMILY_SL_V4; i.fan_types={61,61,0,0}; expect(MinDutyPercent(i)==10,"140 mm SL FLEX floors at 10%");
    i.fan_types={59,59,0,0}; expect(MinDutyPercent(i)==14,"120 mm SL FLEX floors at 14%");
    i.family=FAMILY_P28; i.fan_types={63,63,63,0}; expect(MinDutyPercent(i)==8,"P28 V2 floors at 8%");
    DeviceInfo c; c.family=FAMILY_CASE; c.device_type=65; c.fan_types={1,1,1,0};
    expect(HasFans(c) && MinDutyPercent(c)==11,"Lancool 217 case fans are driven, floor 11%");
    auto pwm=BuildPwm(c,50,30); expect(pwm[0]==128&&pwm[1]==128&&pwm[2]==77&&pwm[3]==0,"case: front on slots 0-1, rear on slot 2, slot 3 zero");
  }

  // 0416 command-packet devices (TL hub, GALAHAD II, HydroShift LCD)
  {
    using namespace TrapShackLianLiCommand;
    Kind k; expect(KindFromPid(0x7372,k)&&k==KIND_TL_HUB && KindFromPid(0x7373,k)&&k==KIND_TRINITY && KindFromPid(0x7395,k)&&k==KIND_LCD_COOLER && KindFromPid(0x739A,k) && !KindFromPid(0x8040,k),"command-packet devices from product id");
    Packet p=Build(0x81,{}); expect(p[0]==0x01&&p[1]==0x81&&p[5]==0,"handshake packet header");
    Packet t=TlSetFan(2,3,50); expect(t[1]==0xAA&&t[5]==2&&t[6]==0x23&&t[7]==50,"TL set speed addresses port and fan");
    expect(TlSetFan(0,0,0)[7]==1 && TlSetFan(0,0,5)[7]==12 && TlSetFan(0,0,150)[7]==100,"TL duty: 0 is 1, else 12-100");
    expect(TlSync(1,2,true)[6]==0x92 && TlSync(1,2,false)[6]==0x12,"TL motherboard sync flag");
    unsigned char hs[64]={0x01,0xA1,0,0,0,9, 0x80,0x03,0x20, 0x91,0x04,0x10, 0x02,0x00,0x00};
    auto fans=TlDecodeHandshake(hs,64); expect(fans.size()==2 && fans[0].port==0&&fans[0].fan==0&&fans[0].rpm==800 && fans[1].port==1&&fans[1].fan==1&&fans[1].rpm==1040,"TL handshake: detected fans only");
    expect(CoolerFanDuty(0x7373,55)==55 && CoolerFanDuty(0x7399,0)==12 && CoolerFanDuty(0x7399,100)==95 && CoolerFanDuty(0x7399,55)==54,"cooler fan duty, HydroShift LCD RGB remapped");
    Packet pump=CoolerSetPump(20,false); expect(pump[1]==0x8A&&pump[6]==0&&pump[7]==50,"pump never below 50");
    Packet fan=CoolerSetFan(0x7373,40,false); expect(fan[1]==0x8B&&fan[7]==40,"cooler fan command");
    unsigned char cr[64]={0x01,0x81,0,0,0,0x07,0x00,0x00,0x0b,0x5e,0x01,0x15,0x06};
    CoolerReading r; expect(CoolerDecodeHandshake(cr,64,r) && r.fan_rpm==0 && r.pump_rpm==2910 && r.coolant>21.55f && r.coolant<21.65f,"Vision handshake: pump 2910 rpm, coolant 21.6 C");
    unsigned char tr[64]={0x01,0x81,0,0,0,0x04,0x03,0xe8,0x0b,0xb8};
    expect(CoolerDecodeHandshake(tr,64,r) && r.fan_rpm==1000 && r.pump_rpm==3000 && r.coolant<0,"Trinity handshake: no coolant");
  }
  unsigned char r[16]={0xE0, 0x03,0x20, 0x04,0x10, 0,0, 0,0};
  expect(RpmFromReport(MODEL_SL,r,0)==0x0320 && RpmFromReport(MODEL_SL,r,1)==0x0410,"RPM from the input report (SL)");
  unsigned char r2[16]={0xE0, 0x00, 0x03,0x20};
  expect(RpmFromReport(MODEL_V2,r2,0)==0x0320,"RPM offset on V2 hubs");

  // bridge routing to a registered driver
  FakeController fake; TrapShackFanRegistry::Register(&fake);
  auto list=nlohmann::json::parse(TrapShackFanBridge::Handle("{\"cmd\":\"list\"}"));
  expect(list["fans"].size()==2 && list["fans"][1]["pump"]==true && list["fans"][0]["min"]==25 && list["fans"][0]["vrm"]==false,"bridge lists driver fans with pump and VRM flags and minimum");
  expect(list["fans"][1]["liquid"]==33.5 && !list["fans"][0].contains("liquid"),"bridge sends an AIO's liquid temperature, and nothing for a fan without one");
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
