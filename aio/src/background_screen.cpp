// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/background_screen.h"

#include <utility>

namespace aio
{

BackgroundScreen::BackgroundScreen(std::unique_ptr<Driver> screen) : screen_(std::move(screen)), thread_(&BackgroundScreen::Run, this)
{
}

BackgroundScreen::~BackgroundScreen()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closing_ = true;
    }
    news_.notify_one();
    thread_.join();
}

void BackgroundScreen::Attach(HidChannel* hid, BulkChannel* bulk)
{
    const std::unique_lock<std::mutex> lock = Idle();
    failed_ = false;
    screen_->Attach(hid, bulk);
}

std::optional<std::string> BackgroundScreen::ReadFirmware()
{
    const std::unique_lock<std::mutex> lock = Idle();
    return screen_->ReadFirmware();
}

std::unique_lock<std::mutex> BackgroundScreen::Idle()
{
    std::unique_lock<std::mutex> lock(mutex_);
    idle_.wait(lock, [this]() { return !next_ && !working_; });
    return lock;
}

Status BackgroundScreen::PushFrame(const Frame& fitted)
{
    return Give([fitted](Driver& screen) { return screen.PushFrame(fitted); });
}

Status BackgroundScreen::ShowBuiltIn()
{
    return Give([](Driver& screen) { return screen.ShowBuiltIn(); });
}

Status BackgroundScreen::SwitchOff()
{
    return Give([](Driver& screen) { return screen.SwitchOff(); });
}

bool BackgroundScreen::StillShowing()
{
    std::lock_guard<std::mutex> lock(mutex_);
    return !failed_;
}

Status BackgroundScreen::Give(Job job)
{
    bool failed;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        next_  = std::move(job);
        failed = failed_;
    }
    news_.notify_one();
    return failed ? Status::Failed : Status::Ok;
}

void BackgroundScreen::Run()
{
    std::unique_lock<std::mutex> lock(mutex_);

    while(true)
    {
        news_.wait(lock, [this]() { return closing_ || next_; });
        if(!next_)
        {
            return;
        }

        const Job job = std::exchange(next_, nullptr);
        working_      = true;
        lock.unlock();
        const Status status = job(*screen_);
        lock.lock();
        working_ = false;
        failed_  = status != Status::Ok;
        idle_.notify_all();
    }
}

} // namespace aio
