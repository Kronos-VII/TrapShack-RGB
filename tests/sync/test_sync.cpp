// TrapShack RGB test: Sync engine: which devices are streamed, frame rates, exclusions, healing, safe device-list changes, and zero CPU when idle.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <atomic>
#include <thread>
#include <chrono>
#include <sys/resource.h>
#include "LogManager.h"
#include "DetectionManager.h"
#include "ResourceManager.h"
#include "TrapShackSync.h"
LogManager* LogManager::instance = nullptr; LogManager::LogManager() {} LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager m; return &m; } void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}
class Dev : public RGBController { public:
  std::atomic<int> led_writes{0}, mode_writes{0};
  Dev(const char* n, const char* loc, std::vector<std::pair<std::string,unsigned>> ml, int leds){
    name=n; location=loc; flags = CONTROLLER_FLAG_LOCAL;
    for(auto&m:ml){ mode md; md.name=m.first; md.flags=m.second; md.color_mode = (m.second & MODE_FLAG_HAS_PER_LED_COLOR)?MODE_COLORS_PER_LED:MODE_COLORS_NONE; modes.push_back(md);} 
    zone z; z.name="Z"; z.type=ZONE_TYPE_LINEAR; z.leds_min=z.leds_max=z.leds_count=leds; zones.push_back(z);
    for(int i=0;i<leds;i++){ led l; l.name="L"; leds_push(l);} SetupColors(); active_mode = (int)modes.size()-1; }
  void leds_push(const led& l){ this->leds.push_back(l); }
  ~Dev(){ Shutdown(); AccessMutex.unlock(); }
  void DeviceUpdateLEDs() override { led_writes++; } void DeviceUpdateMode() override { mode_writes++; }
  void DeviceUpdateZoneLEDs(int) override {} void DeviceUpdateSingleLED(int) override {} };
int fails=0; void expect(bool c,const char* m){ printf("%s %s\n",c?"PASS":"FAIL",m); if(!c) fails++; }
double cpu(){ rusage u; getrusage(RUSAGE_SELF,&u); return u.ru_utime.tv_sec+u.ru_utime.tv_usec/1e6+u.ru_stime.tv_sec+u.ru_stime.tv_usec/1e6; }
using namespace std::chrono_literals;
int main(){
  const unsigned PL=MODE_FLAG_HAS_PER_LED_COLOR, AS=MODE_FLAG_AUTOMATIC_SAVE, MS=MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
  Dev* kb  = new Dev("Keyboard","HID: /dev/1",{{"Direct",PL},{"Wave",0}},100);
  Dev* ram = new Dev("RAM","I2C: SMBus 0x58",{{"Direct",PL},{"Rainbow",0}},8);
  Dev* flash = new Dev("Mouse","HID: /dev/2",{{"Custom",PL|AS},{"Static",MS}},2);          // only flash-saving per-LED mode
  Dev* lian = new Dev("Lian Li UNI FAN SL Wireless","Lian Li Wireless: 01:02:03:04:05:06",{{"Direct",PL},{"Rainbow Wave",0}},120);
  Dev* strip = new Dev("Strip","HID: /dev/3",{{"Direct",PL},{"Static",MS}},30);
  auto* dm=DetectionManager::get(); dm->list={kb,ram,flash,lian,strip};
  expect(TrapShackSync::Handles(kb) && TrapShackSync::Handles(ram),"keyboard and RAM are streamable");
  expect(!TrapShackSync::Handles(flash),"never streams to a flash-saving mode");
  expect(!TrapShackSync::Handles(lian),"Lian Li wireless keeps its hardware effect");
  // pure maths: same moment -> same colour on every device for colour cycle/breathing
  TrapShackLightingState st; st.effect=EFFECT_SPECTRUM; st.speed=50; st.brightness=100;
  expect(TrapShackSync::LedColor(st,3.3,0,0,0)==TrapShackSync::LedColor(st,3.3,4,17,0.7f),"colour cycle identical across devices");
  st.effect=EFFECT_BREATHING; double P=7.0+(1.6-7.0)*0.5;
  expect(TrapShackSync::LedColor(st,1.0,0,0,0)==TrapShackSync::LedColor(st,1.0+P,2,5,0.3f),"breathing loops and is in phase");
  st.effect=EFFECT_RAINBOW; expect(TrapShackSync::LedColor(st,1.0,0,0,0.0f)!=TrapShackSync::LedColor(st,1.0,0,1,0.5f),"rainbow varies across LEDs");
  auto& sm=*ResourceManager::get()->GetSettingsManager();
  TrapShackSync::Start();
  double c0=cpu(); std::this_thread::sleep_for(1500ms); double idle=cpu()-c0;
  expect(kb->led_writes==0,"nothing streamed while sync is off"); printf("  idle cpu %.4fs over 1.5s\n",idle); expect(idle<0.01,"zero CPU when off");
  TrapShackSync::Config cfg; cfg.enabled=true; cfg.state.effect=EFFECT_RAINBOW; cfg.excluded={TrapShackLighting::ControllerKey(strip)};
  sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  c0=cpu(); std::this_thread::sleep_for(2000ms); double busy=cpu()-c0;
  printf("  kb writes=%d ram writes=%d strip=%d busy cpu=%.3fs/2s\n",(int)kb->led_writes,(int)ram->led_writes,(int)strip->led_writes,busy);
  expect(kb->GetActiveMode()==0 && ram->GetActiveMode()==0,"streamed devices switched to Direct");
  expect(kb->led_writes>=30 && kb->led_writes<=45,"keyboard ~20 fps");
  expect(ram->led_writes>=15 && ram->led_writes<=26,"SMBus RAM ~10 fps");
  expect(strip->led_writes==0 && strip->GetActiveMode()==1,"excluded device untouched");
  expect(lian->led_writes==0 && flash->led_writes==0,"non-streamable devices untouched");
  // heal: something switches the keyboard away
  kb->SetActiveMode(1); std::this_thread::sleep_for(200ms); expect(kb->GetActiveMode()==0,"engine heals mode changes");
  // device list cleared mid-stream then deleted: must not crash
  { dm->m.lock(); dm->list.clear(); dm->m.unlock(); dm->Signal(DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_LIST_CLEARED); delete ram; }
  std::this_thread::sleep_for(300ms); int k1=kb->led_writes; std::this_thread::sleep_for(300ms); expect(kb->led_writes==k1,"cleared list stops streaming safely");
  dm->m.lock(); dm->list={kb,flash,lian,strip}; dm->m.unlock(); dm->Signal(DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE);
  std::this_thread::sleep_for(300ms); expect(kb->led_writes>k1,"resumes after re-detection");
  // static effect -> engine stops completely
  cfg.state.effect=EFFECT_STATIC; sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  std::this_thread::sleep_for(100ms); int k2=kb->led_writes; c0=cpu(); std::this_thread::sleep_for(1500ms);
  expect(kb->led_writes==k2,"static effect: engine stops"); expect(cpu()-c0<0.01,"zero CPU after stopping");
  // sync off: a device with the effect built in keeps its hardware effect (Rainbow = keyboard "Wave")
  cfg.enabled=false; cfg.excluded={}; cfg.state.effect=EFFECT_RAINBOW; sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  std::this_thread::sleep_for(150ms); k2=kb->led_writes; std::this_thread::sleep_for(400ms);
  expect(kb->led_writes==k2,"sync off: built-in effect used, engine leaves the device alone");
  expect(TrapShackSync::Drives(strip,cfg),"device without the effect gets it drawn (fill-in)");
  // sync off, effect the keyboard lacks: drawn for it
  cfg.state.effect=EFFECT_COMET; sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  std::this_thread::sleep_for(150ms); k2=kb->led_writes; std::this_thread::sleep_for(500ms);
  expect(kb->led_writes>k2,"fill-in draws an effect the device lacks");
  // fill-in off: closest built-in effect instead, zero CPU
  cfg.fill_in=false; sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  std::this_thread::sleep_for(150ms); k2=kb->led_writes; c0=cpu(); std::this_thread::sleep_for(800ms);
  expect(kb->led_writes==k2,"fill-in off: engine idle"); expect(cpu()-c0<0.01,"fill-in off: zero CPU");
  // scenes are always drawn
  cfg.state.effect=EFFECT_AURORA; sm.SetSettings(TrapShackSync::SETTINGS_KEY, TrapShackSync::ConfigToJson(cfg));
  std::this_thread::sleep_for(150ms); k2=kb->led_writes; std::this_thread::sleep_for(500ms);
  expect(kb->led_writes>k2,"scenes are drawn even with fill-in off");
  expect(!TrapShackSync::Drives(lian,cfg) && !TrapShackSync::Drives(flash,cfg),"scenes never stream to devices without Direct");
  // every effect: valid, in range, and the table is in id order
  for(int e=0;e<EFFECT_COUNT;e++){ expect(TrapShackLighting::Effect(e).id==e,"effect table in id order"); }
  { TrapShackLightingState z; z.speed=100; bool varied=true;
    for(int e=EFFECT_HEARTBEAT;e<EFFECT_COUNT;e++){ z.effect=e; bool moved=false; RGBColor a=TrapShackSync::LedColor(z,0.0,0,0,0.3f); for(int i=1;i<60 && !moved;i++){ if(TrapShackSync::LedColor(z,i*0.05,0,0,0.3f)!=a) moved=true; } if(!moved) varied=false; }
    expect(varied,"every new effect moves"); }
  { TrapShackLightingState f; f.effect=EFFECT_FIRE; bool warm=true;
    for(int i=0;i<200;i++){ RGBColor c=TrapShackSync::LedColor(f,i*0.07,i%3,i,(i%17)/17.0f); if(RGBGetBValue(c)>0 || RGBGetGValue(c)>RGBGetRValue(c)) warm=false; }
    expect(warm,"fire stays warm (no blue, never greener than red)"); }
  { TrapShackLightingState r; r.effect=EFFECT_RIPPLE; r.speed=50; r.color=ToRGBColor(255,0,0);
    auto red=[&](double t,float pos){ return (int)RGBGetRValue(TrapShackSync::LedColor(r,t,0,0,pos)); };
    // a pulse starts in the middle and reaches the ends later, and both ends match
    expect(red(0.02,0.5f)>red(0.02,0.0f),"ripple: a pulse starts in the middle");
    bool reached=false; for(int i=1;i<80 && !reached;i++){ if(red(i*0.02,0.0f)>red(i*0.02,0.5f)) reached=true; }
    expect(reached,"ripple: the pulse reaches the ends");
    bool even=true; for(int i=0;i<80;i++){ if(red(i*0.02,0.1f)!=red(i*0.02,0.9f)) even=false; }
    expect(even,"ripple: spreads the same way both sides");
    expect(TrapShackLighting::Effect(EFFECT_RIPPLE).group==EFFECT_GROUP_COLOR,"ripple: uses your colour"); }
  { TrapShackLightingState c; c.effect=EFFECT_CANDLE; c.color=ToRGBColor(255,0,0); c.speed=50; bool warm=true, lit=true, flick=false; int first=-1;
    for(int i=0;i<200;i++){ RGBColor x=TrapShackSync::LedColor(c,i*0.05,0,i%7,(i%7)/7.0f); if(RGBGetGValue(x)||RGBGetBValue(x)) warm=false; if(RGBGetRValue(x)<90) lit=false; if(first<0) first=RGBGetRValue(x); else if((int)RGBGetRValue(x)!=first) flick=true; }
    expect(warm && lit && flick,"candle: flickers in your colour and never goes dark"); }
  { TrapShackLightingState c; c.effect=EFFECT_CHASE; c.color=ToRGBColor(255,0,0); c.speed=50;
    auto r=[&](double t,int led){ return (int)RGBGetRValue(TrapShackSync::LedColor(c,t,0,led,led/30.0f)); };
    bool gaps=false; for(int l=0;l<3;l++){ if(r(0.0,l)<40) gaps=true; }
    bool moves=false; for(int i=1;i<40 && !moves;i++){ if(r(i*0.05,0)!=r(0.0,0)) moves=true; }
    expect(gaps && moves,"chase: lit and dark LEDs that march along"); }
  { TrapShackLightingState c; c.effect=EFFECT_RAIN; c.color=ToRGBColor(255,0,0); c.speed=50; int dark=0, bright=0;
    for(int l=0;l<60;l++){ int v=RGBGetRValue(TrapShackSync::LedColor(c,1.3,0,l,l/60.0f)); if(v<40) dark++; if(v>160) bright++; }
    expect(dark>30 && bright>0,"rain: bright drops on a mostly dark strip"); }
  { TrapShackLightingState c; bool cool=true, green=true, soft=true;
    for(int i=0;i<300;i++){ double t=i*0.11; float p=(i%23)/23.0f;
      c.effect=EFFECT_ARCTIC; RGBColor a=TrapShackSync::LedColor(c,t,i%3,i,p); if(RGBGetBValue(a)<RGBGetRValue(a) || RGBGetBValue(a)<RGBGetGValue(a)) cool=false;
      c.effect=EFFECT_FOREST; RGBColor f=TrapShackSync::LedColor(c,t,i%3,i,p); if(RGBGetGValue(f)<RGBGetRValue(f) || RGBGetGValue(f)<RGBGetBValue(f)) green=false;
      c.effect=EFFECT_CANDY;  RGBColor y=TrapShackSync::LedColor(c,t,i%3,i,p); if((std::min)({RGBGetRValue(y),RGBGetGValue(y),RGBGetBValue(y)})<40) soft=false; }
    expect(cool,"arctic: blue is always the strongest"); expect(green,"forest: green is always the strongest"); expect(soft,"candy: soft pastels, never a bare primary"); }
  { TrapShackLightingState a, b; a.color=ToRGBColor(255,0,0); a.speed=50; b=a; b.reverse=true; bool mirrored=true, same=true, opposite=true;
    for(int e : { EFFECT_RAINBOW, EFFECT_COMET, EFFECT_WAVE, EFFECT_RAIN, EFFECT_OCEAN }){ a.effect=b.effect=e; expect(TrapShackLighting::HasDirection(e),"direction: offered for an effect that travels");
      for(int i=0;i<60;i++){ float p=(i%16)/16.0f; if(TrapShackSync::LedColor(b,i*0.13,1,i%16,p)!=TrapShackSync::LedColor(a,i*0.13,1,i%16,1.0f-p)) mirrored=false; } }
    a.effect=b.effect=EFFECT_RIPPLE; for(int i=0;i<60;i++){ if(TrapShackSync::LedColor(b,i*0.13,1,i%16,(i%16)/16.0f)!=TrapShackSync::LedColor(a,i*0.13,1,i%16,(i%16)/16.0f)) same=false; }
    a.effect=b.effect=EFFECT_CHASE; for(int i=0;i<60;i++){ if(TrapShackSync::LedColor(b,i*0.13,0,0,0.0f)!=TrapShackSync::LedColor(a,-i*0.13,0,0,0.0f)) opposite=false; }
    expect(mirrored,"direction: the other way is the same effect from the far end"); expect(same && !TrapShackLighting::HasDirection(EFFECT_RIPPLE),"direction: changes nothing for an effect without one"); expect(opposite,"direction: chase marches the other way");
    TrapShackSync::Config c; c.state.reverse=true; expect(TrapShackSync::ConfigFromJson(TrapShackSync::ConfigToJson(c)).state.reverse,"direction: remembered"); expect(!TrapShackSync::ConfigFromJson(json::object()).state.reverse,"direction: forward when never set"); }
  { int colour=0, scene=0; for(int e=0;e<EFFECT_COUNT;e++){ int g=TrapShackLighting::Effect(e).group; if(g==EFFECT_GROUP_COLOR) colour++; if(g==EFFECT_GROUP_SCENE) scene++; }
    expect(colour==14 && scene==12,"fourteen effects in your colour and twelve scenes"); }
  { TrapShackLightingState g; g.effect=EFFECT_GRADIENT; g.color=ToRGBColor(255,0,0); g.speed=50; bool lit=true; int least=255, most=0;
    for(int i=0;i<60;i++){ RGBColor c=TrapShackSync::LedColor(g,1.0,0,i,i/60.0f); int b=RGBGetBValue(c); least=(std::min)(least,b); most=(std::max)(most,b); if(RGBGetRValue(c)<90) lit=false; }
    expect(lit && least<20 && most>150,"gradient: your colour runs into its neighbour and is never dark"); }
  { TrapShackLightingState m; m.effect=EFFECT_METEOR; m.color=ToRGBColor(255,0,0); m.speed=50; int dark=0, bright=0;
    for(int i=0;i<40;i++) for(int l=0;l<60;l++){ int v=RGBGetRValue(TrapShackSync::LedColor(m,i*0.11,0,l,l/60.0f)); if(v<40) dark++; if(v>160) bright++; }
    expect(dark>1200 && bright>20,"meteor: bright heads on a mostly dark strip"); expect(TrapShackLighting::HasDirection(EFFECT_METEOR) && TrapShackLighting::HasDirection(EFFECT_GRADIENT),"meteor and gradient can run the other way"); }
  { bool all=true; for(int e=0;e<EFFECT_COUNT;e++){ TrapShackLightingState m; m.effect=e; m.color=ToRGBColor(255,0,0); m.speed=50; bool moves=false;
      for(int i=1;i<200 && !moves;i++) for(int l=0;l<8;l++){ if(TrapShackSync::LedColor(m,i*0.11,0,l,l/8.0f)!=TrapShackSync::LedColor(m,0.0,0,l,l/8.0f)) moves=true; }
      if(moves!=TrapShackSync::IsAnimated(e)){ all=false; printf("  %s\n",TrapShackLighting::Effect(e).name.c_str()); } }
    expect(all,"every effect that moves is one the engine plays, and only those"); }
  // a second color: where the effect is dark it shows instead, and nothing changes without one
  { const RGBColor red=ToRGBColor(255,0,0), blue=ToRGBColor(0,0,255); bool between=true, both=true, ignored=true, untouched=true, dims=true;
    for(int e=0;e<EFFECT_COUNT;e++){ TrapShackLightingState one; one.effect=e; one.color=red; one.speed=50; TrapShackLightingState two=one; two.two_colors=true; two.second=blue; TrapShackLightingState half=two; half.brightness=50; TrapShackLightingState stored=one; stored.second=blue;
      int most_red=0, most_blue=0;
      for(int i=0;i<400;i++) for(int l=0;l<8;l++){ RGBColor a=TrapShackSync::LedColor(one,i*0.05,0,l,l/8.0f), b=TrapShackSync::LedColor(two,i*0.05,0,l,l/8.0f), h=TrapShackSync::LedColor(half,i*0.05,0,l,l/8.0f);
        if(TrapShackSync::LedColor(stored,i*0.05,0,l,l/8.0f)!=a) untouched=false;
        if(!TrapShackLighting::TakesSecond(e)){ if(a!=b) ignored=false; continue; }
        const int r=RGBGetRValue(b), g=RGBGetGValue(b), u=RGBGetBValue(b); most_red=(std::max)(most_red,r); most_blue=(std::max)(most_blue,u);
        if(g!=0 || r+u<254 || r+u>256) between=false; if(std::abs((int)RGBGetRValue(h)+(int)RGBGetBValue(h)-128)>2) dims=false; }
      if(TrapShackLighting::TakesSecond(e) && (most_red<150 || most_blue<60)){ both=false; printf("  %s red %d blue %d\n",TrapShackLighting::Effect(e).name.c_str(),most_red,most_blue); } }
    expect(between && both,"second color: every effect in your color runs between the two, never dark"); expect(dims,"second color: brightness dims both"); expect(ignored,"second color: static and scenes don't use it"); expect(untouched,"second color: switched off changes nothing");
    expect(TrapShackLighting::TakesSecond(EFFECT_BREATHING) && !TrapShackLighting::TakesSecond(EFFECT_STATIC) && !TrapShackLighting::TakesSecond(EFFECT_AURORA) && !TrapShackLighting::TakesSecond(EFFECT_RAINBOW),"second color: offered where it shows");
    Dev breathes("Pad","HID: /dev/9",{{"Direct",PL},{"Breathing",MS}},8); TrapShackSync::Config c; c.fill_in=false; c.state.effect=EFFECT_BREATHING; expect(!TrapShackSync::Drives(&breathes,c),"one color: the device's own effect plays"); c.state.two_colors=true; c.state.second=blue; expect(TrapShackSync::Drives(&breathes,c),"second color: drawn, a device's own effect has just one");
    TrapShackSync::Config back=TrapShackSync::ConfigFromJson(TrapShackSync::ConfigToJson(c)); expect(back.state.two_colors && back.state.second==blue && !TrapShackSync::ConfigFromJson(json::object()).state.two_colors,"second color: remembered, and off when never set"); }
  printf("%s\n", fails?"FAILURES":"all sync tests passed"); fflush(stdout); _Exit(fails); }
