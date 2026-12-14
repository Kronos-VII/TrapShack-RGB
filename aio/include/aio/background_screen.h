// Runs a slow screen on a thread of its own. A big panel takes a good part of
// a second for one picture; meanwhile the others must keep playing. Only the
// newest frame waits its turn. Every answer is about the frames before: once one
// failed, giving the next ones says so too, until one gets through.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

#include "aio/driver.h"

namespace aio
{

class BackgroundScreen : public Driver
{
public:
    explicit BackgroundScreen(std::unique_ptr<Driver> screen);
    ~BackgroundScreen() override;       // finishes what it was given last

    // Both wait for what was given before: that can take seconds on a stuck panel
    void                       Attach(HidChannel* hid, BulkChannel* bulk) override;
    std::optional<std::string> ReadFirmware() override;
    Status                     PushFrame(const Frame& fitted) override;
    Status                     ShowBuiltIn() override;
    Status                     SwitchOff() override;
    bool                       StillShowing() override;     // the last frame it finished went through

private:
    using Job = std::function<Status(Driver&)>;

    Status                       Give(Job job);
    std::unique_lock<std::mutex> Idle();    // waits until everything given is done
    void                         Run();

    std::unique_ptr<Driver> screen_;
    std::mutex              mutex_;
    std::condition_variable news_;
    std::condition_variable idle_;
    Job                     next_;
    bool                    working_ = false;   // the thread is using the screen, without the lock
    bool                    failed_  = false;
    bool                    closing_ = false;
    std::thread             thread_;
};

} // namespace aio
