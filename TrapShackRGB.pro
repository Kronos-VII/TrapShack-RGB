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
win32: QT += gui-private quick-private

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
# AIO coolers and temperature screens (aio/, kept apart from the device drivers)                #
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
    startup/main_Linux.cpp                                                                      \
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
    #-------------------------------------------------------------------------------------------#
    isEmpty(PREFIX) {
        PREFIX = /usr
    }

    !defined(TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY, var):TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY =            \
        "$$PREFIX/lib/trapshackrgb/plugins"                                                          \

    DEFINES +=                                                                                  \
        TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY=\\"\"\"$$TRAPSHACKRGB_SYSTEM_PLUGIN_DIRECTORY\\"\"\"         \

    #-------------------------------------------------------------------------------------------#
    # Install                                                                                   #
    #-------------------------------------------------------------------------------------------#
    target.path=$$PREFIX/bin/
    INSTALLS += target
}

unix:CONFIG(asan) {
    message("ASan Mode")
    QMAKE_CFLAGS=-fsanitize=address
    QMAKE_CXXFLAGS=-fsanitize=address
    QMAKE_LFLAGS=-fsanitize=address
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
