/*---------------------------------------------------------*\
| Firmware versions of Lian Li controllers: reading them,   |
| comparing with Lian Li's list, and how an update went     |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFirmware.h"
#include <hidapi.h>
#include <cstdio>
#include <deque>

using namespace TrapShackFirmware;

static int failed = 0;

static void Check(const char* what, bool ok)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failed += ok ? 0 : 1;
}

/* What hidapi finds, as a linked list */
struct Found
{
    std::deque<hid_device_info> entries;
    std::deque<std::string>     paths;

    void Add(unsigned short vid, unsigned short pid, const char* path, const wchar_t* product, unsigned short page = 0xFF72, unsigned short usage = 0xA1)
    {
        paths.push_back(path);
        hid_device_info info = {};
        info.vendor_id      = vid;
        info.product_id     = pid;
        info.path           = &paths.back()[0];
        info.product_string = const_cast<wchar_t*>(product);
        info.usage_page     = page;
        info.usage          = usage;
        entries.push_back(info);
        if(entries.size() > 1) entries[entries.size() - 2].next = &entries.back();
    }
    std::vector<Hub> Hubs() const { return(HubsIn(entries.empty() ? nullptr : &entries.front())); }
};

static Hub Make(unsigned short pid, const char* version, const char* path = "a")
{
    Hub hub;
    hub.pid     = pid;
    hub.version = version;
    hub.path    = path;
    return(hub);
}

int main()
{
    Check("a version at the end of the name",       VersionIn("LianLi-UNI FAN-AL-v1.7") == "v1.7");
    Check("spaces after it",                        VersionIn("LianLi-UNI FAN-SL-v1.8  ") == "v1.8");
    Check("two digits are not cut short",           VersionIn("LianLi-UNI FAN-AL-v1.10") == "v1.10");
    Check("a capital V",                            VersionIn("X-V0.4") == "v0.4");
    Check("no version",                             VersionIn("LianLi-UNI FAN-AL").empty() && VersionIn("").empty());
    Check("half a version is none",                 VersionIn("X-v1").empty() && VersionIn("X-v1.").empty() && VersionIn("X-v.7").empty() && VersionIn("X-v1.7b").empty());
    Check("an absurd number is none",               VersionIn("X-v99999999999.1").empty());

    Check("1.10 is newer than 1.8",                 CompareVersions("v1.10", "v1.8") > 0);
    Check("0.7 is older than 1.0",                  CompareVersions("v0.7", "v1.0") < 0);
    Check("the same",                               CompareVersions("v1.4", "v1.4") == 0);

    Check("older than the list",                    StandingOf(Make(0xA101, "v1.0")) == STANDING_OLDER);
    Check("as the list",                            StandingOf(Make(0xA101, "v1.7")) == STANDING_CURRENT);
    Check("newer than the list is never offered",   StandingOf(Make(0xA101, "v1.10")) == STANDING_CURRENT);
    Check("SL",                                     StandingOf(Make(0xA100, "v1.7")) == STANDING_OLDER && StandingOf(Make(0xA100, "v1.8")) == STANDING_CURRENT);
    Check("SL Infinity",                            StandingOf(Make(0xA102, "v1.3")) == STANDING_OLDER && StandingOf(Make(0xA102, "v1.4")) == STANDING_CURRENT);
    Check("AL V2",                                  StandingOf(Make(0xA104, "v0.3")) == STANDING_OLDER && StandingOf(Make(0xA104, "v0.4")) == STANDING_CURRENT);
    Check("SL V2: which revision can't be told",    StandingOf(Make(0xA103, "v0.5")) == STANDING_REVISION && StandingOf(Make(0xA105, "v0.5")) == STANDING_REVISION);
    Check("SL V2 with the newest",                  StandingOf(Make(0xA103, "v0.7")) == STANDING_CURRENT);
    Check("an unread version is never judged",      StandingOf(Make(0xA101, "")) == STANDING_UNKNOWN);
    Check("one that isn't listed",                  StandingOf(Make(0xA106, "v1.0")) == STANDING_UNKNOWN);

    {
        Found found;
        found.Add(0x0CF2, 0xA101, "al",    L"LianLi-UNI FAN-AL-v1.0");
        found.Add(0x0CF2, 0xA101, "other", L"LianLi-UNI FAN-AL-v1.0", 0x0001, 0x06);   /* its other interface */
        found.Add(0x0CF2, 0xA200, "strip", L"Strimer-v1.0");                           /* cables, not fans */
        found.Add(0x1234, 0xA101, "alien", L"Other-v1.0");
        found.Add(0x0CF2, 0xA102, "inf",   nullptr);                                   /* name not readable */
        std::vector<Hub> hubs = found.Hubs();
        Check("each controller once, and only those", hubs.size() == 2 && hubs[0].path == "al" && hubs[1].path == "inf");
        Check("its model and version",              hubs.size() == 2 && hubs[0].model == "UNI FAN AL" && hubs[0].version == "v1.0" && hubs[1].version.empty());
        Check("nothing connected",                  HubsIn(nullptr).empty());
    }

    Check("the first UNI HUB counts as connected",  WiredIn({ "USB\\VID_0CF2&PID_A101\\6&1", "USB\\VID_0CF2&PID_7750\\7&2" }) == 2);
    Check("so do cable controllers",                WiredIn({ "USB\\VID_0CF2&PID_A200\\6&1" }) == 1);
    Check("its interfaces don't count again",       WiredIn({ "USB\\VID_0CF2&PID_A101\\6&1", "USB\\VID_0CF2&PID_A101&MI_00\\7&1", "USB\\VID_0CF2&PID_A101&MI_01\\7&1" }) == 1);
    Check("small letters",                          WiredIn({ "usb\\vid_0cf2&pid_a101\\6&1" }) == 1);
    Check("other devices don't count",              WiredIn({ "USB\\VID_0CF2&PID_5130\\6&1", "USB\\VID_1234&PID_A101\\6&1", "USB\\ROOT_HUB30\\4&1", "" }) == 0);

    Check("an ASUS cooler is updated by Armoury",   RouteOfCooler("0b05-1bcb-1") == ROUTE_ARMOURY && RouteOfCooler("0B05-1ADA-1") == ROUTE_ARMOURY);
    Check("no route for a maker that isn't known",  RouteOfCooler("1cbe-0088-1") == ROUTE_NONE && RouteOfCooler("") == ROUTE_NONE);
    Check("Armoury Crate's window",                 IsWindowOf(ROUTE_ARMOURY, "ArmouryCrate.exe") && IsWindowOf(ROUTE_ARMOURY, "armourycrate.EXE"));
    Check("its helpers run on without it",          !IsWindowOf(ROUTE_ARMOURY, "ArmouryCrate.Service.exe") && !IsWindowOf(ROUTE_ARMOURY, "asus_framework.exe")
                                                    && !IsWindowOf(ROUTE_ARMOURY, "ArmouryCrate.UserSessionHelper.exe"));
    Check("L-Connect, but not its service",         IsWindowOf(ROUTE_LCONNECT, "L-Connect 3.exe") && !IsWindowOf(ROUTE_LCONNECT, "L-Connect-Service.exe"));
    Check("neither is the other",                   !IsWindowOf(ROUTE_LCONNECT, "ArmouryCrate.exe") && !IsWindowOf(ROUTE_ARMOURY, "L-Connect 3.exe"));
    Check("Lian Li's tool isn't looked for",        !IsWindowOf(ROUTE_TOOL, "ArmouryCrate.exe") && !IsWindowOf(ROUTE_NONE, "L-Connect 3.exe"));

    /* What ASUS's own update service keeps on the PC, as it writes it: UTF-16 with a mark in front */
    {
        auto wide = [](const std::string& text) { std::string out = "\xFF\xFE"; for(char c : text) { out += c; out += '\0'; } return(out); };

        const std::string devices = wide("[Aura Wallpaper]\r\nFirmware_Count=0\r\n[ROG RYUJIN III_0B051AA2]\r\nPID=0B051AA2\r\nHAL_ServerVersion_1=1.5.10.0\r\n"
                                         "Firmware_LocalVersion_1=0104\r\nFirmware_ServerVersion_1=0108\r\nFirmware_ModifyDate_1=2023/06/05\r\nFirmware_Count=1\r\n"
                                         "[OTHER_0B051111]\r\nPID=0B051111\r\nFirmware_ServerVersion_1=0999\r\n");
        const std::string synced  = wide("[DataConfig]\r\nSyncTime=20261221164414\r\n");
        const AsusRecord  record  = AsusRecordIn(devices, synced, "0b05-1aa2-1");

        Check("ASUS's newest for this cooler",      record.newest == "0108");
        Check("when ASUS was asked",                record.asked == "20261221164414");
        Check("another device's isn't taken",       AsusRecordIn(devices, synced, "0b05-1111-1").newest == "0999" && AsusRecordIn(devices, synced, "0b05-1bcb-1").newest.empty());
        Check("not without the time it was asked",  AsusRecordIn(devices, "", "0b05-1aa2-1").newest.empty() && AsusRecordIn(devices, wide("SyncTime=soon"), "0b05-1aa2-1").newest.empty());
        Check("a version that isn't one",           AsusRecordIn(wide("[X]\r\nPID=0B051AA2\r\nFirmware_ServerVersion_1=0\r\n"), synced, "0b05-1aa2-1").newest.empty());
        Check("cut short or empty",                 AsusRecordIn(devices.substr(0, 151), synced, "0b05-1aa2-1").newest.empty() && AsusRecordIn("", synced, "0b05-1aa2-1").newest.empty());
        Check("plain text is read too",             AsusRecordIn("[X]\nPID=0B051AA2\nFirmware_ServerVersion_1=0108", "SyncTime=20261221164414", "0b05-1aa2-1").newest == "0108");
        Check("a key that isn't one",               AsusRecordIn(devices, synced, "").newest.empty() && AsusRecordIn(devices, synced, "0b05").newest.empty());

        Check("the number in a cooler's version",   AsusNumber("AURJ2-S750-0108") == "0108" && AsusNumber("AURJ3-S5F9-0104") == "0104");
        Check("no number in it",                    AsusNumber("").empty() && AsusNumber("AURJ2").empty() && AsusNumber("AURJ2-S750-01b8").empty() && AsusNumber("AURJ2-S750-").empty());

        Check("a cooler with the newest",           StandingOfCooler("AURJ2-S750-0108", "0108") == STANDING_CURRENT);
        Check("a cooler with an older one",         StandingOfCooler("AURJ2-S750-0104", "0108") == STANDING_OLDER);
        Check("newer than ASUS's is never offered", StandingOfCooler("AURJ2-S750-0110", "0108") == STANDING_CURRENT);
        Check("nothing to compare with",            StandingOfCooler("AURJ2-S750-0108", "") == STANDING_UNKNOWN && StandingOfCooler("", "0108") == STANDING_UNKNOWN);

        Check("known without Armoury Crate",        KnownNewest("0b05-1aa2-1") == "0108" && KnownNewest("0B05-1AA2-1") == "0108");
        Check("not known for the others",           KnownNewest("0b05-1bcb-1").empty() && KnownNewest("").empty());
    }

    std::string version;
    const Hub   before = Make(0xA101, "v1.0");
    Check("updated",                                OutcomeOf(before, { Make(0xA101, "v1.7") }, version) == OUTCOME_UPDATED && version == "v1.7");
    Check("updated, on another port",               OutcomeOf(before, { Make(0xA101, "v1.7", "b") }, version) == OUTCOME_UPDATED);
    Check("still the old version",                  OutcomeOf(before, { Make(0xA101, "v1.0") }, version) == OUTCOME_SAME);
    Check("gone",                                   OutcomeOf(before, { Make(0xA102, "v1.4") }, version) == OUTCOME_MISSING && version.empty());
    Check("back without a version",                 OutcomeOf(before, { Make(0xA101, "") }, version) == OUTCOME_UNCLEAR);
    Check("back with an older version",             OutcomeOf(before, { Make(0xA101, "v0.9") }, version) == OUTCOME_UNCLEAR);
    Check("two alike: the one on the same port",    OutcomeOf(before, { Make(0xA101, "v1.0", "b"), Make(0xA101, "v1.7") }, version) == OUTCOME_UPDATED);
    Check("two alike, neither on the port",         OutcomeOf(before, { Make(0xA101, "v1.0", "b"), Make(0xA101, "v1.7", "c") }, version) == OUTCOME_UNCLEAR);

    return(failed == 0 ? 0 : 1);
}
