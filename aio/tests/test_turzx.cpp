// The Turzx 8.8" screen: exact bytes, and the driver against a fake screen.
// SPDX-License-Identifier: GPL-2.0-or-later
#include <atomic>
#include <thread>
#include <utility>

#include "aio/background_screen.h"
#include "aio/des.h"
#include "aio/registry.h"
#include "aio/turzx.h"
#include "check.h"

using namespace aio;
using namespace aio::turzx;

namespace
{
using Bytes = std::vector<uint8_t>;

// Takes whatever it is sent and answers each write once
class FakeScreen : public BulkChannel
{
public:
    std::vector<Bytes> writes;
    std::atomic<bool>  works{true};
    std::atomic<bool>  answers{true};
    std::atomic<int>   taken{0};
    bool               owes = false;

    bool Write(const Bytes& data, std::chrono::milliseconds) override
    {
        writes.push_back(data);
        owes = works && answers;
        taken++;
        return works;
    }

    std::optional<Bytes> Read(std::chrono::milliseconds) override
    {
        return std::exchange(owes, false) ? std::optional<Bytes>(Bytes(512, 0)) : std::nullopt;
    }

    std::string Product() override { return "TURZX1.0"; }
};

// "JPEG": quality, then as many bytes as asked for
struct FakeEncoder
{
    size_t           size = 10;
    std::vector<int> qualities;

    JpegEncoder Get()
    {
        return [this](const Frame&, int quality)
        {
            qualities.push_back(quality);
            return Bytes(quality > 60 ? size : 10, static_cast<uint8_t>(quality));
        };
    }
};

Bytes Plain(const Bytes& packet)
{
    Bytes encrypted(packet.begin(), packet.begin() + 504);
    return DesCbcDecrypt(kKey, kKey, encrypted);
}

void WaitUntil(const std::atomic<int>& count, int wanted)
{
    for(int i = 0; i < 2000 && count < wanted; i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
} // namespace

// The worked example in FIPS 46 teaching texts, and NIST SP 800-17's first variable plaintext test
TEST(des_matches_published_values)
{
    const DesKey key{0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1};
    const DesKey none{};
    CHECK(DesCbcEncrypt(key, none, {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF}) == Bytes({0x85, 0xE8, 0x13, 0x54, 0x0F, 0x0A, 0xB4, 0x05}));

    const DesKey ones{0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01};
    CHECK(DesCbcEncrypt(ones, none, {0x80, 0, 0, 0, 0, 0, 0, 0}) == Bytes({0x95, 0xF8, 0xA5, 0xE5, 0xDD, 0x31, 0xD9, 0x00}));
}

TEST(des_chains_blocks_and_fills_up_the_last_one)
{
    const Bytes text(20, 7);
    const Bytes secret = DesCbcEncrypt(kKey, kKey, text);
    CHECK(secret.size() == 24);
    CHECK(!std::equal(secret.begin(), secret.begin() + 8, secret.begin() + 8));

    Bytes back = DesCbcDecrypt(kKey, kKey, secret);
    CHECK(back.size() == 24 && back[19] == 7 && back[20] == 0 && back[23] == 0);
}

TEST(turzx_commands_are_512_bytes_with_the_head_in_des)
{
    const Bytes packet = Command(kCommandJpeg, 0x01020304, 0x00012345);
    CHECK(packet.size() == 512 && packet[510] == 0xA1 && packet[511] == 0x1A);

    const Bytes head = Plain(packet);
    CHECK(head[0] == 101 && head[1] == 0 && head[2] == 0x1A && head[3] == 0x6D);
    CHECK(head[4] == 0x04 && head[5] == 0x03 && head[6] == 0x02 && head[7] == 0x01);     // the time, low byte first
    CHECK(head[8] == 0x00 && head[9] == 0x01 && head[10] == 0x23 && head[11] == 0x45);   // the size, high byte first
    CHECK(head[12] == 0 && head[503] == 0);
}

TEST(turzx_the_88_inch_screen_is_registered_as_experimental)
{
    Registry registry;
    RegisterModels(registry);
    const DeviceModel* model = registry.Find({0x1CBE, 0x0088});
    CHECK(model != nullptr && model->support == Support::Experimental && model->driver == DriverKind::Turzx);
    CHECK(model->screen && model->screen->width == 480 && model->screen->height == 1920 && !model->cooling);
}

TEST(turzx_says_hello_once_then_sends_each_picture)
{
    FakeScreen  usb;
    FakeEncoder jpeg;
    turzx::Device screen(jpeg.Get());
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Refused);      // not connected
    screen.Attach(nullptr, &usb);
    CHECK(screen.ReadFirmware() == std::string("TURZX1.0") && usb.writes.empty());    // asking its name sends nothing

    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    CHECK(usb.writes.size() == 3);
    CHECK(Plain(usb.writes[0])[0] == kCommandSync && usb.writes[0].size() == 512);
    CHECK(Plain(usb.writes[1])[0] == kCommandJpeg && Plain(usb.writes[1])[11] == 10);
    CHECK(usb.writes[1].size() == 522 && usb.writes[1][512] == 90);

    CHECK(screen.PushFrame(Frame(1920, 480)) == Status::Refused);
    CHECK(screen.ShowBuiltIn() == Status::Ok && usb.writes.size() == 4);               // black: it has no command for its own display
}

TEST(turzx_a_screen_that_does_not_answer_is_greeted_again)
{
    FakeScreen  usb;
    FakeEncoder jpeg;
    turzx::Device screen(jpeg.Get());
    screen.Attach(nullptr, &usb);

    usb.answers = false;
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Failed);
    usb.answers = true;
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    CHECK(Plain(usb.writes[1])[0] == kCommandSync);
}

TEST(turzx_a_picture_too_big_for_it_is_squeezed)
{
    FakeScreen  usb;
    FakeEncoder jpeg;
    jpeg.size = kMostPictureBytes + 1;
    turzx::Device screen(jpeg.Get());
    screen.Attach(nullptr, &usb);

    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    CHECK(jpeg.qualities == std::vector<int>({90, 75, 60}) && usb.writes.back().size() == 522);
}

TEST(background_screen_sends_without_holding_anyone_up)
{
    FakeScreen       usb;
    FakeEncoder      jpeg;
    BackgroundScreen screen(std::make_unique<turzx::Device>(jpeg.Get()));
    screen.Attach(nullptr, &usb);

    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    WaitUntil(usb.taken, 2);
    CHECK(usb.taken == 2 && screen.StillShowing());
}

TEST(background_screen_tells_of_a_failure_until_a_frame_gets_through)
{
    FakeScreen       usb;
    FakeEncoder      jpeg;
    BackgroundScreen screen(std::make_unique<turzx::Device>(jpeg.Get()));
    screen.Attach(nullptr, &usb);

    usb.works = false;
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
    for(int i = 0; i < 2000 && screen.StillShowing(); i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(!screen.StillShowing());
    usb.works = true;
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Failed);
    for(int i = 0; i < 2000 && !screen.StillShowing(); i++)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(screen.PushFrame(Frame(480, 1920)) == Status::Ok);
}

TEST(background_screen_finishes_the_last_frame_before_it_goes)
{
    FakeScreen  usb;
    FakeEncoder jpeg;
    {
        BackgroundScreen screen(std::make_unique<turzx::Device>(jpeg.Get()));
        screen.Attach(nullptr, &usb);
        screen.ShowBuiltIn();
    }
    CHECK(usb.taken == 2);
}
