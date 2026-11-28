/*---------------------------------------------------------*\
| WLEDController.cpp                                        |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "httplib.h"
#include "mdns.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <set>
#include "LogManager.h"
#include "WLEDController.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <sys/select.h>
#endif

using json = nlohmann::json;

namespace WLED
{

namespace
{
    struct DiscoveryResult
    {
        std::set<std::string>   ips;
    };

    int OnRecord(int /*sock*/, const struct sockaddr* from, size_t /*addrlen*/, mdns_entry_type_t /*entry*/,
                 uint16_t /*query_id*/, uint16_t /*rtype*/, uint16_t /*rclass*/, uint32_t /*ttl*/,
                 const void* /*data*/, size_t /*size*/, size_t /*name_offset*/, size_t /*name_length*/,
                 size_t /*record_offset*/, size_t /*record_length*/, void* user_data)
    {
        DiscoveryResult* result = (DiscoveryResult*)user_data;

        /*-------------------------------------------------*\
        | Only WLED answers a _wled._tcp question, so the   |
        | sender's address is the device                    |
        \*-------------------------------------------------*/
        if(from != nullptr && from->sa_family == AF_INET)
        {
            char buffer[INET_ADDRSTRLEN] = {};
            const struct sockaddr_in* addr = (const struct sockaddr_in*)from;

            if(inet_ntop(AF_INET, (void*)&addr->sin_addr, buffer, sizeof(buffer)) != nullptr)
            {
                result->ips.insert(buffer);
            }
        }

        return(0);
    }

    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return((char)std::tolower(c)); });
        return(s);
    }
}

std::vector<std::string> Discover(unsigned int timeout_ms)
{
    std::vector<std::string> ips;

#ifdef _WIN32
    WSADATA wsa;
    if(WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        return(ips);
    }
#endif

    int sock = mdns_socket_open_ipv4(nullptr);

    if(sock >= 0)
    {
        alignas(4) char buffer[2048];
        static const char service[] = "_wled._tcp.local.";

        int query_id = mdns_query_send(sock, MDNS_RECORDTYPE_PTR, service, sizeof(service) - 1, buffer, sizeof(buffer), 0);

        if(query_id >= 0)
        {
            DiscoveryResult result;
            auto            deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);

            while(std::chrono::steady_clock::now() < deadline)
            {
                long remaining = (long)std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();

                struct timeval timeout;
                timeout.tv_sec  = remaining / 1000;
                timeout.tv_usec = (remaining % 1000) * 1000;

                fd_set readfs;
                FD_ZERO(&readfs);
                FD_SET(sock, &readfs);

                if(select(sock + 1, &readfs, 0, 0, &timeout) <= 0)
                {
                    break;
                }

                mdns_query_recv(sock, buffer, sizeof(buffer), OnRecord, &result, query_id);
            }

            ips.assign(result.ips.begin(), result.ips.end());
        }

        mdns_socket_close(sock);
    }

#ifdef _WIN32
    WSACleanup();
#endif

    return(ips);
}

bool Query(const std::string& ip, WLEDInfo& info)
{
    httplib::Client client(ip, 80);
    client.set_connection_timeout(1, 0);
    client.set_read_timeout(2, 0);

    httplib::Result result = client.Get("/json");

    if(!result || result->status != 200)
    {
        return(false);
    }

    json data = json::parse(result->body, nullptr, false);

    if(!data.is_object() || !data.contains("info") || !data["info"].is_object())
    {
        return(false);
    }

    const json& i = data["info"];

    info            = WLEDInfo();
    info.ip         = ip;
    info.name       = i.value("name", std::string("WLED"));
    info.mac        = i.value("mac", std::string());
    info.version    = i.value("ver", std::string());

    if(i.contains("leds") && i["leds"].is_object())
    {
        info.led_count = i["leds"].value("count", 0u);
    }

    if(data.contains("effects") && data["effects"].is_array())
    {
        for(const json& effect : data["effects"])
        {
            info.effects.push_back(effect.is_string() ? effect.get<std::string>() : std::string());
        }
    }

    if(data.contains("state") && data["state"].contains("seg") && data["state"]["seg"].is_array())
    {
        for(const json& seg : data["state"]["seg"])
        {
            if(seg.is_object() && seg.contains("id") && seg["id"].is_number_integer())
            {
                info.segments.push_back(seg["id"].get<int>());
            }
        }
    }

    if(info.segments.empty())
    {
        info.segments.push_back(0);
    }

    return(info.led_count > 0);
}

bool PostState(const std::string& ip, const json& state)
{
    httplib::Client client(ip, 80);
    client.set_connection_timeout(1, 0);
    client.set_read_timeout(2, 0);

    httplib::Result result = client.Post("/json/state", state.dump(), "application/json");

    return(result && result->status == 200);
}

int FindEffect(const WLEDInfo& info, const std::vector<std::string>& names)
{
    for(const std::string& wanted : names)
    {
        std::string target = Lower(wanted);

        for(size_t i = 0; i < info.effects.size(); i++)
        {
            if(Lower(info.effects[i]) == target)
            {
                return((int)i);
            }
        }
    }

    return(-1);
}

}
