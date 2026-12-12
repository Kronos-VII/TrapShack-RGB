#-----------------------------------------------------------------------------------------------#
# TrapShack RGB QMake Project                                                                   #
#                                                                                               #
#   Based on work by Adam Honse (CalcProgrammer1)       5/25/2020                               #
#-----------------------------------------------------------------------------------------------#

#-----------------------------------------------------------------------------------------------#
# Qt Configuration                                                                              #
#-----------------------------------------------------------------------------------------------#
QT +=                                                                                           \
    core                                                                                        \
    gui                                                                                         \

#-----------------------------------------------------------------------------------------------#
# Set compiler to use C++17 to make std::filesystem available                                   #
#-----------------------------------------------------------------------------------------------#
CONFIG +=   c++17                                                                               \
            silent                                                                              \
            precompile_header                                                                   \

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

#-----------------------------------------------------------------------------------------------#
# The new interface is Qt Quick (QML) hosted in the window                                      #
#-----------------------------------------------------------------------------------------------#
QT += qml quick quickwidgets
win32: QT += gui-private

#-----------------------------------------------------------------------------------------------#
# Application Configuration                                                                     #
#-----------------------------------------------------------------------------------------------#
MAJOR       = 1
MINOR       = 0

VERSION_NUM = $$MAJOR"."$$MINOR".0"
VERSION_STR = $$MAJOR"."$$MINOR

VERSION_DEB = $$VERSION_NUM
VERSION_WIX = $$VERSION_NUM
VERSION_AUR = $$VERSION_NUM
VERSION_RPM = $$VERSION_NUM

TARGET      = TrapShackRGB
TEMPLATE    = app

#-----------------------------------------------------------------------------------------------#
# Automatically generated build information                                                     #
#-----------------------------------------------------------------------------------------------#
win32:BUILDDATE         = $$system(date /t)
linux:BUILDDATE         = $$system(date -R -d "@${SOURCE_DATE_EPOCH:-$(date +%s)}")
freebsd:BUILDDATE       = $$system(date -j -R -r "${SOURCE_DATE_EPOCH:-$(date +%s)}")
macx:BUILDDATE          = $$system(date -j -R -r "${SOURCE_DATE_EPOCH:-$(date +%s)}")
GIT_COMMIT_ID           = $$system(git log -n 1 --pretty=format:"%H")
GIT_COMMIT_DATE         = $$system(git log -n 1 --pretty=format:"%ci")

unix {
    GIT_BRANCH          = $$system(sh scripts/git-get-branch.sh)
}
else {
    GIT_BRANCH          = $$system(powershell -ExecutionPolicy Bypass -File scripts/git-get-branch.ps1)
}

DEFINES +=                                                                                      \
    VERSION_STRING=\\"\"\"$$VERSION_STR\\"\"\"                                                  \
    BUILDDATE_STRING=\\"\"\"$$BUILDDATE\\"\"\"                                                  \
    GIT_COMMIT_ID=\\"\"\"$$GIT_COMMIT_ID\\"\"\"                                                 \
    GIT_COMMIT_DATE=\\"\"\"$$GIT_COMMIT_DATE\\"\"\"                                             \
    GIT_BRANCH=\\"\"\"$$GIT_BRANCH\\"\"\"

#-----------------------------------------------------------------------------------------------#
# tinyuz (MIT) - compresses RGB animations uploaded to Lian Li wireless devices                 #
#-----------------------------------------------------------------------------------------------#
DEFINES += _IS_USED_MULTITHREAD=0

INCLUDEPATH += dependencies/tinyuz

#-----------------------------------------------------------------------------------------------#
# AIO coolers and temperature screens (aio/, kept apart from the OpenRGB code)                  #
#   frame fitting and live faces everywhere (the app previews them); devices, the service hub   #
#   and the screen player on Windows                                                            #
#-----------------------------------------------------------------------------------------------#
INCLUDEPATH +=                                                                                  \
    aio/include                                                                                 \
    aio/faces                                                                                   \
    aio/service                                                                                 \
    aio/ui                                                                                      \

HEADERS +=                                                                                      \
    aio/include/aio/frame.h                                                                     \
    aio/include/aio/clip.h                                                                      \
    aio/include/aio/layout.h                                                                    \
    aio/include/aio/types.h                                                                     \
    aio/faces/TrapShackScreenFaces.h                                                            \
    aio/ui/TrapShackScreens.h                                                                   \

SOURCES +=                                                                                      \
    aio/src/frame.cpp                                                                           \
    aio/src/clip.cpp                                                                            \
    aio/src/layout.cpp                                                                          \
    aio/faces/TrapShackScreenFaces.cpp                                                          \
    aio/ui/TrapShackScreens.cpp                                                                 \

win32:INCLUDEPATH += aio/windows

win32:HEADERS +=                                                                                \
    aio/include/aio/background_screen.h                                                         \
    aio/include/aio/des.h                                                                       \
    aio/include/aio/driver.h                                                                    \
    aio/include/aio/guarded.h                                                                   \
    aio/include/aio/pacer.h                                                                     \
    aio/include/aio/policy.h                                                                    \
    aio/include/aio/registry.h                                                                  \
    aio/include/aio/ryujin3.h                                                                   \
    aio/include/aio/ryujin3_protocol.h                                                          \
    aio/include/aio/transport.h                                                                 \
    aio/include/aio/turzx.h                                                                     \
    aio/service/TrapShackCoolerHub.h                                                            \
    aio/service/TrapShackCoolers.h                                                              \
    aio/service/TrapShackPlayerProcess.h                                                        \
    aio/windows/ArmouryPrograms.h                                                               \
    aio/windows/HidapiChannel.h                                                                 \
    aio/windows/UsbSerial.h                                                                     \
    aio/windows/WindowsJpeg.h                                                                   \
    aio/windows/WinUsbBulk.h                                                                    \
    aio/faces/TrapShackScreenPlayer.h                                                           \

win32:SOURCES +=                                                                                \
    aio/src/background_screen.cpp                                                               \
    aio/src/des.cpp                                                                             \
    aio/src/guarded.cpp                                                                         \
    aio/src/policy.cpp                                                                          \
    aio/src/registry.cpp                                                                        \
    aio/src/ryujin3.cpp                                                                         \
    aio/src/ryujin3_protocol.cpp                                                                \
    aio/src/turzx.cpp                                                                           \
    aio/service/TrapShackCoolerHub.cpp                                                          \
    aio/service/TrapShackCoolers.cpp                                                            \
    aio/service/TrapShackPlayerProcess.cpp                                                      \
    aio/windows/ArmouryPrograms.cpp                                                             \
    aio/windows/HidapiChannel.cpp                                                               \
    aio/windows/UsbSerial.cpp                                                                   \
    aio/windows/WindowsJpeg.cpp                                                                 \
    aio/windows/WinUsbBulk.cpp                                                                  \
    aio/faces/TrapShackScreenPlayer.cpp                                                         \

win32:LIBS +=                                                                                   \
    -lsetupapi                                                                                  \
    -lcfgmgr32                                                                                  \
    -lwinusb                                                                                    \
    -lwindowscodecs                                                                             \

SOURCES +=                                                                                      \
    dependencies/tinyuz/tinyuz/compress/tuz_enc.cpp                                             \
    dependencies/tinyuz/tinyuz/compress/tuz_enc_private/tuz_enc_clip.cpp                        \
    dependencies/tinyuz/tinyuz/compress/tuz_enc_private/tuz_enc_code.cpp                        \
    dependencies/tinyuz/tinyuz/compress/tuz_enc_private/tuz_enc_match.cpp                       \
    dependencies/tinyuz/tinyuz/compress/tuz_enc_private/tuz_sstring.cpp                         \
    dependencies/tinyuz/HDiffPatch/libHDiffPatch/HDiff/private_diff/libdivsufsort/divsufsort.cpp

#-----------------------------------------------------------------------------------------------#
# TrapShack RGB dynamically added sources                                                       #
#-----------------------------------------------------------------------------------------------#
FORMS += $$files("qt/*.ui", true)

GUI_H               = $$files("qt/*.h", true)
GUI_CPP             = $$files("qt/*.cpp", true)

for(iter, $$list($$GUI_H)) {
    GUI_INCLUDES += $$dirname(iter)
}
GUI_INCLUDES        = $$unique(GUI_INCLUDES)

CONTROLLER_H        = $$files("Controllers/*.h", true)
CONTROLLER_CPP      = $$files("Controllers/*.cpp", true)

for(iter, $$list($$CONTROLLER_H)) {
    CONTROLLER_INCLUDES += $$dirname(iter)
}
CONTROLLER_INCLUDES = $$unique(CONTROLLER_INCLUDES)

#-----------------------------------------------------------------------------------------------#
# Remove OS-specific files from the overall controller headers and sources lists                #
# The suffixes _Windows, _Linux, _FreeBSD, and _MacOS are usable to denote that a file only     #
# applies to one or more OSes.  The suffixes may be combined such as <file>_Windows_Linux.cpp.  #
#-----------------------------------------------------------------------------------------------#
CONTROLLER_H_WINDOWS    = $$files("Controllers/*_Windows*.h",   true)
CONTROLLER_CPP_WINDOWS  = $$files("Controllers/*_Windows*.cpp", true)
CONTROLLER_H_LINUX      = $$files("Controllers/*_Linux*.h",     true)
CONTROLLER_CPP_LINUX    = $$files("Controllers/*_Linux*.cpp",   true)
CONTROLLER_H_FREEBSD    = $$files("Controllers/*_FreeBSD*.h",   true)
CONTROLLER_CPP_FREEBSD  = $$files("Controllers/*_FreeBSD*.cpp", true)
CONTROLLER_H_MACOS      = $$files("Controllers/*_MacOS*.h",     true)
CONTROLLER_CPP_MACOS    = $$files("Controllers/*_MacOS*.cpp",   true)

CONTROLLER_H           -= $$CONTROLLER_H_WINDOWS
CONTROLLER_H           -= $$CONTROLLER_H_LINUX
CONTROLLER_H           -= $$CONTROLLER_H_FREEBSD
CONTROLLER_H           -= $$CONTROLLER_H_MACOS

CONTROLLER_CPP         -= $$CONTROLLER_CPP_WINDOWS
CONTROLLER_CPP         -= $$CONTROLLER_CPP_LINUX
CONTROLLER_CPP         -= $$CONTROLLER_CPP_FREEBSD
CONTROLLER_CPP         -= $$CONTROLLER_CPP_MACOS

HID_HOTPLUG_ENABLED = "false"

#-----------------------------------------------------------------------------------------------#
# TrapShack RGB Common                                                                          #
#-----------------------------------------------------------------------------------------------#
INCLUDEPATH +=                                                                                  \
    $$CONTROLLER_INCLUDES                                                                       \
    $$GUI_INCLUDES                                                                              \
    dependencies/ColorWheel                                                                     \
    dependencies/CRCpp/                                                                         \
    dependencies/hueplusplus-1.2.0/include                                                      \
    dependencies/hueplusplus-1.2.0/include/hueplusplus                                          \
    dependencies/httplib                                                                        \
    dependencies/json/                                                                          \
    dependencies/mdns                                                                           \
    dmiinfo/                                                                                    \
    hidapi_wrapper/                                                                             \
    i2c_smbus/                                                                                  \
    i2c_tools/                                                                                  \
    interop/                                                                                    \
    net_port/                                                                                   \
    pci_ids/                                                                                    \
    scsiapi/                                                                                    \
    serial_port/                                                                                \
    super_io/                                                                                   \
    AutoStart/                                                                                  \
    KeyboardLayoutManager/                                                                      \
    RGBController/                                                                              \
    qt/                                                                                         \
    SPDAccessor/                                                                                \
    SuspendResume/                                                                              \
    dependencies/stb/

HEADERS +=                                                                                      \
    $$GUI_H                                                                                     \
    $$CONTROLLER_H                                                                              \
    Colors.h                                                                                    \
    dependencies/ColorWheel/ColorWheel.h                                                        \
    dependencies/json/nlohmann/json.hpp                                                         \
    fair_mutex.h                                                                                \
    JsonUtils.h                                                                                 \
    LogManager.h                                                                                \
    NetworkClient.h                                                                             \
    NetworkProtocol.h                                                                           \
    NetworkServer.h                                                                             \
    TrapShackRGBPluginInterface.h                                                                    \
    PluginManager.h                                                                             \
    ProfileManager.h                                                                            \
    ResourceManager.h                                                                           \
    ResourceManagerCallback.h                                                                   \
    SettingsManager.h                                                                           \
    DetectionManager.h                                                                          \
    dmiinfo/dmiinfo.h                                                                           \
    filesystem.h                                                                                \
    hidapi_wrapper/hidapi_wrapper.h                                                             \
    i2c_smbus/i2c_smbus.h                                                                       \
    i2c_tools/i2c_tools.h                                                                       \
    interop/DeviceGuard.h                                                                       \
    interop/DeviceGuardLock.h                                                                   \
    interop/DeviceGuardManager.h                                                                \
    net_port/net_port.h                                                                         \
    pci_ids/pci_ids.h                                                                           \
    scsiapi/scsiapi.h                                                                           \
    serial_port/find_usb_serial_port.h                                                          \
    serial_port/serial_port.h                                                                   \
    super_io/super_io.h                                                                         \
    MathUtils.h                                                                                 \
    StringUtils.h                                                                               \
    SuspendResume/SuspendResume.h                                                               \
    AutoStart/AutoStart.h                                                                       \
    KeyboardLayoutManager/KeyboardLayoutManager.h                                               \
    RGBController/RGBController.h                                                               \
    RGBController/RGBController_Dummy.h                                                         \
    RGBController/RGBControllerKeyNames.h                                                       \
    RGBController/RGBController_Network.h                                                       \
    startup/startup.h                                                                           \

SOURCES +=                                                                                      \
    $$GUI_CPP                                                                                   \
    $$CONTROLLER_CPP                                                                            \
    dependencies/ColorWheel/ColorWheel.cpp                                                      \
    dependencies/hueplusplus-1.2.0/src/Action.cpp                                               \
    dependencies/hueplusplus-1.2.0/src/APICache.cpp                                             \
    dependencies/hueplusplus-1.2.0/src/BaseDevice.cpp                                           \
    dependencies/hueplusplus-1.2.0/src/BaseHttpHandler.cpp                                      \
    dependencies/hueplusplus-1.2.0/src/Bridge.cpp                                               \
    dependencies/hueplusplus-1.2.0/src/BridgeConfig.cpp                                         \
    dependencies/hueplusplus-1.2.0/src/CLIPSensors.cpp                                          \
    dependencies/hueplusplus-1.2.0/src/ColorUnits.cpp                                           \
    dependencies/hueplusplus-1.2.0/src/EntertainmentMode.cpp                                    \
    dependencies/hueplusplus-1.2.0/src/ExtendedColorHueStrategy.cpp                             \
    dependencies/hueplusplus-1.2.0/src/ExtendedColorTemperatureStrategy.cpp                     \
    dependencies/hueplusplus-1.2.0/src/Group.cpp                                                \
    dependencies/hueplusplus-1.2.0/src/HueCommandAPI.cpp                                        \
    dependencies/hueplusplus-1.2.0/src/HueDeviceTypes.cpp                                       \
    dependencies/hueplusplus-1.2.0/src/HueException.cpp                                         \
    dependencies/hueplusplus-1.2.0/src/Light.cpp                                                \
    dependencies/hueplusplus-1.2.0/src/ModelPictures.cpp                                        \
    dependencies/hueplusplus-1.2.0/src/NewDeviceList.cpp                                        \
    dependencies/hueplusplus-1.2.0/src/Scene.cpp                                                \
    dependencies/hueplusplus-1.2.0/src/Schedule.cpp                                             \
    dependencies/hueplusplus-1.2.0/src/Sensor.cpp                                               \
    dependencies/hueplusplus-1.2.0/src/SimpleBrightnessStrategy.cpp                             \
    dependencies/hueplusplus-1.2.0/src/SimpleColorHueStrategy.cpp                               \
    dependencies/hueplusplus-1.2.0/src/SimpleColorTemperatureStrategy.cpp                       \
    dependencies/hueplusplus-1.2.0/src/StateTransaction.cpp                                     \
    dependencies/hueplusplus-1.2.0/src/TimePattern.cpp                                          \
    dependencies/hueplusplus-1.2.0/src/UPnP.cpp                                                 \
    dependencies/hueplusplus-1.2.0/src/Utils.cpp                                                \
    dependencies/hueplusplus-1.2.0/src/ZLLSensors.cpp                                           \
    startup/startup.cpp                                                                         \
    cli.cpp                                                                                     \
    DetectionManager.cpp                                                                        \
    dmiinfo/dmiinfo.cpp                                                                         \
    JsonUtils.cpp                                                                               \
    LogManager.cpp                                                                              \
    NetworkClient.cpp                                                                           \
    NetworkProtocol.cpp                                                                         \
    NetworkServer.cpp                                                                           \
    TrapShackRGBPluginAPI.cpp                                                                        \
    PluginManager.cpp                                                                           \
    ProfileManager.cpp                                                                          \
    ResourceManager.cpp                                                                         \
    SPDAccessor/DDR4DirectAccessor.cpp                                                          \
    SPDAccessor/DDR5DirectAccessor.cpp                                                          \
    SPDAccessor/SPDAccessor.cpp                                                                 \
    SPDAccessor/SPDDetector.cpp                                                                 \
    SPDAccessor/SPDWrapper.cpp                                                                  \
    SettingsManager.cpp                                                                         \
    i2c_smbus/i2c_smbus.cpp                                                                     \
    i2c_tools/i2c_tools.cpp                                                                     \
    interop/DeviceGuard.cpp                                                                     \
    interop/DeviceGuardLock.cpp                                                                 \
    interop/DeviceGuardManager.cpp                                                              \
    net_port/net_port.cpp                                                                       \
    serial_port/serial_port.cpp                                                                 \
    MathUtils.cpp                                                                               \
    StringUtils.cpp                                                                             \
    AutoStart/AutoStart.cpp                                                                     \
    KeyboardLayoutManager/KeyboardLayoutManager.cpp                                             \
    RGBController/RGBController.cpp                                                             \
    RGBController/RGBController_Dummy.cpp                                                       \
    RGBController/RGBControllerKeyNames.cpp                                                     \
    RGBController/RGBController_Network.cpp                                                     \
    RGBController/RGBController_Virtual.cpp                                                     \

PRECOMPILED_HEADER +=                                                                           \
    precompiled_header.h                                                                        \

RESOURCES +=                                                                                    \
    qt/resources.qrc                                                                            \
    qt/TrapShackQml/qml.qrc                                                                     \

#-----------------------------------------------------------------------------------------------#
# General configuration to decide if in-tree dependencies are used or not
#-----------------------------------------------------------------------------------------------#

!system_libe131:SOURCES += dependencies/libe131/src/e131.c
!system_libe131:INCLUDEPATH += dependencies/libe131/src/

#-----------------------------------------------------------------------------------------------#
# General configuration out-of-tree dependencies if in-tree are not used for systems
# who use pkg-config i.e. Unix-like. Also includes macOS as Homebrew uses pkg-config too.
#-----------------------------------------------------------------------------------------------#

unix {
    system_libe131 {
        CONFIG += link_pkgconfig
        PKGCONFIG += libe131
    }
}


#-----------------------------------------------------------------------------------------------#
# Windows-specific Configuration                                                                #
#-----------------------------------------------------------------------------------------------#
win32:QMAKE_CXXFLAGS += /utf-8
win32:INCLUDEPATH +=                                                                            \
    service                                                                                     \
    dependencies/display-library/include                                                        \
    dependencies/hidapi-hotplug-win/include                                                     \
    dependencies/libusb-1.0.27/include                                                          \
    dependencies/mbedtls-3.2.1/include                                                          \
    dependencies/NVFC                                                                           \
    dependencies/PawnIO                                                                         \
    i2c_smbus/Windows                                                                           \
    wmi/                                                                                        \

win32:SOURCES += $$CONTROLLER_CPP_WINDOWS

#-----------------------------------------------------------------------------------------------#
# Exclude controllers that depend on PawnIO from the 32-bit BUILDDATE_STRING                    #
#-----------------------------------------------------------------------------------------------#
win32:!contains(QMAKE_TARGET.arch, x86_64) {
    win32:SOURCES -=                                                                            \
        Controllers/ValveSteamMachineController/RGBController_ValveSteamMachine_Windows_Linux.cpp \
        Controllers/ValveSteamMachineController/ValveSteamMachineController_Windows.cpp         \
        Controllers/ValveSteamMachineController/ValveSteamMachineControllerDetect_Windows.cpp   \

    win32:HEADERS -=                                                                            \
        Controllers/ValveSteamMachineController/RGBController_ValveSteamMachine_Windows_Linux.h \
        Controllers/ValveSteamMachineController/ValveSteamMachineController_Windows.h           \
}

win32:SOURCES +=                                                                                \
    dependencies/hueplusplus-1.2.0/src/WinHttpHandler.cpp                                       \
    dependencies/NVFC/nvapi.cpp                                                                 \
    i2c_smbus/Windows/i2c_smbus_amdadl.cpp                                                      \
    i2c_smbus/Windows/i2c_smbus_nvapi.cpp                                                       \
    scsiapi/scsiapi_windows.c                                                                   \
    serial_port/find_usb_serial_port_win.cpp                                                    \
    SuspendResume/SuspendResume_Windows.cpp                                                     \
    wmi/wmi.cpp                                                                                 \
    AutoStart/AutoStart-Windows.cpp                                                             \
    service/TrapShackService.cpp                                                                \
    service/TrapShackHealth.cpp                                                                 \
    service/TrapShackFanHost.cpp                                                                \
    service/TrapShackPipe.cpp                                                                   \
    service/TrapShackFanBridge.cpp                                                              \
    service/TrapShackUniHubFans.cpp                                                             \
    service/TrapShackLianLiCommandFans.cpp                                                      \
    startup/main_Windows.cpp                                                                    \

win32:HEADERS += $$CONTROLLER_H_WINDOWS

win32:HEADERS +=                                                                                \
    dependencies/display-library/include/adl_defines.h                                          \
    dependencies/display-library/include/adl_sdk.h                                              \
    dependencies/display-library/include/adl_structures.h                                       \
    dependencies/NVFC/nvapi.h                                                                   \
    dependencies/PawnIO/PawnIOLib.h                                                             \
    i2c_smbus/Windows/i2c_smbus_amdadl.h                                                        \
    i2c_smbus/Windows/i2c_smbus_nvapi.h                                                         \
    i2c_smbus/Windows/i2c_smbus_pawnio.h                                                        \
    wmi/wmi.h                                                                                   \
    AutoStart/AutoStart-Windows.h                                                               \
    service/TrapShackService.h                                                                  \
    service/TrapShackHealth.h                                                                   \
    service/TrapShackFanHost.h                                                                  \
    service/TrapShackPipe.h                                                                     \
    service/TrapShackFanBridge.h                                                                \
    service/TrapShackUniHubFans.h                                                               \
    service/TrapShackLianLiCommandFans.h                                                        \
    SuspendResume/SuspendResume_Windows.h                                                       \

win32:contains(QMAKE_TARGET.arch, x86_64) {
    win32:SOURCES +=                                                                            \
        i2c_smbus/Windows/i2c_smbus_pawnio.cpp                                                  \
        super_io/super_io_pawnio.cpp                                                            \

    LIBS +=                                                                                     \
        -lws2_32                                                                                \
        -liphlpapi                                                                              \
        -L"$$PWD/dependencies/libusb-1.0.27/VS2019/MS64/dll" -llibusb-1.0                       \
        -L"$$PWD/dependencies/hidapi-hotplug-win/x64/" -lhidapi-hotplug                         \
        -L"$$PWD/dependencies/mbedtls-3.2.1/lib/x64/" -lmbedcrypto -lmbedtls -lmbedx509         \
        -L"$$PWD/dependencies/PawnIO/" -lPawnIOLib                                              \
}

win32:contains(QMAKE_TARGET.arch, x86) {
    win32:SOURCES +=                                                                            \
        super_io/super_io.cpp                                                                   \

    LIBS +=                                                                                     \
        -lws2_32                                                                                \
        -liphlpapi                                                                              \
        -L"$$PWD/dependencies/libusb-1.0.27/VS2019/MS32/dll" -llibusb-1.0                       \
        -L"$$PWD/dependencies/hidapi-hotplug-win/x86/" -lhidapi-hotplug                         \
        -L"$$PWD/dependencies/mbedtls-3.2.1/lib/x86/" -lmbedcrypto -lmbedtls -lmbedx509         \
}

win32:DEFINES -=                                                                                \
    UNICODE

win32:DEFINES +=                                                                                \
    _MBCS                                                                                       \
    WIN32                                                                                       \
    _CRT_SECURE_NO_WARNINGS                                                                     \
    _WINSOCK_DEPRECATED_NO_WARNINGS                                                             \
    WIN32_LEAN_AND_MEAN                                                                         \
    HID_HOTPLUG_ENABLED=1                                                                       \

win32:HID_HOTPLUG_ENABLED = "true"

#-----------------------------------------------------------------------------------------------#
# Windows icon and file details (shown in Task Manager, Properties and Windows Security)        #
# 6 - Build on this PC.bat sets TS_VERSION; other builds are 1.0.0.0                            #
#-----------------------------------------------------------------------------------------------#
win32 {
    TRAPSHACK_VERSION = $$(TS_VERSION)
    isEmpty(TRAPSHACK_VERSION): TRAPSHACK_VERSION = 1.0.0.0

    RC_FILE     = qt/TrapShackRGB.rc
    RC_DEFINES += TRAPSHACK_RC_NUMBERS=$$replace(TRAPSHACK_VERSION, \\., ",")                   \
                  TRAPSHACK_RC_TEXT=\\\"$$TRAPSHACK_VERSION\\\"
}

#-----------------------------------------------------------------------------------------------#
# Windows system libraries for the service, dark title bar and memory trimming                 #
#-----------------------------------------------------------------------------------------------#
win32:LIBS +=                                                                                   \
    -ladvapi32                                                                                  \
    -lshell32                                                                                   \
    -luser32                                                                                    \
    -ldwmapi                                                                                    \

win32:DISTFILES += \
    dependencies/PawnIO/modules/SmbusPIIX4.bin                                                  \
    dependencies/PawnIO/modules/SmbusI801.bin                                                   \
    dependencies/PawnIO/modules/LpcIO.bin

#-----------------------------------------------------------------------------------------------#
# Windows GitLab CI Configuration                                                               #
#-----------------------------------------------------------------------------------------------#
win32:CONFIG(debug, debug|release) {
    win32:DESTDIR = debug
}

win32:CONFIG(release, debug|release) {
    win32:DESTDIR = release
}

win32:OBJECTS_DIR = _intermediate_$$DESTDIR/.obj
win32:MOC_DIR     = _intermediate_$$DESTDIR/.moc
win32:RCC_DIR     = _intermediate_$$DESTDIR/.qrc
win32:UI_DIR      = _intermediate_$$DESTDIR/.ui

#-----------------------------------------------------------------------------------------------#
# Copy dependencies to output directory                                                         #
#-----------------------------------------------------------------------------------------------#

win32:contains(QMAKE_TARGET.arch, x86_64) {
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/libusb-1.0.27/VS2019/MS64/dll/libusb-1.0.dll)\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/hidapi-hotplug-win/x64/hidapi-hotplug.dll   )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/PawnIOLib.dll                        )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/SmbusPIIX4.bin               )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/SmbusI801.bin                )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/SmbusIntelSkylakeIMC.bin     )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/SmbusNCT6793.bin             )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/LpcIO.bin                    )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/PawnIO/modules/LedsValve.bin                )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    first.depends = $(first) copydata
    export(first.depends)
    export(copydata.commands)
    QMAKE_EXTRA_TARGETS += first copydata
}

win32:contains(QMAKE_TARGET.arch, x86) {
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/libusb-1.0.27/VS2019/MS32/dll/libusb-1.0.dll)\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)
    copydata.commands += -$(COPY_FILE) \"$$shell_path($$PWD/dependencies/hidapi-hotplug-win/x86/hidapi-hotplug.dll   )\" \"$$shell_path($$DESTDIR)\" $$escape_expand(\n\t)

    first.depends = $(first) copydata
    export(first.depends)
    export(copydata.commands)
    QMAKE_EXTRA_TARGETS += first copydata
}

#-----------------------------------------------------------------------------------------------#
# Linux-specific Configuration                                                                  #
#-----------------------------------------------------------------------------------------------#
contains(QMAKE_PLATFORM, linux) {
    CONFIG += link_pkgconfig

    PKGCONFIG +=                                                                                \
    libusb-1.0

    TARGET = $$lower($$TARGET)

    HEADERS += $$CONTROLLER_H_LINUX

    HEADERS +=                                                                                  \
    dependencies/NVFC/nvapi.h                                                                   \
    i2c_smbus/Linux/i2c_smbus_linux.h                                                           \
    SPDAccessor/EE1004Accessor_Linux.h                                                          \
    SPDAccessor/SPD5118Accessor_Linux.h                                                         \
    SuspendResume/SuspendResume_Linux_FreeBSD.h                                                 \
    super_io/super_io.h                                                                         \

    #-------------------------------------------------------------------------------------------#
    # AutoStart implementation - Flatpak uses portal-based autostart, Linux uses desktop files  #
    #   Auto-detect Flatpak build environment via /.flatpak-info file                           #
    #-------------------------------------------------------------------------------------------#
    exists(/.flatpak-info) {
        HEADERS += AutoStart/AutoStart-Flatpak.h
        DEFINES += FLATPAK_BUILD
        PKGCONFIG += gio-2.0
    } else {
        HEADERS += AutoStart/AutoStart-Linux.h
    }

    INCLUDEPATH +=                                                                              \
    dependencies/NVFC                                                                           \
    i2c_smbus/Linux                                                                             \

    #-------------------------------------------------------------------------------------------#
    # mbedtls 3.x packages install to /usr/include/mbedtls3 and /usr/lib/mbedtls3 to            #
    #   avoid conflicting with other mbedtls versions. Prefer the mbedtls3 paths since          #
    #   TrapShackRGB depends on mbedtls 3.x and will not work with mbedtls 4.x.                      #
    #-------------------------------------------------------------------------------------------#
    exists(/usr/include/mbedtls3) {
        INCLUDEPATH += /usr/include/mbedtls3/
    } else {
        INCLUDEPATH += /usr/include/mbedtls/
    }

    exists(/usr/lib/mbedtls3) {
        LIBS += -L/usr/lib/mbedtls3/
    } else {
        LIBS += -L/usr/lib/mbedtls/
    }

    LIBS +=                                                                                     \
    -lmbedx509                                                                                  \
    -lmbedtls                                                                                   \
    -lmbedcrypto                                                                                \
    -ldl                                                                                        \

    COMPILER_VERSION = $$system($$QMAKE_CXX " -dumpversion")
    if (!versionAtLeast(COMPILER_VERSION, "9")) {
         LIBS += -lstdc++fs
    }

    QT += dbus

    QMAKE_CXXFLAGS += -Wno-implicit-fallthrough -Wno-psabi

    #-------------------------------------------------------------------------------------------#
    # Determine which hidapi to use based on availability                                       #
    #   Prefer hidraw backend, then libusb                                                      #
    #-------------------------------------------------------------------------------------------#
    packagesExist(hidapi-hotplug-hidraw) {
        PKGCONFIG += hidapi-hotplug-hidraw
        DEFINES   += HID_HOTPLUG_ENABLED=1
        HID_HOTPLUG_ENABLED = "true"
    } else {
        packagesExist(hidapi-hidraw) {
            PKGCONFIG += hidapi-hidraw
        } else {
            packagesExist(hidapi-libusb) {
                PKGCONFIG += hidapi-libusb
            } else {
                PKGCONFIG += hidapi
            }
        }
    }

    SOURCES += $$CONTROLLER_CPP_LINUX

    SOURCES +=                                                                                  \
    dependencies/hueplusplus-1.2.0/src/LinHttpHandler.cpp                                       \
    dependencies/NVFC/nvapi.cpp                                                                 \
    i2c_smbus/Linux/i2c_smbus_linux.cpp                                                         \
    scsiapi/scsiapi_linux.c                                                                     \
    serial_port/find_usb_serial_port_linux.cpp                                                  \
    SPDAccessor/EE1004Accessor_Linux.cpp                                                        \
    SPDAccessor/SPD5118Accessor_Linux.cpp                                                       \
    SuspendResume/SuspendResume_Linux_FreeBSD.cpp                                               \
    startup/main_FreeBSD_Linux_MacOS.cpp                                                        \
    super_io/super_io.cpp                                                                       \

    #-------------------------------------------------------------------------------------------#
    # AutoStart implementation - Flatpak uses portal-based autostart, Linux uses desktop files  #
    #   Auto-detect Flatpak build environment via /.flatpak-info file                           #
    #-------------------------------------------------------------------------------------------#
    exists(/.flatpak-info) {
        SOURCES += AutoStart/AutoStart-Flatpak.cpp
    } else {
        SOURCES += AutoStart/AutoStart-Linux.cpp
    }

    #-------------------------------------------------------------------------------------------#
    # Set up install paths                                                                      #
    # These install paths are used for AppImage and .deb packaging                              #
    #-------------------------------------------------------------------------------------------#
    isEmpty(PREFIX) {
        PREFIX = /usr
    }

    !defined(TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY, var):TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY =            \
        "$$PREFIX/lib/trapshackrgb/plugins"                                                          \

    DEFINES +=                                                                                  \
        TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY=\\"\"\"$$TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY\\"\"\"         \

    #-------------------------------------------------------------------------------------------#
    # Add static files to installation                                                          #
    #-------------------------------------------------------------------------------------------#
    target.path=$$PREFIX/bin/
    desktop.path=$$PREFIX/share/applications/
    desktop.files+=qt/TrapShackRGB.desktop
    icon.path=$$PREFIX/share/icons/hicolor/128x128/apps/
    icon.files+=qt/TrapShackRGB.png
    metainfo.path=$$PREFIX/share/metainfo/
    metainfo.files+=qt/TrapShackRGB.metainfo.xml
    systemd_service.path=$$PREFIX/lib/systemd/system/
    systemd_service.files+=qt/trapshackrgb.service
    tmpfiles.path=$$PREFIX/lib/tmpfiles.d/
    tmpfiles.files+=qt/trapshackrgb.conf
    INSTALLS += target desktop icon metainfo systemd_service tmpfiles
}

#-----------------------------------------------------------------------------------------------#
# FreeBSD-specific Configuration                                                                #
#-----------------------------------------------------------------------------------------------#
contains(QMAKE_PLATFORM, freebsd) {
    CONFIG += link_pkgconfig

    PKGCONFIG +=                                                                                \
    libusb-1.0

    TARGET = $$lower($$TARGET)

    HEADERS += $$CONTROLLER_H_FREEBSD

    HEADERS +=                                                                                  \
    AutoStart/AutoStart-FreeBSD.h                                                               \
    SuspendResume/SuspendResume_Linux_FreeBSD.h                                                 \
    super_io/super_io.h                                                                         \

    HEADERS -=                                                                                  \
    Controllers/SeagateController/RGBController_Seagate.h                                       \
    Controllers/SeagateController/SeagateController.h                                           \
    Controllers/ENESMBusController/ENESMBusInterface/ENESMBusInterface_ROGArion.h               \
    $$CONTROLLER_H_WINDOWS                                                                      \

    LIBS +=                                                                                     \
    -lmbedx509                                                                                  \
    -lmbedtls                                                                                   \
    -lmbedcrypto                                                                                \

    COMPILER_VERSION = $$system($$QMAKE_CXX " -dumpversion")
    if (!versionAtLeast(COMPILER_VERSION, "9")) {
         LIBS += -lstdc++fs
    }

    QT += dbus

    #-------------------------------------------------------------------------------------------#
    # Determine which hidapi to use based on availability                                       #
    #   Prefer hidraw backend, then libusb                                                      #
    #-------------------------------------------------------------------------------------------#
    packagesExist(hidapi-hidraw) {
        PKGCONFIG += hidapi-hidraw
    } else {
        packagesExist(hidapi-libusb) {
            PKGCONFIG += hidapi-libusb
        } else {
            PKGCONFIG += hidapi
        }
    }

    SOURCES += $$CONTROLLER_CPP_FREEBSD

    SOURCES +=                                                                                  \
    dependencies/hueplusplus-1.2.0/src/LinHttpHandler.cpp                                       \
    serial_port/find_usb_serial_port_linux.cpp                                                  \
    AutoStart/AutoStart-FreeBSD.cpp                                                             \
    SuspendResume/SuspendResume_Linux_FreeBSD.cpp                                               \
    startup/main_FreeBSD_Linux_MacOS.cpp                                                        \
    super_io/super_io.cpp                                                                       \

    SOURCES -=                                                                                  \
    Controllers/SeagateController/RGBController_Seagate.cpp                                     \
    Controllers/SeagateController/SeagateController.cpp                                         \
    Controllers/SeagateController/SeagateControllerDetect.cpp                                   \
    Controllers/ENESMBusController/ROGArionDetect.cpp                                           \
    Controllers/ENESMBusController/ENESMBusInterface/ENESMBusInterface_ROGArion.cpp             \

    #-------------------------------------------------------------------------------------------#
    # Set up install paths                                                                      #
    # These install paths are used for AppImage and .deb packaging                              #
    #-------------------------------------------------------------------------------------------#
    isEmpty(PREFIX) {
        PREFIX = /usr
    }

    target.path=$$PREFIX/bin/
    desktop.path=$$PREFIX/share/applications/
    desktop.files+=qt/TrapShackRGB.desktop
    icon.path=$$PREFIX/share/icons/hicolor/128x128/apps/
    icon.files+=qt/TrapShackRGB.png
    metainfo.path=$$PREFIX/share/metainfo/
    metainfo.files+=qt/TrapShackRGB.metainfo.xml
    INSTALLS += target desktop icon metainfo
}

unix:!macx:CONFIG(asan) {
    message("ASan Mode")
    QMAKE_CFLAGS=-fsanitize=address
    QMAKE_CXXFLAGS=-fsanitize=address
    QMAKE_LFLAGS=-fsanitize=address
}

#-----------------------------------------------------------------------------------------------#
# MacOS-specific Configuration                                                                  #
#-----------------------------------------------------------------------------------------------#
QMAKE_MACOSX_DEPLOYMENT_TARGET = 10.15

#-----------------------------------------------------------------------------------------------#
# Common MacOS definitions                                                                      #
#-----------------------------------------------------------------------------------------------#
macx {
    CONFIG += link_pkgconfig
    CONFIG += sdk_no_version_check

    PKGCONFIG +=                                                                                \
    libusb-1.0                                                                                  \

    QMAKE_CXXFLAGS +=                                                                           \
    -Wno-narrowing                                                                              \

    HEADERS +=                                                                                  \
    AutoStart/AutoStart-MacOS.h                                                                 \
    qt/macutils.h                                                                               \
    SuspendResume/SuspendResume_MacOS.h                                                         \

    HEADERS += $$CONTROLLER_H_MACOS

    SOURCES +=                                                                                  \
    dependencies/hueplusplus-1.2.0/src/LinHttpHandler.cpp                                       \
    serial_port/find_usb_serial_port_macos.cpp                                                  \
    AutoStart/AutoStart-MacOS.cpp                                                               \
    qt/macutils.mm                                                                              \
    SuspendResume/SuspendResume_MacOS.cpp                                                       \
    startup/main_FreeBSD_Linux_MacOS.cpp                                                        \

    SOURCES += $$CONTROLLER_CPP_MACOS

    #-------------------------------------------------------------------------------------------#
    # Determine which hidapi to use based on availability                                       #
    #   Prefer hidapi-hotplug if it exists                                                      #
    #-------------------------------------------------------------------------------------------#
    packagesExist(hidapi-hotplug) {
        PKGCONFIG += hidapi-hotplug
        DEFINES   += HID_HOTPLUG_ENABLED=1
        HID_HOTPLUG_ENABLED = "true"

    } else {
        PKGCONFIG += hidapi
    }

    # Use mbedtls 3
    MBEDTLS_PREFIX = $$system(brew --prefix mbedtls@3)

    INCLUDEPATH +=                                                                              \
    $$MBEDTLS_PREFIX/include                                                                    \

    LIBS +=                                                                                     \
    -lmbedx509                                                                                  \
    -lmbedcrypto                                                                                \
    -lmbedtls                                                                                   \
    -L$$MBEDTLS_PREFIX/lib

    ICON = qt/TrapShackRGB.icns

    info_plist.input = mac/Info.plist.in
    info_plist.output = $$OUT_PWD/Info.plist
    QMAKE_SUBSTITUTES += info_plist
    QMAKE_INFO_PLIST = $$OUT_PWD/Info.plist
}

#-----------------------------------------------------------------------------------------------#
# Apple Silicon (arm64) Homebrew installs at /opt/homebrew                                      #
#-----------------------------------------------------------------------------------------------#
macx:contains(QMAKE_HOST.arch, arm64) {
    INCLUDEPATH +=                                                                              \
    /opt/homebrew/include                                                                       \

    SOURCES +=                                                                                  \
    scsiapi/scsiapi_macos.c                                                                     \
    super_io/super_io.cpp                                                                       \

    HEADERS +=                                                                                  \
    super_io/super_io.h                                                                         \

    LIBS +=                                                                                     \
    -L/opt/homebrew/lib                                                                         \
}

#-----------------------------------------------------------------------------------------------#
# Intel (x86_64) Homebrew installs at /usr/local/lib                                            #
#-----------------------------------------------------------------------------------------------#
macx:contains(QMAKE_HOST.arch, x86_64) {
    INCLUDEPATH +=                                                                              \
    dependencies/macUSPCIO                                                                      \
    i2c_smbus/MacOS                                                                             \
    /usr/local/include                                                                          \
    /usr/local/homebrew/include                                                                 \

    SOURCES +=                                                                                  \
    i2c_smbus/MacOS/i2c_smbus_i801.cpp                                                          \
    i2c_smbus/MacOS/i2c_smbus_nct6775.cpp                                                       \
    i2c_smbus/MacOS/i2c_smbus_piix4.cpp                                                         \
    scsiapi/scsiapi_macos.c                                                                     \
    super_io/super_io.cpp                                                                       \

    HEADERS +=                                                                                  \
    dependencies/macUSPCIO/macUSPCIOAccess.h                                                    \
    i2c_smbus/MacOS/i2c_smbus_i801.h                                                            \
    i2c_smbus/MacOS/i2c_smbus_nct6775.h                                                         \
    i2c_smbus/MacOS/i2c_smbus_piix4.h                                                           \
    super_io/super_io.h                                                                         \

    LIBS +=                                                                                     \
    -L/usr/local/lib                                                                            \
    -L/usr/local/homebrew/lib                                                                   \

    DEFINES +=                                                                                  \
    _MACOSX_X86_X64                                                                             \
}

#-----------------------------------------------------------------------------------------------#
# Print build configuration                                                                     #
#-----------------------------------------------------------------------------------------------#
message("GIT_BRANCH:  "$$GIT_BRANCH)
message("VERSION_NUM: "$$VERSION_NUM)
message("VERSION_STR: "$$VERSION_STR)
message("VERSION_DEB: "$$VERSION_DEB)
message("VERSION_WIX: "$$VERSION_WIX)
message("VERSION_AUR: "$$VERSION_AUR)
message("VERSION_RPM: "$$VERSION_RPM)
message("QT_VERSION:  "$$QT_VERSION)
equals(HID_HOTPLUG_ENABLED, "true") {
message("HID Hotplug: Enabled")
} else {
message("HID Hotplug: Disabled")
}
