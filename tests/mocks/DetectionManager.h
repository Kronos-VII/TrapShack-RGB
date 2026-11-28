#pragma once
#include <vector>
#include <mutex>
#include "RGBController.h"
typedef void (*DetectionCallback)(void *, unsigned int);
enum { DETECTIONMANAGER_UPDATE_REASON_I2C_BUS_REGISTERED, DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_REGISTERED, DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_UNREGISTERED, DETECTIONMANAGER_UPDATE_REASON_RGBCONTROLLER_LIST_CLEARED, DETECTIONMANAGER_UPDATE_REASON_DETECTION_STARTED, DETECTIONMANAGER_UPDATE_REASON_DETECTION_PROGRESS_CHANGED, DETECTIONMANAGER_UPDATE_REASON_DETECTION_COMPLETE };
class DetectionManager { public:
  static DetectionManager* get(){ static DetectionManager d; return &d; }
  std::vector<RGBController*> list; std::mutex m; std::vector<std::pair<DetectionCallback,void*>> cbs; bool i2c_failed=false;
  void LockRGBControllers(){ m.lock(); } void UnlockRGBControllers(){ m.unlock(); }
  std::vector<RGBController*>& GetRGBControllers(){ return list; }
  void RegisterDetectionCallback(DetectionCallback c, void* a){ cbs.push_back({c,a}); }
  bool GetI2CInterfaceFailed(){ return i2c_failed; }
  void Signal(unsigned int r){ for(auto&c:cbs) c.first(c.second,r); }
};
