// TrapShack RGB test: Crash/freeze guard (breadcrumbs, strikes, Try again) and the late-device retry at startup.
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdio>
#include <fstream>
#include <thread>
#include "LogManager.h"
#include "DetectionManager.h"
#include "ResourceManager.h"
#include "TrapShackReliability.h"
#include "TrapShackLighting.h"
LogManager* LogManager::instance = nullptr; LogManager::LogManager() {} LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager m; return &m; } void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}
class Dev : public RGBController { public: Dev(const char* n, const char* loc){ name=n; location=loc; flags=CONTROLLER_FLAG_LOCAL; }
  ~Dev(){ Shutdown(); AccessMutex.unlock(); } void DeviceUpdateLEDs() override {} void DeviceUpdateMode() override {} void DeviceUpdateZoneLEDs(int) override {} void DeviceUpdateSingleLED(int) override {} };
int fails=0; void expect(bool c,const char*m){ printf("%s %s\n",c?"PASS":"FAIL",m); if(!c)fails++; }
int main(){
  auto& sm=*ResourceManager::get()->GetSettingsManager(); auto* dm=DetectionManager::get();
  filesystem::path dir="/tmp/reltest"; filesystem::create_directories(dir);
  // simulate a previous run that died inside "Bad Detector" twice
  { std::ofstream(dir/"detection.crumb") << "Bad Detector"; }
  TrapShackSafety::Init(dir, false);
  expect(!TrapShackSafety::IsQuarantined("Bad Detector"),"one crash is a strike, not a skip");
  expect(sm.GetSettings(TrapShackSafety::SETTINGS_KEY)["strikes"]["Bad Detector"]==1,"strike recorded");
  // re-init simulation is guarded; emulate second crash by editing state directly via API path:
  TrapShackSafety::BeginDetector("Bad Detector");
  { std::ifstream in(dir/"detection.crumb"); std::string s; std::getline(in,s); expect(s=="Bad Detector","crumb written while detector runs"); }
  TrapShackSafety::EndDetector();
  expect(!filesystem::exists(dir/"detection.crumb"),"crumb removed once the detector got through, scan or not");
  expect(sm.GetSettings(TrapShackSafety::SETTINGS_KEY)["strikes"].empty(),"clean run forgives the strike");
  TrapShackSafety::DetectionFinished(); expect(!filesystem::exists(dir/"detection.crumb"),"crumb removed after detection");
  // app clears/sets quarantine through settings
  nlohmann::json q; q["quarantined"]["Frozen One"]="froze"; q["strikes"]=nlohmann::json::object(); sm.SetSettings(TrapShackSafety::SETTINGS_KEY,q);
  expect(TrapShackSafety::IsQuarantined("Frozen One"),"quarantine picked up from settings");
  q["quarantined"]=nlohmann::json::object(); sm.SetSettings(TrapShackSafety::SETTINGS_KEY,q);
  expect(!TrapShackSafety::IsQuarantined("Frozen One"),"Try again clears it");
  // one that never comes back, running through the waits below
  TrapShackSafety::BeginDetector("Stuck One");
  // ---- boot retry ----
  Dev kb("Keyboard","HID: x"), ram("RAM","I2C: SMBus 0x58"), strip("WLED Desk","WLED: aa:bb"), fan("Lian Li UNI FAN SL Wireless","Lian Li Wireless: 01");
  nlohmann::json exp; exp["expected"][TrapShackLighting::ControllerKey(&ram)]=0; exp["expected"][TrapShackLighting::ControllerKey(&strip)]=0; exp["expected"]["SMBus (motherboard and RAM lighting)"]=0;
  sm.SetSettings(TrapShackBootRetry::SETTINGS_KEY, exp);
  TrapShackBootRetry::Start();
  // boot: network and SMBus not ready -> only keyboard + fan present
  dm->list={&kb,&fan}; dm->i2c_failed=true; dm->Signal(DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE);
  expect(sm.GetSettings(TrapShackBootRetry::SETTINGS_KEY)==exp,"expected list untouched while waiting");
  printf("  (waiting for the first retry...)\n"); std::this_thread::sleep_for(std::chrono::seconds(21));
  expect(ResourceManager::get()->rescans==1,"rescan after ~20 s");
  dm->list={&kb,&fan,&ram}; dm->i2c_failed=false; dm->Signal(DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE); // SMBus back, WLED still not
  printf("  (waiting for the second retry...)\n"); std::this_thread::sleep_for(std::chrono::seconds(41));
  expect(ResourceManager::get()->rescans==2,"second rescan ~60 s after boot");
  dm->list={&kb,&fan,&ram}; dm->Signal(DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE);
  auto out=sm.GetSettings(TrapShackBootRetry::SETTINGS_KEY)["expected"];
  expect(out.value(TrapShackLighting::ControllerKey(&strip),-1)==1,"still-missing device remembered with one miss");
  expect(out.value(TrapShackLighting::ControllerKey(&ram),-1)==0 && out.contains("SMBus (motherboard and RAM lighting)"),"found devices expected next time");
  expect(!out.contains(TrapShackLighting::ControllerKey(&kb)) && !out.contains(TrapShackLighting::ControllerKey(&fan)),"self-healing devices not waited for");
  std::this_thread::sleep_for(std::chrono::seconds(1)); expect(ResourceManager::get()->rescans==2,"no more retries after boot");
  // user rescans later do not trigger retries
  dm->list={&kb}; dm->Signal(DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE); std::this_thread::sleep_for(std::chrono::seconds(1));
  expect(ResourceManager::get()->rescans==2,"normal rescans never loop");
  expect(!TrapShackSafety::IsQuarantined("Stuck One"),"a slow detector gets its 90 s");
  for(int i=0;i<45 && !TrapShackSafety::IsQuarantined("Stuck One");i++) std::this_thread::sleep_for(std::chrono::seconds(1));
  expect(TrapShackSafety::IsQuarantined("Stuck One"),"then it is skipped from now on");
  printf("%s\n",fails?"FAILURES":"all reliability tests passed"); fflush(stdout); _Exit(fails); }
