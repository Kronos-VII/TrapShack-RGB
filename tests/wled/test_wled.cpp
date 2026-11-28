// TrapShack RGB test: WLED against a simulated device (fake_wled.py): mDNS discovery, JSON effects, DDP streaming, Off.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>
#include "LogManager.h"
#include "WLEDController.h"
#include "RGBController_WLED.h"
#include "TrapShackLighting.h"
LogManager* LogManager::instance = nullptr; LogManager::LogManager() {} LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager m; return &m; } void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}
int fails=0; void expect(bool c,const char*m){ printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++; }
std::string logtxt(){ std::ifstream f("/tmp/wled_log.txt"); std::stringstream ss; ss<<f.rdbuf(); return ss.str(); }
int main(){
  auto ips = WLED::Discover(1500);
  printf("  discovered: "); for(auto&i:ips) printf("%s ",i.c_str()); printf("\n");
  expect(!ips.empty(),"WLED found by mDNS");
  WLEDInfo info; expect(!ips.empty() && WLED::Query(ips[0], info),"JSON API read");
  expect(info.led_count==60 && info.name=="Desk Strip" && info.segments.size()==2,"info parsed (60 LEDs, 2 segments)");
  RGBController_WLED c(info);
  std::string modes; for(unsigned i=0;i<c.GetModeCount();i++) modes += c.GetModeName(i)+", ";
  printf("  modes: %s\n", modes.c_str());
  expect(c.GetModeCount()==9,"all effects mapped to WLED's own");
  expect(c.GetLocation()=="WLED: a1b2c3d4e5f6","stable location from MAC");
  int r; int m = TrapShackLighting::FindMode(&c, EFFECT_STATIC, &r);
  expect(c.GetModeName(m)=="Static","static colour uses WLED Solid, not a live stream");
  TrapShackLightingState st; st.effect=EFFECT_BREATHING; st.color=ToRGBColor(255,0,0); st.speed=100; st.brightness=50;
  TrapShackLighting::Apply(&c, st, TrapShackLighting::APPLY_FINAL); c.WaitForDeviceUpdate(); std::this_thread::sleep_for(std::chrono::milliseconds(300));
  std::string lg=logtxt(); printf("  last post: %s\n", lg.substr(lg.rfind("post")).c_str());
  expect(lg.find("\"fx\":2")!=std::string::npos && lg.find("\"sx\":255")!=std::string::npos && lg.find("[255,0,0]")!=std::string::npos,"breathing sent as WLED Breathe, red, full speed");
  expect(lg.find("\"bri\":127")!=std::string::npos && lg.find("\"id\":1")!=std::string::npos,"brightness and every segment");
  // Direct streaming
  c.SetActiveMode(0); c.SetAllColors(ToRGBColor(0,255,0)); c.UpdateMode(); c.UpdateLEDs(); c.WaitForDeviceUpdate();
  std::this_thread::sleep_for(std::chrono::milliseconds(2300));
  lg=logtxt(); size_t n=0, p=0; while((p=lg.find("ddp",p))!=std::string::npos){ n++; p++; }
  printf("  ddp packets: %zu\n", n);
  expect(n>=3,"direct mode streams and keeps WLED live (keep-alive)");
  st.effect=EFFECT_OFF; TrapShackLighting::Apply(&c, st, TrapShackLighting::APPLY_FINAL); c.WaitForDeviceUpdate(); std::this_thread::sleep_for(std::chrono::milliseconds(300));
  lg=logtxt(); size_t n2=0; p=0; while((p=lg.find("ddp",p))!=std::string::npos){ n2++; p++; }
  std::this_thread::sleep_for(std::chrono::milliseconds(1500)); lg=logtxt(); size_t n3=0; p=0; while((p=lg.find("ddp",p))!=std::string::npos){ n3++; p++; }
  expect(n3==n2,"stream stops when leaving Direct");
  expect(lg.find("\"on\":false")!=std::string::npos && lg.find("\"live\":false")!=std::string::npos,"Off turns WLED off and leaves live mode");
  printf("%s\n", fails?"FAILURES":"all WLED tests passed"); fflush(stdout); _Exit(fails); }
