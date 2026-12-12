// SPDX-License-Identifier: GPL-2.0-or-later
#include "aio/turzx.h"

#include <ctime>
#include <utility>

namespace aio::turzx
{
namespace
{

constexpr size_t   kHeadLength   = 500;
constexpr size_t   kPacketLength = 512;
constexpr uint16_t kWidth        = 480;
constexpr uint16_t kHeight       = 1920;

constexpr std::chrono::milliseconds kAnswerWithin{2000};
constexpr std::chrono::milliseconds kLeftover{1};       // an answer nobody took is there at once
constexpr int                       kMostLeftovers = 5;

uint32_t TimeOfDay()
{
    const auto        now     = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const auto        part    = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    std::tm           local{};
#ifdef _WIN32
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    return static_cast<uint32_t>(((local.tm_hour * 60 + local.tm_min) * 60 + local.tm_sec) * 1000 + part);
}

} // namespace

std::vector<uint8_t> Command(uint8_t command, uint32_t time_of_day_ms, uint32_t value)
{
    std::vector<uint8_t> head(kHeadLength, 0);
    head[0] = command;
    head[2] = 0x1A;
    head[3] = 0x6D;
    for(unsigned i = 0; i < 4; i++)
    {
        head[4 + i] = static_cast<uint8_t>(time_of_day_ms >> (8 * i));
        head[8 + i] = static_cast<uint8_t>(value >> (24 - 8 * i));
    }

    std::vector<uint8_t> packet = DesCbcEncrypt(kKey, kKey, std::move(head));
    packet.resize(kPacketLength, 0);
    packet[510] = 0xA1;
    packet[511] = 0x1A;
    return packet;
}

void RegisterModels(Registry& registry)
{
    ScreenSpec screen;
    screen.width              = kWidth;
    screen.height             = kHeight;
    screen.min_frame_interval = std::chrono::milliseconds(80);      // twelve a second: each is close to a megapixel

    DeviceModel model;
    model.name            = "Turzx 8.8\" screen";
    model.id              = {0x1CBE, 0x0088};
    model.screen          = screen;
    model.firmware_prefix = "TURZX1.";
    model.driver          = DriverKind::Turzx;
    model.turn            = 90;         // a bar, and most lie on their side
    registry.Add(model);
}

Device::Device(JpegEncoder jpeg) : jpeg_(std::move(jpeg))
{
}

void Device::Attach(HidChannel*, BulkChannel* bulk)
{
    bulk_    = bulk;
    greeted_ = false;
}

std::optional<std::string> Device::ReadFirmware()
{
    if(bulk_ == nullptr)
    {
        return std::nullopt;
    }
    return bulk_->Product();
}

bool Device::Send(const std::vector<uint8_t>& packet)
{
    for(int i = 0; i < kMostLeftovers && bulk_->Read(kLeftover); i++)
    {
    }

    greeted_ = bulk_->Write(packet, kAnswerWithin) && bulk_->Read(kAnswerWithin).has_value();
    return greeted_;
}

Status Device::PushFrame(const Frame& fitted)
{
    if(bulk_ == nullptr || !fitted.Valid() || fitted.width != kWidth || fitted.height != kHeight)
    {
        return Status::Refused;
    }

    std::vector<uint8_t> picture;
    for(int quality : {90, 75, 60})
    {
        picture = jpeg_(fitted, quality);
        if(picture.size() <= kMostPictureBytes)
        {
            break;
        }
    }
    if(picture.empty() || picture.size() > kMostPictureBytes)
    {
        return Status::Refused;
    }

    if(!greeted_ && !Send(Command(kCommandSync, TimeOfDay())))
    {
        return Status::Failed;
    }

    std::vector<uint8_t> packet = Command(kCommandJpeg, TimeOfDay(), static_cast<uint32_t>(picture.size()));
    packet.insert(packet.end(), picture.begin(), picture.end());
    return Send(packet) ? Status::Ok : Status::Failed;
}

Status Device::ShowBuiltIn()
{
    return PushFrame(Frame(kWidth, kHeight));
}

} // namespace aio::turzx
