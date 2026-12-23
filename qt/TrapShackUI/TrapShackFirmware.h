/*---------------------------------------------------------*\
| TrapShackFirmware.h                                       |
|                                                           |
|   The firmware versions of wired Lian Li fan controllers  |
|   and ASUS coolers, and what their makers offer as the    |
|   newest. Only reads: a controller tells its version in   |
|   its USB name, so it is never opened for writing and     |
|   nothing is sent to it.                                  |
|                                                           |
|   No Qt here: tested without hardware.                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <vector>

struct hid_device_info;

namespace TrapShackFirmware
{
    /*-----------------------------------------------------*\
    | Lian Li's own page: the versions below, the files and |
    | the update tool                                       |
    \*-----------------------------------------------------*/
    extern const char* const LIST_PAGE;
    extern const char* const LIST_READ;     /* when the versions below were taken from it */

    /*-----------------------------------------------------*\
    | What updates a device. TrapShack only makes room      |
    \*-----------------------------------------------------*/
    enum Route
    {
        ROUTE_NONE,
        ROUTE_TOOL,                         /* Lian Li's tool, for wired controllers */
        ROUTE_ARMOURY,                      /* Armoury Crate, open just for this     */
        ROUTE_LCONNECT,                     /* L-Connect 3, the same                 */
    };

    struct Hub
    {
        unsigned short  pid = 0;
        std::string     model;              /* as Lian Li's list names it   */
        std::string     version;            /* "v1.7"; empty: not readable  */
        std::string     path;               /* which one, when two are alike */
    };

    enum Standing
    {
        STANDING_CURRENT,                   /* what the list has, or newer */
        STANDING_OLDER,
        STANDING_REVISION,                  /* the list's file is for one hardware revision, and which one this is can't be read */
        STANDING_UNKNOWN,                   /* not on the list, or its version can't be read */
    };

    enum Outcome
    {
        OUTCOME_UPDATED,
        OUTCOME_SAME,
        OUTCOME_MISSING,                    /* it did not come back */
        OUTCOME_UNCLEAR,
    };

    /*-----------------------------------------------------*\
    | "LianLi-UNI FAN-AL-v1.7 " -> "v1.7". Empty unless it  |
    | ends in a whole version                               |
    \*-----------------------------------------------------*/
    std::string         VersionIn(const std::string& product);

    /* Below 0: a is older. Both must be whole versions */
    int                 CompareVersions(const std::string& a, const std::string& b);

    std::string         Listed(unsigned short pid);     /* empty: not on the list */
    Standing            StandingOf(const Hub& hub);

    std::vector<Hub>    HubsIn(const hid_device_info* found);
    std::vector<Hub>    ReadHubs();

    /*-----------------------------------------------------*\
    | Every wired Lian Li controller Lian Li's tool could   |
    | write to, listed or not. From Windows' device names   |
    \*-----------------------------------------------------*/
    int                 WiredIn(const std::vector<std::string>& device_ids);
    int                 WiredNow();                     /* -1: can't be told */

    /* A cooler's key starts with its USB maker's and product's number: "0b05-1aa2-..." */
    Route               RouteOfCooler(const std::string& key);

    /*-----------------------------------------------------*\
    | ASUS publishes no list. The update service that comes |
    | with Armoury Crate asks ASUS once a day and keeps the |
    | answer in two files everyone on the PC may read       |
    \*-----------------------------------------------------*/
    struct AsusRecord
    {
        std::string     newest;             /* "0108"; empty: it has none for this cooler */
        std::string     asked;              /* when, in the PC's time: "20261221164414"   */
    };

    AsusRecord          AsusRecordIn(const std::string& devices, const std::string& synced, const std::string& key);
    AsusRecord          ReadAsusRecord(const std::string& key);

    /* Without Armoury Crate: the newest ASUS had when this was made, see LIST_READ. Empty: not known */
    std::string         KnownNewest(const std::string& key);

    std::string         AsusNumber(const std::string& version);     /* "AURJ2-S750-0108" -> "0108" */
    Standing            StandingOfCooler(const std::string& version, const std::string& newest);

    /*-----------------------------------------------------*\
    | A program that is the app itself, which you close     |
    | when you are done; its helpers run on without it      |
    \*-----------------------------------------------------*/
    bool                IsWindowOf(Route route, const std::string& program);

    /* How an update went: the controller as it was, and the ones there now */
    Outcome             OutcomeOf(const Hub& before, const std::vector<Hub>& now, std::string& version);
}
