/*---------------------------------------------------------*\
| TrapShackCoolerHub.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackCoolerHub.h"
#include "aio/ryujin3.h"
#include "nlohmann/json.hpp"

#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <system_error>

using json = nlohmann::json;

namespace aio
{

namespace
{
    const std::chrono::seconds              READ_EVERY(1);
    const std::chrono::seconds              IDENTIFY_EVERY(5);
    const std::chrono::seconds              SCREEN_RETRY(5);    /* after a frame the panel did not take */
    const unsigned int                      MISSES_BEFORE_DISTRUST = 5;
    const float                             CLOSING_MARGIN_C = 5.0f;   /* the loop warms up once nothing drives it */
    const size_t                            MAX_GIF_BYTES    = 8u * 1024u * 1024u;
    const char                              PICTURE_MAGIC[4] = { 'T', 'S', 'P', 'F' };

    enum class Channel
    {
        Untouched,      /* as the firmware runs it */
        Driven,         /* Fan Control sets it */
        HandedBack      /* held at the hand-back level, following the coolant */
    };

    bool IsName(const std::string& text, size_t longest)
    {
        if(text.empty() || text.size() > longest)
        {
            return(false);
        }

        for(char c : text)
        {
            if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
            {
                return(false);
            }
        }
        return(true);
    }

    bool IsColour(const std::string& text)
    {
        if(text.size() != 7 || text[0] != '#')
        {
            return(false);
        }

        for(size_t i = 1; i < text.size(); i++)
        {
            if(!std::isxdigit((unsigned char)text[i]))
            {
                return(false);
            }
        }
        return(true);
    }

    std::string Error(const char* why)
    {
        return(json{ { "ok", false }, { "error", why } }.dump());
    }

    bool WriteFile(const std::filesystem::path& path, const char* data, size_t size)
    {
        std::error_code ignore;
        std::filesystem::create_directories(path.parent_path(), ignore);

        std::filesystem::path tmp = path;
        tmp += ".tmp";

        {
            std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
            file.write(data, (std::streamsize)size);
            if(!file)
            {
                return(false);
            }
        }

        std::filesystem::rename(tmp, path, ignore);
        return(!ignore);
    }
}

/*---------------------------------------------------------*\
| One cooler: its driver, the guards around it and what the |
| user chose for it                                         |
\*---------------------------------------------------------*/
struct CoolerHub::Cooler
{
    Candidate                           candidate;
    DeviceModel                         model;
    WritePolicy                         policy;
    Ports                               ports;
    std::unique_ptr<ryujin3::Device>    device;
    std::unique_ptr<GuardedCooling>     cooling;
    std::unique_ptr<GuardedScreen>      screen;

    bool                                answered        = false;
    std::optional<std::string>          firmware;
    Clock::time_point                   next_identify;
    Clock::time_point                   next_read;
    unsigned int                        misses          = 0;
    std::optional<CoolingReading>       reading;

    Channel                             pump            = Channel::Untouched;
    std::vector<Channel>                fans;

    /* What the user chose */
    bool                                control         = false;
    std::string                         mode            = "builtin";
    std::string                         face            = "temps";
    std::string                         accent          = "#c8102e";
    std::string                         fit             = "cover";

    /* The screen */
    std::optional<Frame>                picture;
    bool                                picture_new     = false;
    std::optional<Frame>                pending;
    bool                                screen_ours     = false;
    Clock::time_point                   last_feed;
    Clock::time_point                   screen_retry_at;

    Cooler(const Candidate& new_candidate, const DeviceModel& new_model)
        : candidate(new_candidate), model(new_model), policy(new_model.support, new_model.firmware_prefix)
    {
        if(model.cooling)
        {
            fans.assign(model.cooling->fan_channels, Channel::Untouched);
        }
        control = (model.support == Support::Verified);
    }

    bool Ready() const { return(device != nullptr && policy.FirmwareTrusted()); }

    std::optional<float> Coolant() const
    {
        return(reading ? reading->coolant_celsius : std::nullopt);
    }

    std::filesystem::path PicturePath(const std::filesystem::path& where) const { return(where / (candidate.key + ".rgba")); }
    std::filesystem::path GifPath(const std::filesystem::path& where) const     { return(where / (candidate.key + ".gif")); }
};

CoolerHub::CoolerHub(Platform& new_platform, std::filesystem::path new_folder)
    : platform(new_platform), folder(std::move(new_folder))
{
    ryujin3::RegisterModels(registry);
    Load();
    TrapShackFanRegistry::Register(this);
}

CoolerHub::~CoolerHub()
{
    TrapShackFanRegistry::Unregister(this);
}

CoolerHub::Cooler* CoolerHub::Find(const std::string& key)
{
    for(std::unique_ptr<Cooler>& cooler : coolers)
    {
        if(cooler->candidate.key == key)
        {
            return(cooler.get());
        }
    }
    return(nullptr);
}

/*---------------------------------------------------------*\
| Plugged in and out                                        |
\*---------------------------------------------------------*/
void CoolerHub::Rescan()
{
    std::vector<Candidate> found = platform.Scan(registry);

    std::lock_guard<std::recursive_mutex> lock(mutex);

    /* Unplugged: nothing left to hand back to */
    for(size_t i = coolers.size(); i-- > 0;)
    {
        bool present = false;
        for(const Candidate& candidate : found)
        {
            present = present || (candidate.key == coolers[i]->candidate.key);
        }

        if(!present)
        {
            coolers.erase(coolers.begin() + (std::ptrdiff_t)i);
        }
    }

    for(const Candidate& candidate : found)
    {
        const DeviceModel* model = registry.Find(candidate.id);
        Cooler*            known = Find(candidate.key);

        if(model == nullptr || (known != nullptr && known->device != nullptr))
        {
            continue;
        }

        Open(candidate, *model);
    }
}

void CoolerHub::Open(const Candidate& candidate, const DeviceModel& model)
{
    Cooler* cooler = Find(candidate.key);

    if(cooler == nullptr)
    {
        coolers.push_back(std::make_unique<Cooler>(candidate, model));
        cooler = coolers.back().get();

        /* What the user chose last time */
        std::map<std::string, std::string>::const_iterator entry = saved.find(candidate.key);
        if(entry != saved.end())
        {
            json settings = json::parse(entry->second, nullptr, false);
            if(settings.is_object())
            {
                cooler->control = settings.value("control", cooler->control);
                cooler->mode    = settings.value("mode", cooler->mode);
                cooler->face    = settings.value("face", cooler->face);
                cooler->accent  = settings.value("accent", cooler->accent);
                cooler->fit     = settings.value("fit", cooler->fit);
            }
        }

        if(cooler->mode == "picture")
        {
            std::ifstream file(cooler->PicturePath(folder), std::ios::binary);
            char          head[8] = {};

            if(file.read(head, sizeof(head)) && std::memcmp(head, PICTURE_MAGIC, 4) == 0)
            {
                Frame frame((uint16_t)((uint8_t)head[4] | ((uint8_t)head[5] << 8)), (uint16_t)((uint8_t)head[6] | ((uint8_t)head[7] << 8)));
                if(file.read((char*)frame.rgba.data(), (std::streamsize)frame.rgba.size()) && frame.Valid())
                {
                    cooler->picture     = std::move(frame);
                    cooler->picture_new = true;
                }
            }
        }
    }

    std::optional<Ports> ports = platform.Open(candidate);
    if(!ports || !ports->hid)
    {
        return;
    }

    cooler->ports  = std::move(*ports);
    cooler->device = std::make_unique<ryujin3::Device>(*cooler->ports.hid, cooler->ports.bulk.get(),
                                                       [this](std::chrono::milliseconds time) { platform.Pause(time); });
    cooler->cooling = std::make_unique<GuardedCooling>(cooler->model, *cooler->device, cooler->policy);
    if(cooler->ports.bulk)
    {
        cooler->screen = std::make_unique<GuardedScreen>(cooler->model, *cooler->device, cooler->policy);
    }
    cooler->policy.SetExperimentalOptIn(cooler->control);
    cooler->next_identify = platform.Now();
}

/*---------------------------------------------------------*\
| Steady work                                               |
\*---------------------------------------------------------*/
void CoolerHub::Identify(Cooler& cooler, Clock::time_point now)
{
    if(now < cooler.next_identify)
    {
        return;
    }

    cooler.firmware      = cooler.device->ReadFirmware();
    cooler.answered      = cooler.firmware.has_value();
    cooler.policy.SetFirmware(cooler.firmware);
    cooler.next_identify = now + IDENTIFY_EVERY;
    cooler.next_read     = now;
    cooler.misses        = 0;
}

void CoolerHub::Tick()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    Clock::time_point                     now = platform.Now();

    for(std::unique_ptr<Cooler>& entry : coolers)
    {
        Cooler& cooler = *entry;

        if(cooler.device == nullptr)
        {
            continue;
        }

        if(!cooler.policy.FirmwareTrusted())
        {
            Identify(cooler, now);
        }

        if(cooler.Ready() && now >= cooler.next_read)
        {
            cooler.next_read = now + READ_EVERY;

            std::optional<CoolingReading> reading = cooler.cooling->Read();
            if(reading)
            {
                cooler.reading = reading;
                cooler.misses  = 0;
            }
            else if(++cooler.misses >= MISSES_BEFORE_DISTRUST)
            {
                /* Stopped answering (unplugged, or another app took it): no writes until it answers again */
                cooler.reading.reset();
                cooler.firmware.reset();
                cooler.answered = false;
                cooler.policy.SetFirmware(std::nullopt);
                cooler.next_identify = now;
                continue;
            }

            HandBack(cooler, cooler.Coolant());
        }

        Feed(cooler, now);
    }
}

void CoolerHub::HandBack(Cooler& cooler, std::optional<float> coolant)
{
    if(cooler.pump == Channel::HandedBack)
    {
        cooler.cooling->HandBackPump(coolant);
    }

    for(size_t channel = 0; channel < cooler.fans.size(); channel++)
    {
        if(cooler.fans[channel] == Channel::HandedBack)
        {
            cooler.cooling->HandBackFan((unsigned int)channel, coolant);
        }
    }
}

void CoolerHub::Feed(Cooler& cooler, Clock::time_point now)
{
    if(cooler.screen == nullptr || !cooler.control || !cooler.policy.MayControl() || now < cooler.screen_retry_at)
    {
        return;
    }

    Status status = Status::Refused;

    if(cooler.mode == "builtin")
    {
        if(cooler.screen_ours && cooler.screen->ShowBuiltIn() == Status::Ok)
        {
            cooler.screen_ours = false;
        }
        return;
    }

    if(cooler.mode == "picture" && cooler.picture && cooler.picture_new)
    {
        status = cooler.screen->Show(*cooler.picture, Fit::Cover, now);
        cooler.picture_new = (status == Status::Refused);
    }
    else if((cooler.mode == "face" || cooler.mode == "gif") && cooler.pending)
    {
        status = cooler.screen->Show(*cooler.pending, Fit::Cover, now);
        if(status != Status::Refused)
        {
            cooler.pending.reset();
        }
    }
    else if(cooler.screen->Showing() && now - cooler.last_feed >= KEEP_ALIVE)
    {
        status = cooler.screen->Repeat(now);
    }

    if(status == Status::Refused)
    {
        return;
    }

    cooler.last_feed   = now;
    cooler.screen_ours = true;

    if(status == Status::Failed)
    {
        cooler.screen_retry_at = now + SCREEN_RETRY;
    }
}

void CoolerHub::SetControl(Cooler& cooler, bool on)
{
    if(on == cooler.control)
    {
        return;
    }

    if(!on)
    {
        /* Hand back while still allowed to: pump and fans to their safe level, the screen to its own display */
        if(cooler.pump == Channel::Driven)
        {
            cooler.pump = Channel::HandedBack;
        }
        for(Channel& fan : cooler.fans)
        {
            fan = (fan == Channel::Driven) ? Channel::HandedBack : fan;
        }

        if(cooler.cooling)
        {
            HandBack(cooler, cooler.Coolant());
        }
        if(cooler.screen && cooler.screen_ours && cooler.screen->ShowBuiltIn() == Status::Ok)
        {
            cooler.screen_ours = false;
        }
    }

    cooler.control = on;
    cooler.policy.SetExperimentalOptIn(on);
    cooler.picture_new = cooler.picture.has_value();
    Save();
}

void CoolerHub::Close()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);

    for(std::unique_ptr<Cooler>& entry : coolers)
    {
        Cooler& cooler = *entry;

        if(cooler.device == nullptr)
        {
            continue;
        }

        std::optional<float> coolant = cooler.Coolant();
        if(coolant)
        {
            *coolant += CLOSING_MARGIN_C;
        }

        cooler.pump = (cooler.pump == Channel::Untouched) ? Channel::Untouched : Channel::HandedBack;
        for(Channel& fan : cooler.fans)
        {
            fan = (fan == Channel::Untouched) ? Channel::Untouched : Channel::HandedBack;
        }
        HandBack(cooler, coolant);

        if(cooler.screen && cooler.screen_ours)
        {
            cooler.screen->ShowBuiltIn();
        }
    }

    coolers.clear();
}

/*---------------------------------------------------------*\
| Settings                                                  |
\*---------------------------------------------------------*/
void CoolerHub::Load()
{
    std::ifstream file(folder / "coolers.json");
    json          all = json::parse(file, nullptr, false);

    if(!all.is_object())
    {
        return;
    }

    for(json::iterator entry = all.begin(); entry != all.end(); ++entry)
    {
        if(entry.value().is_object() && IsName(entry.key(), 96))
        {
            saved[entry.key()] = entry.value().dump();
        }
    }
}

void CoolerHub::Save()
{
    for(const std::unique_ptr<Cooler>& cooler : coolers)
    {
        saved[cooler->candidate.key] = json{
            { "control", cooler->control },
            { "mode",    cooler->mode },
            { "face",    cooler->face },
            { "accent",  cooler->accent },
            { "fit",     cooler->fit },
        }.dump();
    }

    json all = json::object();
    for(const std::pair<const std::string, std::string>& entry : saved)
    {
        all[entry.first] = json::parse(entry.second);
    }

    std::string text = all.dump(2);
    WriteFile(folder / "coolers.json", text.data(), text.size());
}

/*---------------------------------------------------------*\
| The app                                                   |
\*---------------------------------------------------------*/
std::string CoolerHub::Handle(const std::string& request)
{
    json command = json::parse(request, nullptr, false);

    if(!command.is_object())
    {
        return(Error("bad request"));
    }

    std::lock_guard<std::recursive_mutex> lock(mutex);
    std::string                           cmd = command.value("cmd", std::string());

    if(cmd == "list")
    {
        json list = json::array();

        for(const std::unique_ptr<Cooler>& entry : coolers)
        {
            const Cooler& cooler = *entry;
            const char*   state  = (cooler.device == nullptr) ? "no_access"
                                 : cooler.policy.FirmwareTrusted() ? "ready"
                                 : cooler.answered ? "unknown_firmware" : "no_answer";

            json item = {
                { "key",       cooler.candidate.key },
                { "name",      cooler.model.name },
                { "support",   cooler.model.support == Support::Verified ? "verified" : "experimental" },
                { "state",     state },
                { "firmware",  cooler.firmware.value_or("") },
                { "control",   cooler.control },
                { "mode",      cooler.mode },
                { "face",      cooler.face },
                { "accent",    cooler.accent },
                { "fit",       cooler.fit },
            };

            if(cooler.model.screen)
            {
                item["screen"] = {
                    { "width",     cooler.model.screen->width },
                    { "height",    cooler.model.screen->height },
                    { "round",     cooler.model.screen->shape == ScreenShape::Circle },
                    { "available", cooler.screen != nullptr },
                };
            }

            if(cooler.model.cooling)
            {
                item["pump_floor"] = cooler.model.cooling->pump_floor_percent;
                item["fan_floor"]  = cooler.model.cooling->fan_floor_percent;
            }

            if(cooler.reading)
            {
                const CoolingReading& r = *cooler.reading;
                item["reading"] = {
                    { "coolant",      r.coolant_celsius ? json(std::round(*r.coolant_celsius * 10.0f) / 10.0f) : json() },
                    { "pump_rpm",     r.pump_rpm ? json(*r.pump_rpm) : json() },
                    { "fan_rpm",      r.fan_rpm ? json(*r.fan_rpm) : json() },
                    { "pump_percent", r.pump_percent ? json(*r.pump_percent) : json() },
                    { "fan_percent",  r.fan_percent ? json(*r.fan_percent) : json() },
                };
            }

            list.push_back(item);
        }

        return(json{ { "ok", true }, { "coolers", list } }.dump());
    }

    Cooler* cooler = Find(command.value("key", std::string()));

    if(cooler == nullptr)
    {
        return(Error("unknown cooler"));
    }

    if(cmd == "control")
    {
        SetControl(*cooler, command.value("on", false));
        return("{\"ok\":true}");
    }

    if(cmd == "builtin")
    {
        cooler->mode = "builtin";
        cooler->pending.reset();
        Save();
        Feed(*cooler, platform.Now());
        return("{\"ok\":true}");
    }

    if(cmd == "picture")
    {
        if(!cooler->model.screen)
        {
            return(Error("no screen"));
        }

        const ScreenSpec&                   spec  = *cooler->model.screen;
        std::optional<std::vector<uint8_t>> rgba  = DecodeBase64(command.value("rgba", std::string()));
        Frame                               frame(spec.width, spec.height);

        if(command.value("width", 0) != spec.width || command.value("height", 0) != spec.height || !rgba || rgba->size() != frame.rgba.size())
        {
            return(Error("the picture does not match the screen"));
        }

        frame.rgba = std::move(*rgba);

        std::vector<char> file(PICTURE_MAGIC, PICTURE_MAGIC + 4);
        file.push_back((char)(spec.width & 0xFF));
        file.push_back((char)(spec.width >> 8));
        file.push_back((char)(spec.height & 0xFF));
        file.push_back((char)(spec.height >> 8));
        file.insert(file.end(), frame.rgba.begin(), frame.rgba.end());

        if(!WriteFile(cooler->PicturePath(folder), file.data(), file.size()))
        {
            return(Error("could not save the picture"));
        }

        cooler->picture     = std::move(frame);
        cooler->picture_new = true;
        cooler->mode        = "picture";
        Save();
        Feed(*cooler, platform.Now());
        return("{\"ok\":true}");
    }

    if(cmd == "face")
    {
        std::string face   = command.value("face", std::string());
        std::string accent = command.value("accent", cooler->accent);

        if(!IsName(face, 32) || !IsColour(accent))
        {
            return(Error("unknown face"));
        }

        cooler->mode   = "face";
        cooler->face   = face;
        cooler->accent = accent;
        cooler->pending.reset();
        Save();
        return("{\"ok\":true}");
    }

    if(cmd == "gif")
    {
        std::optional<std::vector<uint8_t>> data = DecodeBase64(command.value("data", std::string()));
        std::string                         fit  = command.value("fit", std::string("cover"));

        if(!data || data->size() < 6 || data->size() > MAX_GIF_BYTES || std::memcmp(data->data(), "GIF8", 4) != 0)
        {
            return(Error("not a GIF, or larger than 8 MB"));
        }
        if(fit != "cover" && fit != "contain")
        {
            return(Error("unknown fit"));
        }
        if(!WriteFile(cooler->GifPath(folder), (const char*)data->data(), data->size()))
        {
            return(Error("could not save the GIF"));
        }

        cooler->mode = "gif";
        cooler->fit  = fit;
        cooler->pending.reset();
        Save();
        return("{\"ok\":true}");
    }

    return(Error("unknown command"));
}

/*---------------------------------------------------------*\
| The screen player                                         |
\*---------------------------------------------------------*/
std::string CoolerHub::PlayerScript()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    json                                  screens = json::array();

    for(const std::unique_ptr<Cooler>& entry : coolers)
    {
        const Cooler& cooler = *entry;

        if(cooler.screen == nullptr || !cooler.control || !cooler.policy.MayControl() || (cooler.mode != "face" && cooler.mode != "gif"))
        {
            continue;
        }

        json screen = {
            { "key",    cooler.candidate.key },
            { "width",  cooler.model.screen->width },
            { "height", cooler.model.screen->height },
            { "round",  cooler.model.screen->shape == ScreenShape::Circle },
            { "kind",   cooler.mode },
            { "face",   cooler.face },
            { "accent", cooler.accent },
            { "fit",    cooler.fit },
            { "gif",    cooler.GifPath(folder).u8string() },
        };

        if(cooler.reading)
        {
            const CoolingReading& r = *cooler.reading;
            screen["coolant"]  = r.coolant_celsius ? json(*r.coolant_celsius) : json();
            screen["pump_rpm"] = r.pump_rpm ? json(*r.pump_rpm) : json();
            screen["fan_rpm"]  = r.fan_rpm ? json(*r.fan_rpm) : json();
        }

        screens.push_back(screen);
    }

    return(json{ { "screens", screens } }.dump());
}

void CoolerHub::PlayerFrame(const std::string& key, Frame frame)
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr || !frame.Valid() || (cooler->mode != "face" && cooler->mode != "gif"))
    {
        return;
    }

    cooler->pending = std::move(frame);
    Feed(*cooler, platform.Now());
}

/*---------------------------------------------------------*\
| Fan Control                                               |
\*---------------------------------------------------------*/
std::vector<TrapShackFanChannel> CoolerHub::FanChannels()
{
    std::lock_guard<std::recursive_mutex> lock(mutex);
    std::vector<TrapShackFanChannel>      channels;

    for(const std::unique_ptr<Cooler>& entry : coolers)
    {
        const Cooler& cooler = *entry;

        if(!cooler.model.cooling || !cooler.control || !cooler.Ready() || !cooler.policy.MayControl())
        {
            continue;
        }

        const CoolingSpec& spec = *cooler.model.cooling;

        if(spec.pump_channels > 0)
        {
            TrapShackFanChannel pump;
            pump.id          = cooler.candidate.key + ":pump";
            pump.name        = "Pump";
            pump.hardware    = cooler.model.name;
            pump.rpm         = (cooler.reading && cooler.reading->pump_rpm) ? *cooler.reading->pump_rpm : -1;
            pump.percent     = (cooler.reading && cooler.reading->pump_percent) ? (int)*cooler.reading->pump_percent : -1;
            pump.min_percent = spec.pump_floor_percent;
            pump.pump        = true;
            channels.push_back(pump);
        }

        for(unsigned int channel = 0; channel < spec.fan_channels; channel++)
        {
            TrapShackFanChannel fan;
            fan.id          = cooler.candidate.key + ":fan" + (channel == 0 ? std::string() : std::to_string(channel + 1));
            fan.name        = "Block fan" + (spec.fan_channels > 1 ? " " + std::to_string(channel + 1) : std::string());
            fan.hardware    = cooler.model.name;
            fan.rpm         = (channel == 0 && cooler.reading && cooler.reading->fan_rpm) ? *cooler.reading->fan_rpm : -1;
            fan.percent     = (channel == 0 && cooler.reading && cooler.reading->fan_percent) ? (int)*cooler.reading->fan_percent : -1;
            fan.min_percent = spec.fan_floor_percent;
            channels.push_back(fan);
        }
    }

    return(channels);
}

namespace
{
    /* "<key>:pump" -> pump; "<key>:fan" / "<key>:fan2" -> fan channel 0 / 1 */
    bool SplitId(const std::string& id, std::string& key, bool& pump, unsigned int& channel)
    {
        size_t colon = id.rfind(':');
        if(colon == std::string::npos)
        {
            return(false);
        }

        key = id.substr(0, colon);
        std::string part = id.substr(colon + 1);
        pump    = (part == "pump");
        channel = 0;

        if(pump || part == "fan")
        {
            return(true);
        }
        if(part.size() == 4 && part.compare(0, 3, "fan") == 0 && part[3] >= '2' && part[3] <= '9')
        {
            channel = (unsigned int)(part[3] - '1');
            return(true);
        }
        return(false);
    }
}

void CoolerHub::SetFanPercent(const std::string& id, unsigned int percent)
{
    std::string  key;
    bool         pump    = false;
    unsigned int channel = 0;

    if(!SplitId(id, key, pump, channel))
    {
        return;
    }

    std::lock_guard<std::recursive_mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr || cooler->cooling == nullptr || !cooler->control)
    {
        return;
    }

    if(pump)
    {
        if(cooler->cooling->SetPump(percent) != Status::Refused)
        {
            cooler->pump = Channel::Driven;
        }
    }
    else if(channel < cooler->fans.size() && cooler->cooling->SetFan(channel, percent) != Status::Refused)
    {
        cooler->fans[channel] = Channel::Driven;
    }
}

void CoolerHub::ReleaseFan(const std::string& id)
{
    std::string  key;
    bool         pump    = false;
    unsigned int channel = 0;

    if(!SplitId(id, key, pump, channel))
    {
        return;
    }

    std::lock_guard<std::recursive_mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr || cooler->cooling == nullptr)
    {
        return;
    }

    if(pump && cooler->pump == Channel::Driven)
    {
        cooler->pump = Channel::HandedBack;
        cooler->cooling->HandBackPump(cooler->Coolant());
    }
    else if(!pump && channel < cooler->fans.size() && cooler->fans[channel] == Channel::Driven)
    {
        cooler->fans[channel] = Channel::HandedBack;
        cooler->cooling->HandBackFan(channel, cooler->Coolant());
    }
}

/*---------------------------------------------------------*\
| Base64                                                    |
\*---------------------------------------------------------*/
namespace
{
    const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    int Sextet(char c)
    {
        const char* at = (c == '\0') ? nullptr : std::strchr(ALPHABET, c);
        return(at ? (int)(at - ALPHABET) : -1);
    }
}

std::optional<std::vector<uint8_t>> DecodeBase64(const std::string& text)
{
    if(text.size() % 4 != 0)
    {
        return(std::nullopt);
    }

    std::vector<uint8_t> out;
    out.reserve(text.size() / 4 * 3);

    for(size_t i = 0; i < text.size(); i += 4)
    {
        int  values[4];
        int  padding = 0;
        bool last    = (i + 4 == text.size());

        for(int k = 0; k < 4; k++)
        {
            char c = text[i + (size_t)k];

            if(c == '=' && last && k >= 2)
            {
                values[k] = 0;
                padding++;
                continue;
            }
            if(padding > 0 || (values[k] = Sextet(c)) < 0)
            {
                return(std::nullopt);
            }
        }

        unsigned int group = ((unsigned int)values[0] << 18) | ((unsigned int)values[1] << 12) | ((unsigned int)values[2] << 6) | (unsigned int)values[3];

        out.push_back((uint8_t)(group >> 16));
        if(padding < 2)
        {
            out.push_back((uint8_t)(group >> 8));
        }
        if(padding < 1)
        {
            out.push_back((uint8_t)group);
        }
    }

    return(out);
}

}
