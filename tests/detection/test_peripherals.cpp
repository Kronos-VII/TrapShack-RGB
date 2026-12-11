// Keyboards, mice and the like stay off until they are switched on: the real
// DetectionManager, on made-up USB devices.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "DetectionManager.h"
#include "LogManager.h"
#include "ResourceManager.h"
#include "TrapShackPeripherals.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

LogManager* LogManager::instance = nullptr;
LogManager::LogManager() {}
LogManager::~LogManager() {}
LogManager* LogManager::get() { static LogManager log; return &log; }
void LogManager::LogEntry(const char*, int, unsigned int, const char*, ...) {}
unsigned int LogManager::GetLogLevel() { return LL_INFO; }

namespace
{

const char* const KEYBOARD  = "Wooting 60HEv2";
const char* const HUB       = "Lian Li Uni Hub";
const char* const LAMPARRAY = "HID LampArray Device";
const char* const QMK       = "My own keyboard";

int                         failures = 0;
std::vector<std::string>    opened;         // detectors that ran, in order
std::vector<std::string>    written;        // devices that were sent colours
std::vector<std::string>    released;       // devices let go of

void Check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += ok ? 0 : 1;
}

class FakeLight : public RGBController
{
public:
    explicit FakeLight(const std::string& new_name)
    {
        name = new_name;
        leds.resize(1);
        colors.resize(1);
        modes.resize(1);
    }

    ~FakeLight()
    {
        released.push_back(name);
        Shutdown();
    }

    void DeviceUpdateLEDs() override            { written.push_back(name); }
    void DeviceUpdateZoneLEDs(int) override     { written.push_back(name); }
    void DeviceUpdateSingleLED(int) override    { written.push_back(name); }
    void DeviceUpdateMode() override            { written.push_back(name); }
};

DetectedControllers Detect(hid_device_info*, const std::string& name)
{
    opened.push_back(name);
    return { new FakeLight(name) };
}

DetectedControllers DetectWrapped(hidapi_wrapper, hid_device_info* info, const std::string& name)
{
    return Detect(info, name);
}

DetectedControllers DetectLaptop()
{
    return Detect(nullptr, "HP Omen 4-Zone Laptop Keyboard");
}

REGISTER_HID_DETECTOR_PU(KEYBOARD, Detect, 0x31E3, 0x1342, 0xFF55, 0x01);
REGISTER_HID_DETECTOR(HUB, Detect, 0x0CF2, 0x7750);
REGISTER_HID_DETECTOR_PU_ONLY(LAMPARRAY, Detect, 0x59, 0x01);
REGISTER_HID_DETECTOR(QMK, Detect, 0x1209, 0x0001);
REGISTER_HID_WRAPPED_DETECTOR("ASUS ROG Strix SCAR 15", DetectWrapped, 0x0B05, 0x1866);
REGISTER_DETECTOR("HP Omen 4-Zone Laptop Keyboard", DetectLaptop);

// The keyboard has two parts; its lighting part looks like any Windows lighting device
struct UsbDevice { unsigned short vid, pid, page, usage; };

const UsbDevice USB[] =
{
    { 0x31E3, 0x1342, 0xFF55, 0x01 },
    { 0x31E3, 0x1342, 0x0059, 0x01 },
    { 0x0CF2, 0x7750, 0xFF72, 0xA1 },
    { 0x1209, 0x0001, 0xFF60, 0x61 },
    { 0x0B05, 0x1866, 0xFF31, 0x79 },
};

SettingsManager* Settings() { return ResourceManager::get()->GetSettingsManager(); }

void Scan()
{
    opened.clear();
    written.clear();
    released.clear();

    DetectionManager::get()->BeginDetection();
    DetectionManager::get()->WaitForDetection();

    for(RGBController* controller : DetectionManager::get()->GetRGBControllers())
    {
        controller->UpdateLEDs();
        controller->WaitForDeviceUpdate();
    }
}

bool Has(const std::vector<std::string>& list, const char* name)
{
    return std::find(list.begin(), list.end(), name) != list.end();
}

TrapShackPeripherals::Entry Find(const char* name)
{
    for(const TrapShackPeripherals::Entry& entry : TrapShackPeripherals::List())
    {
        if(entry.name == name) return entry;
    }
    return {};
}

void SafeMode(bool on)
{
    nlohmann::json detectors = Settings()->GetSettings("Detectors");
    detectors["hid_safe_mode"] = on;
    Settings()->SetSettings("Detectors", detectors);
}

} // namespace

int main()
{
    Settings()->SetSettings("QMKTrapShackRGBDevices", { { "devices", { { { "name", QMK } } } } });

    Scan();
    Check(opened == std::vector<std::string>{ HUB }, "a first scan opens the fan hub and no keyboard or mouse");
    Check(written == std::vector<std::string>{ HUB }, "colours go to the fan hub only");

    SafeMode(true);
    Scan();
    Check(opened == std::vector<std::string>{ HUB }, "safe mode scanning leaves them alone too");
    SafeMode(false);

    const std::vector<TrapShackPeripherals::Entry> all = TrapShackPeripherals::List();
    Check(all.size() > 500, "every supported keyboard and mouse is listed");
    Check(std::none_of(all.begin(), all.end(), [](const TrapShackPeripherals::Entry& e) { return e.on; }), "all of them off");
    Check(std::none_of(all.begin(), all.end(), [](const TrapShackPeripherals::Entry& e) { return e.name == HUB; }), "the fan hub is not among them");
    Check(Find(KEYBOARD).found && Find(KEYBOARD).kind == "keyboard", "the plugged-in keyboard is known to be there");
    Check(Find(QMK).found, "so is one added by hand");
    Check(!Find("Razer Huntsman").name.empty() && !Find("Razer Huntsman").found, "one that is not plugged in is just listed");

    TrapShackPeripherals::Set(KEYBOARD, true);
    Scan();
    Check(Has(opened, KEYBOARD) && Has(written, KEYBOARD), "switched on, it lights up after a rescan");
    Check(Find(KEYBOARD).on, "and is listed as on");
    Check(!Has(opened, QMK) && !Has(opened, LAMPARRAY), "nothing else came on with it");

    TrapShackPeripherals::Set(KEYBOARD, false);
    Scan();
    Check(Has(released, KEYBOARD), "switched off, it is let go of");
    Check(!Has(opened, KEYBOARD) && !Has(written, KEYBOARD), "and never opened or written to again");

    TrapShackPeripherals::Set(LAMPARRAY, true);
    Scan();
    Check(!Has(opened, LAMPARRAY), "the catch-all lighting driver does not pick up a keyboard that is off");
    TrapShackPeripherals::Set(LAMPARRAY, false);

    nlohmann::json detectors = Settings()->GetSettings("Detectors");
    detectors["detectors"][KEYBOARD] = false;
    Settings()->SetSettings("Detectors", detectors);
    TrapShackPeripherals::Set(KEYBOARD, true);
    Scan();
    Check(Has(opened, KEYBOARD), "switching on wins over an old entry in the supported device list");

    std::printf("%d failed\n", failures);
    std::fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1);
}

// hidapi, with the devices above
extern "C"
{
hid_device_info* hid_enumerate(unsigned short vid, unsigned short pid)
{
    hid_device_info* first = nullptr;

    for(const UsbDevice& device : USB)
    {
        if((vid != 0 && vid != device.vid) || (pid != 0 && pid != device.pid)) continue;

        hid_device_info* info   = new hid_device_info();
        info->path              = new char[8]();
        info->vendor_id         = device.vid;
        info->product_id        = device.pid;
        info->usage_page        = device.page;
        info->usage             = device.usage;
        info->interface_number  = -1;
        info->next              = first;
        first                   = info;
        std::strcpy(info->path, "fake");
    }
    return first;
}

void hid_free_enumeration(hid_device_info* info)
{
    while(info != nullptr)
    {
        hid_device_info* next = info->next;
        delete[] info->path;
        delete info;
        info = next;
    }
}

int             hid_init()                                                              { return 0; }
int             hid_exit()                                                              { return 0; }
hid_device*     hid_open_path(const char*)                                              { return nullptr; }
void            hid_close(hid_device*)                                                  {}
int             hid_write(hid_device*, const unsigned char*, size_t)                    { return -1; }
int             hid_send_feature_report(hid_device*, const unsigned char*, size_t)      { return -1; }
int             hid_get_feature_report(hid_device*, unsigned char*, size_t)             { return -1; }
int             hid_get_input_report(hid_device*, unsigned char*, size_t)               { return -1; }
int             hid_get_serial_number_string(hid_device*, wchar_t*, size_t)             { return -1; }
const wchar_t*  hid_error(hid_device*)                                                  { return L""; }
}

std::vector<SerialDeviceInfo> find_usb_serial_ports() { return {}; }
