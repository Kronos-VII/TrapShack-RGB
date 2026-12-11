// Fake hardware for the tests: a scripted cooler on the HID side and a bulk
// pipe that records what it was sent.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

#include "aio/ryujin3_protocol.h"
#include "aio/transport.h"

namespace fakes
{

using namespace aio;
using namespace aio::ryujin3;

// Pretends to be the cooler: remembers every report written, and answers a
// request with the reply registered for it.
class FakeHid : public HidChannel
{
public:
    std::vector<std::vector<uint8_t>>      writes;
    std::map<uint8_t, std::vector<uint8_t>> replies;
    std::deque<std::vector<uint8_t>>       pending;

    int                                    failing_writes = 0;    // how many more it will not take
    std::chrono::milliseconds              waited{0};             // the longest all its reads could have taken

    bool Write(const std::vector<uint8_t>& report) override
    {
        if(failing_writes > 0)
        {
            failing_writes--;
            return false;
        }

        writes.push_back(report);
        const auto reply = replies.find(report[1]);
        if(reply != replies.end())
        {
            pending.push_back(reply->second);
        }
        return true;
    }

    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds timeout) override
    {
        waited += timeout;
        if(pending.empty())
        {
            return std::nullopt;
        }
        std::vector<uint8_t> report = pending.front();
        pending.pop_front();
        return report;
    }

    void Drain() override { pending.clear(); }

    int Count(uint8_t command) const
    {
        int n = 0;
        for(const auto& report : writes)
        {
            n += report[1] == command ? 1 : 0;
        }
        return n;
    }
};

class FakeBulk : public BulkChannel
{
public:
    bool                              works = true;
    std::function<void()>             during_write;
    std::vector<std::vector<uint8_t>> writes;

    bool Write(const std::vector<uint8_t>& data, std::chrono::milliseconds) override
    {
        writes.push_back(data);
        if(during_write)
        {
            during_write();
        }
        return works;
    }
};

inline std::vector<uint8_t> Reply(uint8_t header, std::initializer_list<std::pair<size_t, uint8_t>> bytes)
{
    std::vector<uint8_t> report(kReportLength, 0);
    report[0] = 0xEC;
    report[1] = header;
    for(const auto& [at, value] : bytes)
    {
        report[at] = value;
    }
    return report;
}

inline std::vector<uint8_t> FirmwareReply(const std::string& text)
{
    std::vector<uint8_t> report = Reply(kReplyFirmware, {});
    for(size_t i = 0; i < text.size(); i++)
    {
        report[3 + i] = static_cast<uint8_t>(text[i]);
    }
    return report;
}

inline std::vector<uint8_t> Padded(std::initializer_list<uint8_t> head)
{
    std::vector<uint8_t> report(head);
    report.resize(kReportLength, 0);
    return report;
}

// A cooler that answers every request: firmware, duties 30 / 40, 29.3 C
inline void AnswerEverything(FakeHid& hid, const std::string& firmware = "AURJ3-S5F9-0104")
{
    hid.replies[kRequestFirmware] = FirmwareReply(firmware);
    hid.replies[kRequestDuty]     = Reply(kReplyDuty, {{4, 30}, {5, 40}});
    hid.replies[kRequestStatus]   = Reply(kReplyStatus, {{5, 29}, {6, 3}, {7, 0xEC}, {8, 0x04}, {10, 0x66}, {11, 0x03}});
}

} // namespace fakes
