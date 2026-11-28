// TrapShack RGB test: Lian Li effect rendering: every effect fits device memory on every fan family, and the upload packet layout.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiWirelessEffects.h"
#include <cstdio>
using namespace LianLiWireless;
DeviceInfo mk(Family f,int fans,int lpf,int total){DeviceInfo d;d.family=f;d.fan_count=fans;d.leds_per_fan=lpf;d.total_leds=total?total:lpf*fans;return d;}
int main(){
 const char* names[]={"direct","static","breath","flash","spectrum","rainbow","comet","star","off"};
 DeviceInfo devs[]={mk(FAMILY_SL,4,40,0),mk(FAMILY_TL,4,26,0),mk(FAMILY_STRIMER,0,0,174),mk(FAMILY_SL_V4,4,52,0),mk(FAMILY_SL_INF,4,44,0)};
 int fail=0;
 for(auto&d:devs){ for(int m=0;m<9;m++){ for(int sp: {0,100}){ EffectParams p; p.mode=(EffectMode)m; p.speed=sp; p.color={255,20,40}; p.per_led.assign(d.total_leds,{10,200,30});
   RgbUpload u; bool ok=BuildEffectUpload(p,d,u); if(!ok)fail++;
   printf("leds=%3u %-8s sp=%3d ok=%d frames=%4u comp=%5zu pkts=%3zu ticks=%u.%02u\n",d.total_leds,names[m],sp,ok,u.frame_count,u.compressed.size(),u.PacketCount(),u.interval_ticks,u.interval_fraction);}}}
 // packet vector check
 std::vector<Frame> fr(120, Frame(174, Color{17,38,59})); RgbUpload u; BuildUpload(fr,50,0,u);
 Mac a; a.fill(1); Mac b; b.fill(2); auto h=BuildUploadPacket(u,a,b,0);
 printf("hdr %02x %02x | %d %d %d | %d %d | pk=%d\n",h[0],h[1],h[25],h[26],h[27],h[32],h[33],h[19]);
 std::vector<uint8_t> rec; for(size_t i=1;i<u.PacketCount();i++){auto p=BuildUploadPacket(u,a,b,i); rec.insert(rec.end(),p.begin()+20,p.end());} rec.resize(u.compressed.size()); printf("reassembled=%d idx0=%02x\n",rec==u.compressed,u.effect_index[0]);
 return fail;}
