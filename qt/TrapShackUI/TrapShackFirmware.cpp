/*---------------------------------------------------------*\
| TrapShackFirmware.cpp                                     |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackFirmware.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <hidapi.h>

#ifdef _WIN32
#include <windows.h>
#include <cfgmgr32.h>
#endif

namespace TrapShackFirmware
{
const char* const LIST_PAGE = "https://lian-li.com/l-connect3/l3_update_manually/";
const char* const LIST_READ = "December 2026";

static const unsigned short LIAN_LI_VID     = 0x0CF2;
static const unsigned short CONTROL_PAGE    = 0xFF72;
static const unsigned short CONTROL_USAGE   = 0xA1;

/*---------------------------------------------------------*\
| Lian Li's file for the SL V2 is marked for its second     |
| hardware revision; a controller doesn't tell which it is  |
\*---------------------------------------------------------*/
struct Listing
{
    unsigned short  pid;
    const char*     model;
    const char*     newest;                 /* empty: not on the list */
    bool            one_revision;
};

static const Listing LISTINGS[] =
{
    { 0xA100, "UNI FAN SL",         "v1.8", false },
    { 0xA101, "UNI FAN AL",         "v1.7", false },
    { 0xA102, "UNI FAN SL INF",     "v1.4", false },
    { 0xA103, "UNI FAN SL V2",      "v0.7", true  },
    { 0xA104, "UNI FAN AL V2",      "v0.4", false },
    { 0xA105, "UNI FAN SL V2",      "v0.7", true  },
    { 0xA106, "UNI FAN SL Redragon", "",    false },
};

/* The first UNI HUB, and the Strimer cables' controller */
static const unsigned short OTHER_WIRED[] = { 0x7750, 0xA200 };

static const Listing* ListingOf(unsigned short pid)
{
    const Listing* found = std::find_if(std::begin(LISTINGS), std::end(LISTINGS), [pid](const Listing& one) { return(one.pid == pid); });
    return(found == std::end(LISTINGS) ? nullptr : found);
}

/* "v1.10" -> 1 and 10. False unless it is all of the text */
static bool Parse(const std::string& text, int& major, int& minor)
{
    size_t dot = text.find('.');

    if(text.size() < 4 || (text[0] != 'v' && text[0] != 'V') || dot == std::string::npos)
    {
        return(false);
    }

    const std::string parts[] = { text.substr(1, dot - 1), text.substr(dot + 1) };

    for(const std::string& part : parts)
    {
        if(part.empty() || part.size() > 4 || !std::all_of(part.begin(), part.end(), [](unsigned char c) { return(std::isdigit(c) != 0); }))
        {
            return(false);
        }
    }

    major = std::stoi(parts[0]);
    minor = std::stoi(parts[1]);
    return(true);
}

std::string VersionIn(const std::string& product)
{
    std::string version = product.substr(product.find_last_of('-') + 1);
    version.erase(version.find_last_not_of(' ') + 1);

    int major, minor;
    if(!Parse(version, major, minor))
    {
        return("");
    }

    version[0] = 'v';
    return(version);
}

int CompareVersions(const std::string& a, const std::string& b)
{
    int a_major = 0, a_minor = 0, b_major = 0, b_minor = 0;
    Parse(a, a_major, a_minor);
    Parse(b, b_major, b_minor);
    return(a_major != b_major ? a_major - b_major : a_minor - b_minor);
}

std::string Listed(unsigned short pid)
{
    const Listing* listing = ListingOf(pid);
    return(listing ? listing->newest : "");
}

Standing StandingOf(const Hub& hub)
{
    const Listing* listing = ListingOf(hub.pid);

    if(listing == nullptr || listing->newest[0] == 0 || hub.version.empty())
    {
        return(STANDING_UNKNOWN);
    }
    if(CompareVersions(hub.version, listing->newest) >= 0)
    {
        return(STANDING_CURRENT);
    }
    return(listing->one_revision ? STANDING_REVISION : STANDING_OLDER);
}

std::vector<Hub> HubsIn(const hid_device_info* found)
{
    std::vector<Hub> hubs;

    for(; found != nullptr; found = found->next)
    {
        const Listing* listing = ListingOf(found->product_id);

        if(listing == nullptr || found->vendor_id != LIAN_LI_VID || found->usage_page != CONTROL_PAGE || found->usage != CONTROL_USAGE)
        {
            continue;
        }

        /* The names are plain letters; anything else can't be part of a version */
        std::string product;
        for(const wchar_t* c = found->product_string; c != nullptr && *c != 0; c++)
        {
            product.push_back(*c > 0 && *c < 128 ? (char)*c : '?');
        }

        Hub hub;
        hub.pid     = found->product_id;
        hub.model   = listing->model;
        hub.version = VersionIn(product);
        hub.path    = found->path ? found->path : "";
        hubs.push_back(hub);
    }

    return(hubs);
}

std::vector<Hub> ReadHubs()
{
    hid_device_info* found = hid_enumerate(LIAN_LI_VID, 0);
    std::vector<Hub> hubs  = HubsIn(found);
    hid_free_enumeration(found);
    return(hubs);
}

int WiredIn(const std::vector<std::string>& device_ids)
{
    int count = 0;

    for(std::string id : device_ids)
    {
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return((char)std::toupper(c)); });

        /* "&MI_01" after the product is a part of a device already counted */
        auto is = [&id](unsigned short pid)
        {
            char start[32];
            std::snprintf(start, sizeof(start), "USB\\VID_%04X&PID_%04X\\", (unsigned)LIAN_LI_VID, (unsigned)pid);
            return(id.compare(0, std::char_traits<char>::length(start), start) == 0);
        };

        if(std::any_of(std::begin(LISTINGS), std::end(LISTINGS), [&is](const Listing& one) { return(is(one.pid)); })
        || std::any_of(std::begin(OTHER_WIRED), std::end(OTHER_WIRED), is))
        {
            count++;
        }
    }

    return(count);
}

int WiredNow()
{
#ifdef _WIN32
    const ULONG         present = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    ULONG               size    = 0;
    std::vector<char>   names;

    if(CM_Get_Device_ID_List_SizeA(&size, "USB", present) != CR_SUCCESS || size == 0)
    {
        return(-1);
    }

    names.resize(size);
    if(CM_Get_Device_ID_ListA("USB", names.data(), size, present) != CR_SUCCESS)
    {
        return(-1);
    }

    std::vector<std::string> ids;
    for(const char* name = names.data(); *name != 0; name += ids.back().size() + 1)
    {
        ids.push_back(name);
    }
    return(WiredIn(ids));
#else
    return(-1);
#endif
}

static std::string Small(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return((char)std::tolower(c)); });
    return(text);
}

Route RouteOfCooler(const std::string& key)
{
    return(Small(key).compare(0, 5, "0b05-") == 0 ? ROUTE_ARMOURY : ROUTE_NONE);
}

static bool AllDigits(const std::string& text, size_t length)
{
    return(text.size() == length && std::all_of(text.begin(), text.end(), [](unsigned char c) { return(std::isdigit(c) != 0); }));
}

/* Its files are UTF-16; what is looked for in them is plain letters and digits */
static std::string Plain(const std::string& raw)
{
    if(raw.compare(0, 2, "\xFF\xFE") != 0)
    {
        return(raw);
    }

    std::string text;
    for(size_t i = 2; i + 1 < raw.size(); i += 2)
    {
        text.push_back(raw[i + 1] == 0 ? raw[i] : '?');
    }
    return(text);
}

AsusRecord AsusRecordIn(const std::string& devices, const std::string& synced, const std::string& key)
{
    const std::string PRODUCT = "PID=", NEWEST = "Firmware_ServerVersion_1=", SYNCED = "SyncTime=";

    AsusRecord        record;
    std::string       line, product, newest;
    std::string       wanted = key.size() >= 9 ? key.substr(0, 4) + key.substr(5, 4) : "";
    std::transform(wanted.begin(), wanted.end(), wanted.begin(), [](unsigned char c) { return((char)std::toupper(c)); });

    auto take = [&]()
    {
        if(!wanted.empty() && product == wanted && AllDigits(newest, 4))
        {
            record.newest = newest;
        }
        product.clear();
        newest.clear();
    };
    auto value = [&line](const std::string& name, std::string& into)
    {
        if(line.compare(0, name.size(), name) == 0)
        {
            into = line.substr(name.size());
        }
    };
    auto next = [&line](std::istream& in)
    {
        if(!std::getline(in, line))
        {
            return(false);
        }
        line.erase(line.find_last_not_of(" \r") + 1);
        return(true);
    };

    std::istringstream in(Plain(devices));
    while(next(in))
    {
        if(!line.empty() && line[0] == '[')
        {
            take();
        }
        value(PRODUCT, product);
        value(NEWEST,  newest);
    }
    take();

    std::istringstream times(Plain(synced));
    while(next(times))
    {
        value(SYNCED, record.asked);
    }

    /* A version nobody can date is no answer */
    return(!record.newest.empty() && AllDigits(record.asked, 14) ? record : AsusRecord());
}

AsusRecord ReadAsusRecord(const std::string& key)
{
#ifdef _WIN32
    char folder[MAX_PATH] = "";
    if(ExpandEnvironmentStringsA("%ProgramData%\\ASUS\\ROG Live Service\\", folder, MAX_PATH) == 0)
    {
        return(AsusRecord());
    }

    auto read = [&folder](const char* name)
    {
        std::ifstream      file(std::string(folder) + name, std::ios::binary);
        std::ostringstream text;
        text << file.rdbuf();
        return(text.str());
    };
    return(AsusRecordIn(read("deviceinfo.ini"), read("dataconfiglist.ini"), key));
#else
    (void)key;
    return(AsusRecord());
#endif
}

std::string KnownNewest(const std::string& key)
{
    return(Small(key).compare(0, 10, "0b05-1aa2-") == 0 ? "0108" : "");     /* Ryujin III 360, offered since June 2023 */
}

std::string AsusNumber(const std::string& version)
{
    const size_t      dash   = version.find_last_of('-');
    const std::string number = dash == std::string::npos ? "" : version.substr(dash + 1);
    return(AllDigits(number, 4) ? number : "");
}

Standing StandingOfCooler(const std::string& version, const std::string& newest)
{
    const std::string has = AsusNumber(version);

    if(has.empty() || newest.empty())
    {
        return(STANDING_UNKNOWN);
    }
    return(has >= newest ? STANDING_CURRENT : STANDING_OLDER);      /* both are four digits */
}

bool IsWindowOf(Route route, const std::string& program)
{
    const std::string name = Small(program);

    switch(route)
    {
        case ROUTE_ARMOURY:     return(name == "armourycrate.exe");
        case ROUTE_LCONNECT:    return((name.find("l-connect") != std::string::npos || name.find("lconnect") != std::string::npos) && name.find("service") == std::string::npos);
        default:                return(false);
    }
}

Outcome OutcomeOf(const Hub& before, const std::vector<Hub>& now, std::string& version)
{
    std::vector<Hub> alike;
    std::copy_if(now.begin(), now.end(), std::back_inserter(alike), [&before](const Hub& hub) { return(hub.pid == before.pid); });

    version.clear();
    if(alike.empty())
    {
        return(OUTCOME_MISSING);
    }

    auto same = std::find_if(alike.begin(), alike.end(), [&before](const Hub& hub) { return(hub.path == before.path); });
    if(same == alike.end() && alike.size() > 1)
    {
        return(OUTCOME_UNCLEAR);
    }

    version = (same == alike.end() ? alike.front() : *same).version;
    if(version.empty())
    {
        return(OUTCOME_UNCLEAR);
    }

    int change = CompareVersions(version, before.version);
    return(change > 0 ? OUTCOME_UPDATED : change == 0 ? OUTCOME_SAME : OUTCOME_UNCLEAR);
}
}
