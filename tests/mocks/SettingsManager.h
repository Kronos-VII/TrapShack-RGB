#pragma once
#include <map>
#include <string>
#include <mutex>
#include "nlohmann/json.hpp"
typedef void (*SettingsManagerCallback)(void *, unsigned int);
enum { SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED, SETTINGSMANAGER_UPDATE_REASON_SETTINGS_SCHEMA_UPDATED };
class SettingsManager { public:
  std::map<std::string, nlohmann::json> data; std::mutex m, cbm; SettingsManagerCallback cb=nullptr; void* arg=nullptr;
  nlohmann::json GetSettings(std::string k){ std::lock_guard<std::mutex> l(m); return data.count(k)?data[k]:nlohmann::json(); }
  void SetSettings(std::string k, nlohmann::json v){ { std::lock_guard<std::mutex> l(m); data[k]=v; } std::lock_guard<std::mutex> l(cbm); if(cb) cb(arg, SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED); }
  void SaveSettings(){ saves++; } int saves=0;
  void RegisterSettingsManagerCallback(SettingsManagerCallback c, void* a){ cb=c; arg=a; }
};
