// Fake hardware for the tests: a scripted cooler on the HID side and a bulk
// pipe that records what it was sent.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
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
// request with the reply registered for it. Its screen does what a Ryujin III
// 360 was measured to do (AURJ2-S750-0108, December 2026): a frame is shown
// only in live mode and once its size was announced, the size is refused until
// the cooler has seen a first frame, every shown frame is reported, and the
// wake command (5C 10) ends live mode a few frames later.
class FakeHid : public HidChannel
{
public:
    // What a Ryujin III 360 answered: the animation of its own, also with the PC off
    static std::vector<uint8_t> Display360()
    {
        std::vector<uint8_t> report{0xEC, 0x5C, 0x00, 0x00, 0x64, 0x00, 0x00, 0x64, 0x14, 0x00, 0x00, 0x00, 0x64, 0x14};
        report.resize(65);
        return report;
    }

    std::vector<std::vector<uint8_t>>      writes;
    std::map<uint8_t, std::vector<uint8_t>> replies;
    std::deque<std::vector<uint8_t>>       pending;

    int                                    failing_writes = 0;    // how many more it will not take
    std::vector<uint8_t>                   late;                  // a receipt that arrives just ahead of the next answer
    std::array<uint8_t, 3>                 item{0x14, 0, 0};      // what its screen shows: kind, type, slot
    std::vector<uint8_t>                   display = Display360();        // how it shows things, with the PC on and off
    bool                                   keeps_display = true;
    int                                    shown = 0;             // frames that reached the glass
    bool                                   jammed = false;        // stuck in the middle of a frame

    bool Write(const std::vector<uint8_t>& report) override
    {
        if(failing_writes > 0)
        {
            failing_writes--;
            return false;
        }

        writes.push_back(report);
        Display(report);
        const auto reply = replies.find(report[1]);
        if(reply != replies.end())
        {
            if(!late.empty() && report[1] == kRequestDuty)
            {
                pending.push_back(std::exchange(late, {}));
            }
            pending.push_back(reply->second);
        }
        return true;
    }

    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds) override
    {
        if(pending.empty())
        {
            return std::nullopt;
        }
        std::vector<uint8_t> report = pending.front();
        pending.pop_front();
        return report;
    }

    void Drain() override { pending.clear(); }

    // Takes pixels: not while it still waits for the rest of a frame that went
    // wrong. Seen on the 360: asking for live mode again does not end that
    bool Listens() const { return !(jammed && item[0] == 0x20); }

    // A whole frame arrived on the bulk interface
    void Take()
    {
        if(item[0] != 0x20)
        {
            return;
        }

        started_ = true;
        if(announced_)
        {
            announced_ = false;
            shown++;
            pending.push_back({0xEE, 0x20, 0x00});
        }
        if(frames_left_ > 0 && --frames_left_ == 0)
        {
            SwitchTo({0x14, 0, 0});
        }
    }

    // What its pump and fan run at, set by us or by another program
    void RunAt(uint8_t pump_percent, uint8_t fan_percent)
    {
        std::vector<uint8_t>& duties = replies[kRequestDuty];
        duties[4] = pump_percent;
        duties[5] = fan_percent;
    }

    // Another program puts something else on its screen
    void SwitchTo(std::array<uint8_t, 3> to)
    {
        jammed     = jammed && to[0] == 0x20;
        item       = to;
        announced_ = false;
        started_   = false;
    }

    int Count(uint8_t command) const
    {
        int n = 0;
        for(const auto& report : writes)
        {
            n += report[1] == command ? 1 : 0;
        }
        return n;
    }

private:
    void Display(const std::vector<uint8_t>& report)
    {
        switch(report[1])
        {
            case 0x5C:
                if(report[2] == 0x01 && keeps_display)
                {
                    display    = report;
                    display[2] = 0x00;
                }
                frames_left_ = report[2] == 0x10 ? 7 : 0;
                pending.push_back({0xEC, 0x5C, 0x00});
                break;

            case 0x51:
                SwitchTo({report[2], report[3], report[4]});
                pending.push_back({0xEC, 0x51, 0x00});
                break;

            case 0x7F:
                announced_ = item[0] == 0x20 && started_;
                pending.push_back({0xEC, 0x7F, static_cast<uint8_t>(announced_ ? 0x00 : 0x02), 0x00, 0x84, 0x03});
                break;

            case 0xDC:
                pending.push_back(display);
                break;

            case 0xD0:
                pending.push_back({0xEC, 0x50, 0x00, 0x01, 0x30, item[0], item[1], item[2], 0x01});
                break;

            case 0x1A:
                if(replies.count(kRequestDuty) != 0)
                {
                    RunAt(report[3], report[4]);
                }
                break;

            default:
                break;
        }
    }

    bool announced_   = false;
    bool started_     = false;
    int  frames_left_ = 0;
};

class FakeBulk : public BulkChannel
{
public:
    explicit FakeBulk(FakeHid& new_cooler) : cooler(new_cooler) {}

    bool                              works = true;
    std::function<void()>             during_write;    // runs once, at the next write
    std::vector<std::vector<uint8_t>> writes;

    bool Write(const std::vector<uint8_t>& data, std::chrono::milliseconds) override
    {
        writes.push_back(data);
        if(const auto run = std::exchange(during_write, nullptr))
        {
            run();
        }
        if(!works || !cooler.Listens())
        {
            return false;
        }
        cooler.Take();
        return true;
    }

    std::optional<std::vector<uint8_t>> Read(std::chrono::milliseconds) override { return std::nullopt; }
    std::string                         Product() override { return "ROG"; }

private:
    FakeHid& cooler;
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
    hid.replies[kRequestDuty]     = Reply(kReplyDuty, {{3, 1}, {4, 30}, {5, 40}});
    hid.replies[kRequestStatus]   = Reply(kReplyStatus, {{5, 29}, {6, 3}, {7, 0xEC}, {8, 0x04}, {10, 0x66}, {11, 0x03}});
}

} // namespace fakes
