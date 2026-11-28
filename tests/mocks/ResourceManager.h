#pragma once
#include <atomic>
#include "SettingsManager.h"
#include "filesystem.h"
class ResourceManager { public: static ResourceManager* get(){ static ResourceManager r; return &r; } SettingsManager sm; std::atomic<int> rescans{0};
  SettingsManager* GetSettingsManager(){ return &sm; } bool IsLocalClient(){ return false; } void RescanDevices(){ rescans++; } };
