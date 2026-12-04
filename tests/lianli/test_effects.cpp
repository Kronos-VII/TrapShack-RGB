// TrapShack RGB test: Lian Li effect rendering: every effect fits device memory on every fan family, and the upload packet layout.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiWirelessEffects.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <algorithm>
using namespace LianLiWireless;
DeviceInfo mk(Family f,int fans,int lpf,int total){DeviceInfo d;d.family=f;d.fan_count=fans;d.leds_per_fan=lpf;d.total_leds=total?total:lpf*fans;return d;}
int main(){
 const char* names[]={"direct","static","breath","flash","spectrum","rainbow","comet","star","off"};
 DeviceInfo devs[]={mk(FAMILY_SL,4,40,0),mk(FAMILY_TL,4,26,0),mk(FAMILY_STRIMER,0,0,174),mk(FAMILY_SL_V4,4,52,0),mk(FAMILY_SL_INF,4,44,0)};
 int fail=0;
 for(auto&d:devs){ for(int m=0;m<9;m++){ for(int sp: {0,100}){ EffectParams p; p.mode=(EffectMode)m; p.speed=sp; p.color={255,20,40}; p.per_led.assign(d.total_leds,{10,200,30});
   RgbUpload u; bool ok=BuildEffectUpload(p,d,u); if(!ok)fail++;
   printf("leds=%3u %-8s sp=%3d ok=%d frames=%4u comp=%5zu pkts=%3zu ticks=%u.%02u\n",d.total_leds,names[m],sp,ok,u.frame_count,u.compressed.size(),u.PacketCount(),u.interval_ticks,u.interval_fraction);}}}
 // scenes: drawn by a registered renderer, uploaded as a loop that fits every family, and seamless at the wrap
 SetSceneRenderer([](const std::string&,unsigned int,double t,unsigned int g,unsigned int,float pos){ double x=t*0.37+pos+g*0.1; return Color{(uint8_t)(127+120*std::sin(x)),(uint8_t)(127+120*std::cos(x*1.3)),(uint8_t)(60+50*std::sin(x*0.7))}; }, {"TrapShack Aurora"});
 for(auto&d:devs){ EffectParams p; p.mode=EFFECT_SCENE; p.scene="TrapShack Aurora"; RgbUpload u; bool ok=BuildEffectUpload(p,d,u); if(!ok){fail++;printf("FAIL scene leds=%u\n",d.total_leds);} else printf("leds=%3u scene    ok=1 frames=%4u comp=%5zu\n",d.total_leds,u.frame_count,u.compressed.size()); }
 { std::vector<Frame> fr; EffectParams p; p.mode=EFFECT_SCENE; p.scene="TrapShack Aurora"; RenderEffect(p,devs[0],fr,0);
   int worst=0, wrap=0; for(size_t f=1;f<fr.size();f++) for(size_t i=0;i<fr[f].size();i++) for(int c=0;c<3;c++) worst=std::max(worst,std::abs(fr[f][i][c]-fr[f-1][i][c]));
   for(size_t i=0;i<fr[0].size();i++) for(int c=0;c<3;c++) wrap=std::max(wrap,std::abs(fr[0][i][c]-fr.back()[i][c]));
   printf("scene step max=%d wrap=%d\n",worst,wrap); if(wrap>worst*2+4){fail++;printf("FAIL scene loop jumps at the wrap\n");} }
 // packet vector check
 std::vector<Frame> fr(120, Frame(174, Color{17,38,59})); RgbUpload u; BuildUpload(fr,50,0,u);
 Mac a; a.fill(1); Mac b; b.fill(2); auto h=BuildUploadPacket(u,a,b,0);
 printf("hdr %02x %02x | %d %d %d | %d %d | pk=%d\n",h[0],h[1],h[25],h[26],h[27],h[32],h[33],h[19]);
 std::vector<uint8_t> rec; for(size_t i=1;i<u.PacketCount();i++){auto p=BuildUploadPacket(u,a,b,i); rec.insert(rec.end(),p.begin()+20,p.end());} rec.resize(u.compressed.size()); printf("reassembled=%d idx0=%02x\n",rec==u.compressed,u.effect_index[0]);
 return fail;}
