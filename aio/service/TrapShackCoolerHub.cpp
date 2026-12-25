/*---------------------------------------------------------*\
| TrapShackCoolerHub.cpp                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackCoolerHub.h"
#include "aio/clip.h"
#include "aio/background_screen.h"
#include "aio/layout.h"
#include "aio/ryujin3.h"
#include "aio/turzx.h"
#include "nlohmann/json.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <deque>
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
    const std::chrono::seconds              STANDBY_RETRY(60);
    const std::chrono::minutes              ASUS_CHECK(5);      /* its service asks about two minutes after it starts */
    const std::chrono::seconds              LOOK_EVERY(1);      /* is the screen still showing ours? */
    const std::chrono::milliseconds         SCREEN_RETRY(500);  /* after a frame the panel did not take, then twice as long each time */
    const std::chrono::milliseconds         SCREEN_RETRY_LONGEST(60000);
    const std::chrono::seconds              TAKEN_WITHIN(60);   /* losing the screen this often in this long is another program */
    const size_t                            TAKEN_TIMES      = 3;
    const int                               CLOSING_TRIES    = 3;
    const std::chrono::milliseconds         CLOSING_PAUSE(100);
    const unsigned int                      MISSES_BEFORE_DISTRUST = 5;
    const unsigned int                      OVERRULED_BEFORE_LETTING_GO = 3;    /* readings in a row with speeds we did not set */
    const float                             CLOSING_MARGIN_C = 5.0f;   /* the loop warms up once nothing drives it */
    const size_t                            MAX_GIF_BYTES    = 16u * 1024u * 1024u;
    const unsigned int                      FAILURES_BEFORE_REOPENING = 3;      /* a screen without readings to tell it is gone */
    const int                               WIDEST_PREVIEW   = 1024;    /* pixels: the app only shows it small */
    const unsigned int                      DIMMEST          = 20;      /* percent: darker looks broken */
    const size_t                            LONGEST_KEY      = 96;
    const size_t                            LONGEST_FACE     = 32;
    const char                              PICTURE_MAGIC[4] = { 'T', 'S', 'P', 'F' };
    const size_t                            KEPT_NAME        = 32;      /* hex digits */
    const std::ptrdiff_t                    MOST_KEPT        = 100;
    const char* const                       KEPT_KINDS[]     = { ".rgba", ".gif", ".behind" };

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

    /* Only what the app makes up for a kept picture: never a path or a device */
    bool IsKeptName(const std::string& text)
    {
        return(text.size() == KEPT_NAME && text.find_first_not_of("0123456789abcdef") == std::string::npos);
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

    bool IsMode(const std::string& text)
    {
        return(text == "builtin" || text == "picture" || text == "face" || text == "gif");
    }

    bool IsTurn(unsigned int degrees)
    {
        return(degrees == 0 || degrees == 90 || degrees == 180 || degrees == 270);
    }

    bool IsBrightness(unsigned int percent)
    {
        return(percent >= DIMMEST && percent <= 100);
    }

    /* What can play behind a layout: a clip, GIF, PNG or JPEG */
    bool IsPicture(const std::vector<uint8_t>& data)
    {
        auto starts = [&data](const char* with, size_t size) { return(data.size() > size && std::memcmp(data.data(), with, size) == 0); };
        return(starts("GIF8", 4) || starts("\x89PNG", 4) || starts("\xFF\xD8\xFF", 3) || !ReadClip(data).empty());
    }

    bool IsFit(const std::string& text)
    {
        return(text == "cover" || text == "contain");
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
            file.close();       /* a full disk may only show here */
            if(!file)
            {
                std::filesystem::remove(tmp, ignore);
                return(false);
            }
        }

        std::error_code failed;
        std::filesystem::rename(tmp, path, failed);
        if(failed)
        {
            std::filesystem::remove(tmp, ignore);
        }
        return(!failed);
    }

    std::vector<uint8_t> ReadFile(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return(std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>()));
    }

    std::optional<Frame> ReadPicture(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        char          head[8] = {};

        if(!file.read(head, sizeof(head)) || std::memcmp(head, PICTURE_MAGIC, 4) != 0)
        {
            return(std::nullopt);
        }

        Frame frame((uint16_t)((uint8_t)head[4] | ((uint8_t)head[5] << 8)), (uint16_t)((uint8_t)head[6] | ((uint8_t)head[7] << 8)));
        if(!file.read((char*)frame.rgba.data(), (std::streamsize)frame.rgba.size()) || !frame.Valid())
        {
            return(std::nullopt);
        }
        return(frame);
    }
}

/*---------------------------------------------------------*\
| Only a driver that is never slow may run on the hub's own |
| thread                                                    |
\*---------------------------------------------------------*/
static std::unique_ptr<Driver> MakeDriver(const DeviceModel& model, Platform& platform)
{
    switch(model.driver)
    {
        case DriverKind::Turzx:
            return(std::make_unique<BackgroundScreen>(std::make_unique<turzx::Device>(
                [&platform](const Frame& frame, int quality) { return(platform.Jpeg(frame, quality)); })));

        case DriverKind::Ryujin3:
            break;
    }
    return(std::make_unique<ryujin3::Device>(nullptr, nullptr));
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
    Ports                               ports;          /* empty: not connected for now */
    std::unique_ptr<Driver>             device;
    GuardedCooling                      cooling;
    GuardedScreen                       screen;         /* the hub's own thread only: a frame is sent without the lock */

    bool                                answered        = false;
    bool                                lost            = false;    /* it did answer, then stopped */
    Clock::time_point                   next_open;
    std::optional<std::string>          firmware;
    Clock::time_point                   next_identify;
    Clock::time_point                   next_read;
    unsigned int                        misses          = 0;
    std::optional<CoolingReading>       reading;
    CoolingWatch                        watch;          /* a stopped pump or hot liquid */

    Channel                             pump            = Channel::Untouched;
    std::vector<Channel>                fans;
    std::optional<CoolingLevels>        left;           /* what the last run left it at, until it has been looked at */
    unsigned int                        overruled       = 0;

    /* What the user chose */
    bool                                control         = false;
    bool                                pause_armoury   = false;
    std::string                         mode            = "builtin";
    std::string                         face            = "temps";
    std::string                         accent          = "#c8102e";
    std::string                         fit             = "cover";
    unsigned int                        turn            = 0;        /* degrees clockwise: the block can sit any way round */
    unsigned int                        brightness      = 100;
    bool                                fahrenheit      = false;
    bool                                clock12         = false;
    std::string                         back            = "wave";   /* behind the faces */
    bool                                off_with_pc     = true;     /* the screen goes dark when the PC is shut down or sleeps */
    unsigned int                        gif_version     = 0;        /* the player must not keep an older GIF */
    std::string                         layout          = "{\"widgets\":[]}";    /* of their own: the face "custom" */
    bool                                behind          = false;    /* a picture or GIF behind it */
    unsigned int                        behind_version  = 0;

    /* The screen */
    std::optional<Frame>                picture;
    bool                                picture_new     = false;
    std::optional<Frame>                pending;
    std::optional<Frame>                shown;                      /* what is up now, the right way round and at full brightness */
    unsigned int                        frames          = 0;
    bool                                screen_ours     = false;
    bool                                dark            = false;    /* switched off with the PC, and not back on yet */
    Clock::time_point                   next_look;
    Clock::time_point                   next_standby;
    Clock::time_point                   screen_retry_at;
    unsigned int                        screen_failures = 0;
    std::deque<Clock::time_point>       screen_lost;    /* when it was found gone, lately */

    Cooler(const Candidate& new_candidate, const DeviceModel& new_model, Platform& platform)
        : candidate(new_candidate), model(new_model), policy(new_model.support, new_model.firmware_prefix),
          device(MakeDriver(new_model, platform)), cooling(model, *device, policy), screen(model, *device, policy)
    {
        if(model.cooling)
        {
            fans.assign(model.cooling->fan_channels, Channel::Untouched);
        }
        if(ScreenOnly())
        {
            mode = "face";
        }
        turn    = model.turn;
        control = (model.support == Support::Verified);
    }

    /* No pump or fans: only a screen, which its own program may want too. Only one can have it open */
    bool ScreenOnly() const { return(!model.cooling); }
    bool Wanted() const     { return(control || !ScreenOnly()); }

    bool Connected() const { return(ports.hid != nullptr || (ScreenOnly() && ports.bulk != nullptr)); }
    bool Ready() const     { return(Connected() && policy.FirmwareTrusted()); }

    /* Everything it has is open: a screen another app held is tried again */
    bool Complete() const  { return(Connected() && (!model.screen || ports.bulk != nullptr)); }

    bool PlaysLive() const   { return(mode == "face" || mode == "gif"); }
    bool NeedsPlayer() const { return(ports.bulk != nullptr && control && policy.MayControl() && PlaysLive()); }

    /* The screen as you look at it, with the block turned */
    ScreenSpec Upright() const
    {
        ScreenSpec spec = *model.screen;
        if(turn % 180 != 0)
        {
            std::swap(spec.width, spec.height);
        }
        return(spec);
    }

    /* An upright frame as the panel needs it */
    std::optional<Frame> ForPanel(const Frame& frame) const
    {
        std::optional<Frame> fitted = FitToScreen(frame, Upright(), Fit::Cover);
        if(fitted)
        {
            if(turn != 0)
            {
                fitted = Turned(*fitted, turn);
            }
            Dim(*fitted, brightness);
        }
        return(fitted);
    }

    /* What is up is sent again, unless something newer is on its way */
    void ShowAgain()
    {
        picture_new = picture.has_value();
        if(PlaysLive() && !pending)
        {
            pending = shown;
        }
    }

    /* Its screen is switched off with the PC */
    bool GoesOff() const
    {
        return(control && off_with_pc && model.screen && Connected());
    }

    /* Another program keeps putting its own on the screen */
    bool ScreenTaken(Clock::time_point now)
    {
        while(!screen_lost.empty() && now - screen_lost.front() > TAKEN_WITHIN)
        {
            screen_lost.pop_front();
        }
        return(control && screen_lost.size() >= TAKEN_TIMES);
    }

    bool Held() const { return(pump != Channel::Untouched); }       /* channels are taken over together */

    void SetChannels(Channel to)
    {
        pump = to;
        fans.assign(fans.size(), to);
    }

    /* What the user just asked for is tried at once, however often the screen refused before */
    void Choose(const char* new_mode)
    {
        mode            = new_mode;
        screen_failures = 0;
        screen_retry_at = {};
    }

    std::optional<float> Coolant() const
    {
        return(reading ? reading->coolant_celsius : std::nullopt);
    }

    std::filesystem::path PicturePath(const std::filesystem::path& where) const { return(where / (candidate.key + ".rgba")); }
    std::filesystem::path GifPath(const std::filesystem::path& where) const     { return(where / (candidate.key + ".gif")); }
    std::filesystem::path BehindPath(const std::filesystem::path& where) const  { return(where / (candidate.key + ".behind")); }
};

CoolerHub::CoolerHub(Platform& new_platform, std::filesystem::path new_folder)
    : platform(new_platform), folder(std::move(new_folder))
{
    ryujin3::RegisterModels(registry);
    turzx::RegisterModels(registry);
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

    /* Two coolers of one model with the same serial (or none): told apart by where they are plugged in */
    std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) { return(a.place < b.place); });

    std::map<std::string, unsigned int> times;
    for(Candidate& candidate : found)
    {
        unsigned int time = ++times[candidate.key];
        if(time > 1)
        {
            candidate.key += "-" + std::to_string(time);
        }
    }

    std::lock_guard<std::mutex> lock(mutex);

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
        if(model == nullptr)
        {
            continue;
        }

        Cooler* cooler = Find(candidate.key);

        if(cooler == nullptr)
        {
            coolers.push_back(std::make_unique<Cooler>(candidate, *model, platform));
            cooler = coolers.back().get();
            Restore(*cooler);
        }
        else if(cooler->candidate.place != candidate.place)
        {
            cooler->candidate = candidate;
            Lose(*cooler);
        }

        if(cooler->Wanted() && !cooler->Complete())
        {
            Open(*cooler);
        }
    }
}

static std::vector<uint8_t> Bytes(const json& array)
{
    std::vector<uint8_t> bytes;
    for(const json& value : array)
    {
        bytes.push_back(value.is_number_unsigned() && value.get<unsigned int>() <= 255 ? (uint8_t)value.get<unsigned int>() : (uint8_t)0);
    }
    return(bytes);
}

/*---------------------------------------------------------*\
| What the user chose last time. Anything that is not what  |
| this program writes is left at its default.               |
\*---------------------------------------------------------*/
void CoolerHub::Restore(Cooler& cooler)
{
    std::map<std::string, std::string>::const_iterator entry = saved.find(cooler.candidate.key);
    if(entry == saved.end())
    {
        return;
    }

    json        settings = json::parse(entry->second, nullptr, false);
    std::string text;

    auto read = [&](const char* name)
    {
        bool found = settings.contains(name) && settings[name].is_string();
        text = found ? settings[name].get<std::string>() : std::string();
        return(found);
    };

    if(settings.contains("control") && settings["control"].is_boolean())
    {
        cooler.control = settings["control"].get<bool>();
    }
    if(settings.contains("pause_armoury") && settings["pause_armoury"].is_boolean())
    {
        cooler.pause_armoury = settings["pause_armoury"].get<bool>();
    }
    if(settings.contains("turn") && settings["turn"].is_number_unsigned() && IsTurn(settings["turn"].get<unsigned int>()))
    {
        cooler.turn = settings["turn"].get<unsigned int>();
    }
    if(settings.contains("brightness") && settings["brightness"].is_number_unsigned() && IsBrightness(settings["brightness"].get<unsigned int>()))
    {
        cooler.brightness = settings["brightness"].get<unsigned int>();
    }
    if(settings.contains("fahrenheit") && settings["fahrenheit"].is_boolean())
    {
        cooler.fahrenheit = settings["fahrenheit"].get<bool>();
    }
    if(settings.contains("clock12") && settings["clock12"].is_boolean())
    {
        cooler.clock12 = settings["clock12"].get<bool>();
    }
    if(settings.contains("back") && settings["back"].is_string() && IsBackground(settings["back"].get<std::string>()))
    {
        cooler.back = settings["back"].get<std::string>();
    }
    if(settings.contains("off_with_pc") && settings["off_with_pc"].is_boolean())
    {
        cooler.off_with_pc = settings["off_with_pc"].get<bool>();
    }
    if(settings.contains("own_display") && settings["own_display"].is_array())
    {
        cooler.device->SetOwnDisplay(Bytes(settings["own_display"]));
        cooler.dark = true;
    }
    if(settings.contains("own_standby") && settings["own_standby"].is_array())
    {
        cooler.device->SetOwnStandby(Bytes(settings["own_standby"]));
    }
    if(settings.contains("left_pump") && settings["left_pump"].is_number_unsigned()
    && settings.contains("left_fan")  && settings["left_fan"].is_number_unsigned())
    {
        cooler.left = CoolingLevels{ settings["left_pump"].get<unsigned int>(), settings["left_fan"].get<unsigned int>() };
    }
    if(read("mode") && IsMode(text))
    {
        cooler.mode = text;
    }
    if(read("face") && IsName(text, LONGEST_FACE))
    {
        cooler.face = text;
    }
    if(settings.contains("layout"))
    {
        cooler.layout = CleanLayout(settings["layout"].dump()).value_or(cooler.layout);
    }
    if(settings.contains("behind") && settings["behind"].is_boolean())
    {
        cooler.behind = settings["behind"].get<bool>();
    }
    if(read("accent") && IsColour(text))
    {
        cooler.accent = text;
    }
    if(read("fit") && IsFit(text))
    {
        cooler.fit = text;
    }

    if(cooler.mode == "picture")
    {
        cooler.picture     = ReadPicture(cooler.PicturePath(folder));
        cooler.picture_new = cooler.picture.has_value();
    }
}

void CoolerHub::Open(Cooler& cooler)
{
    Clock::time_point    now   = platform.Now();
    std::optional<Ports> ports = platform.Open(cooler.candidate);

    cooler.next_open = now + IDENTIFY_EVERY;

    /* Already connected, and the screen that was missing still is: nothing to change */
    if(!ports || (cooler.Connected() && !ports->bulk))
    {
        return;
    }

    cooler.device->Attach(ports->hid.get(), ports->bulk.get());
    cooler.ports           = std::move(*ports);
    cooler.next_identify   = now;
    cooler.screen_retry_at = now;
    cooler.screen_failures = 0;
    cooler.ShowAgain();
    cooler.cooling.Forget();
    cooler.policy.SetFirmware(std::nullopt);
}

/*---------------------------------------------------------*\
| It stopped answering: unplugged, asleep, or another app   |
| took it. No writes until it is opened and answers again.  |
\*---------------------------------------------------------*/
void CoolerHub::Lose(Cooler& cooler)
{
    cooler.device->Attach(nullptr, nullptr);
    cooler.ports    = Ports();
    cooler.lost     = cooler.lost || cooler.answered;
    cooler.answered = false;
    cooler.firmware.reset();
    cooler.reading.reset();
    cooler.watch.Clear();
    cooler.policy.SetFirmware(std::nullopt);
}

/*---------------------------------------------------------*\
| A screen of its own is closed: what it was sent last goes |
| out first, and nothing else waits for that                |
\*---------------------------------------------------------*/
void CoolerHub::Release(Cooler& cooler, std::unique_lock<std::mutex>& lock)
{
    lock.unlock();
    cooler.device->Attach(nullptr, nullptr);
    lock.lock();
    Lose(cooler);
    cooler.next_open = platform.Now() + IDENTIFY_EVERY;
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
    cooler.next_identify = now + IDENTIFY_EVERY;
    cooler.next_read     = now;
    cooler.misses        = 0;

    if(!cooler.firmware)
    {
        Lose(cooler);
        return;
    }

    cooler.answered = true;
    cooler.policy.SetFirmware(cooler.firmware);
}

void CoolerHub::Tick()
{
    std::unique_lock<std::mutex> lock(mutex);

    for(std::unique_ptr<Cooler>& entry : coolers)
    {
        Cooler&           cooler = *entry;
        Clock::time_point now    = platform.Now();

        if(cooler.Wanted() && !cooler.Connected() && now >= cooler.next_open)
        {
            Open(cooler);
        }

        if(cooler.Connected() && !cooler.policy.FirmwareTrusted())
        {
            Identify(cooler, now);
        }

        if(cooler.Ready() && cooler.model.cooling && now >= cooler.next_read)
        {
            ReadCooler(cooler, now);
        }

        Feed(cooler, lock);

        if(cooler.ScreenOnly() && cooler.Connected() && (!cooler.Wanted() || cooler.screen_failures >= FAILURES_BEFORE_REOPENING))
        {
            Release(cooler, lock);
        }
    }
}

void CoolerHub::ReadCooler(Cooler& cooler, Clock::time_point now)
{
    cooler.next_read = now + READ_EVERY;

    std::optional<CoolingReading> reading = cooler.cooling.Read();

    if(reading)
    {
        cooler.reading = reading;
        cooler.misses  = 0;
        cooler.lost    = false;
        cooler.watch.Feed(*reading, now);
        WatchSpeeds(cooler);
    }
    else if(++cooler.misses >= MISSES_BEFORE_DISTRUST)
    {
        Lose(cooler);
        return;
    }

    HandBack(cooler, cooler.Coolant());
}

/*---------------------------------------------------------*\
| Does it run at the speeds we set? While the user has      |
| control on here, ours go back up. With control off, a     |
| cooler another program set is that program's. One still   |
| at what the last run left it at comes back to a calm      |
| level instead of staying there for good.                  |
\*---------------------------------------------------------*/
void CoolerHub::WatchSpeeds(Cooler& cooler)
{
    if(cooler.left && !cooler.Held())
    {
        cooler.cooling.Resume(*cooler.left);

        if(cooler.cooling.RunsAsSent(*cooler.reading)) cooler.SetChannels(Channel::HandedBack);
        else                                           cooler.cooling.LetGo();
    }
    cooler.left.reset();

    if(!cooler.Held() || cooler.cooling.RunsAsSent(*cooler.reading))
    {
        cooler.overruled = 0;
    }
    else if(cooler.control)
    {
        cooler.cooling.Forget();
    }
    else if(++cooler.overruled >= OVERRULED_BEFORE_LETTING_GO)
    {
        cooler.cooling.LetGo();
        cooler.SetChannels(Channel::Untouched);
        cooler.overruled = 0;
        Save();
    }
}

bool CoolerHub::HandBack(Cooler& cooler, std::optional<float> coolant)
{
    bool done = true;

    if(cooler.pump == Channel::HandedBack)
    {
        done = (cooler.cooling.HandBackPump(coolant) == Status::Ok);
    }

    for(size_t channel = 0; channel < cooler.fans.size(); channel++)
    {
        if(cooler.fans[channel] == Channel::HandedBack)
        {
            done = (cooler.cooling.HandBackFan((unsigned int)channel, coolant) == Status::Ok) && done;
        }
    }

    return(done);
}

/*---------------------------------------------------------*\
| The screen. Sending a frame can take seconds when a panel |
| is stuck, so the lock is let go of meanwhile: fans, pumps |
| and the app never wait for a screen.                      |
\*---------------------------------------------------------*/
void CoolerHub::Feed(Cooler& cooler, std::unique_lock<std::mutex>& lock)
{
    Clock::time_point now     = platform.Now();
    const bool        builtin = !cooler.control || (cooler.mode == "builtin");

    const bool        standby = !(cooler.control && cooler.off_with_pc) && !cooler.device->OwnStandby().empty();

    if(cooler.control || cooler.dark || standby)
    {
        cooler.policy.SetExperimentalOptIn(true);
    }

    /* With the PC off it may show its own again */
    if(standby && cooler.Ready() && now >= cooler.next_standby)
    {
        if(cooler.screen.RestoreStandby() == Status::Ok)
        {
            Save();
        }
        else
        {
            cooler.next_standby = now + STANDBY_RETRY;
        }
    }

    if(builtin)
    {
        cooler.shown.reset();
        if(cooler.dark && cooler.screen.ShowBuiltIn() == Status::Ok)
        {
            cooler.dark = false;
            Save();
        }
        if(cooler.screen_ours)
        {
            cooler.screen_ours = (cooler.screen.ShowBuiltIn() != Status::Ok) && cooler.control;
        }
        if(!cooler.control)
        {
            cooler.policy.SetExperimentalOptIn(false);
        }
        return;
    }

    if(!cooler.policy.MayControl() || cooler.ports.bulk == nullptr || now < cooler.screen_retry_at)
    {
        return;
    }

    std::optional<Frame> next;
    const bool           picture = (cooler.mode == "picture");

    if(picture && cooler.picture && cooler.picture_new)
    {
        next               = cooler.picture;
        cooler.picture_new = false;
    }
    else if(!picture && cooler.pending)
    {
        next = std::move(cooler.pending);
        cooler.pending.reset();
    }
    else if(!cooler.screen.Showing() || now < cooler.next_look)
    {
        return;
    }

    /* A panel keeps the last frame up by itself. Only one that lost it gets it again */
    const std::optional<Frame> panel = next ? cooler.ForPanel(*next) : std::nullopt;

    lock.unlock();
    const bool   kept   = !next && cooler.screen.StillShowing();
    const Status status = panel ? cooler.screen.Show(*panel, Fit::Cover, now) : (kept ? Status::Ok : cooler.screen.Repeat(now));
    lock.lock();

    if(status == Status::Refused)
    {
        /* Too soon after the last one: next time, unless something newer came meanwhile */
        if(next && picture)
        {
            cooler.picture_new = true;
        }
        else if(next && !cooler.pending)
        {
            cooler.pending = std::move(next);
        }
        return;
    }

    /* It was fine until now */
    if(!cooler.ScreenOnly() && cooler.screen_failures == 0 && ((!next && !kept) || (cooler.screen_ours && status == Status::Failed)))
    {
        cooler.screen_lost.push_back(now);
    }

    if(next)
    {
        cooler.shown = std::move(next);
        cooler.frames++;
    }

    cooler.next_look   = now + LOOK_EVERY;
    cooler.screen_ours = true;

    if(status == Status::Ok)
    {
        cooler.screen_failures = 0;
        if(cooler.dark)
        {
            cooler.dark = false;
            Save();
        }
    }
    else
    {
        cooler.next_look       = now;
        cooler.screen_retry_at = platform.Now() + std::min(SCREEN_RETRY * (1 << std::min(cooler.screen_failures, 7u)), SCREEN_RETRY_LONGEST);
        cooler.screen_failures++;
    }
}

bool CoolerHub::ArmouryPaused()
{
    std::lock_guard<std::mutex> lock(mutex);
    return(PausesArmoury());
}

bool CoolerHub::AsusChecking()
{
    std::lock_guard<std::mutex> lock(mutex);
    return(AsusCheck() == "asking");
}

void CoolerHub::AsusAnswered()
{
    std::lock_guard<std::mutex> lock(mutex);
    asus_answered = true;
}

std::string CoolerHub::AsusCheck()
{
    /* Once Armoury Crate isn't paused it checks by itself */
    if(!asus_check_since || !PausesArmoury())
    {
        return("");
    }
    return(asus_answered ? "answered" : platform.Now() - *asus_check_since < ASUS_CHECK ? "asking" : "silent");
}

bool CoolerHub::PausesArmoury()
{
    for(const std::unique_ptr<Cooler>& cooler : coolers)
    {
        /* One whose firmware isn't known is left to Armoury Crate */
        const bool unknown = cooler->answered && !cooler->policy.FirmwareTrusted();
        if(cooler->control && cooler->pause_armoury && !unknown)
        {
            return(true);
        }
    }
    return(false);
}

void CoolerHub::SetControl(Cooler& cooler, bool on)
{
    if(on == cooler.control)
    {
        return;
    }

    if(!on)
    {
        /* Pump and fans to their safe level; the next Tick gives the screen back */
        if(cooler.Held())
        {
            cooler.SetChannels(Channel::HandedBack);
        }

        HandBack(cooler, cooler.Coolant());
    }

    cooler.control     = on;
    cooler.picture_new = cooler.picture.has_value();
    Save();
}

bool CoolerHub::SwitchOff(Cooler& cooler)
{
    /* A cooler busy with a frame can miss it, and there is no later */
    for(int attempt = 1; cooler.screen.SwitchOff() != Status::Ok; attempt++)
    {
        if(attempt == CLOSING_TRIES)
        {
            return(false);
        }
        platform.Pause(CLOSING_PAUSE);
    }

    cooler.screen_ours = false;
    cooler.dark        = true;
    cooler.ShowAgain();
    return(true);
}

bool CoolerHub::Sleep()
{
    std::lock_guard<std::mutex> lock(mutex);
    bool                        all_off = true;

    for(std::unique_ptr<Cooler>& cooler : coolers)
    {
        if(cooler->GoesOff())
        {
            all_off = SwitchOff(*cooler) && all_off;
        }
    }

    /* Should the PC not wake up again but start afresh */
    Save();
    return(all_off);
}

bool CoolerHub::Close(bool pc_off)
{
    std::lock_guard<std::mutex> lock(mutex);
    bool                        all_off = true;

    for(std::unique_ptr<Cooler>& entry : coolers)
    {
        Cooler& cooler = *entry;

        if(!cooler.Connected())
        {
            continue;
        }

        std::optional<float> coolant = cooler.Coolant();
        if(coolant)
        {
            *coolant += CLOSING_MARGIN_C;
        }

        if(cooler.Held())
        {
            cooler.SetChannels(Channel::HandedBack);
        }

        /* Nothing looks after it from here on, so be sure */
        for(int attempt = 1; !HandBack(cooler, coolant) && attempt < CLOSING_TRIES; attempt++)
        {
            platform.Pause(CLOSING_PAUSE);
        }

        if(pc_off && cooler.GoesOff())
        {
            all_off = SwitchOff(cooler) && all_off;
        }
        if(cooler.screen_ours)
        {
            cooler.screen.ShowBuiltIn();
        }
    }

    Save();
    coolers.clear();
    return(all_off);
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
        if(entry.value().is_object() && IsName(entry.key(), LONGEST_KEY))
        {
            saved[entry.key()] = entry.value().dump();
        }
    }
}

void CoolerHub::Save()
{
    for(const std::unique_ptr<Cooler>& cooler : coolers)
    {
        json settings = {
            { "control", cooler->control },
            { "pause_armoury", cooler->pause_armoury },
            { "mode",    cooler->mode },
            { "face",    cooler->face },
            { "accent",  cooler->accent },
            { "fit",     cooler->fit },
            { "turn",       cooler->turn },
            { "brightness", cooler->brightness },
            { "fahrenheit", cooler->fahrenheit },
            { "clock12",    cooler->clock12 },
            { "back",       cooler->back },
            { "layout",     json::parse(cooler->layout) },
            { "behind",     cooler->behind },
            { "off_with_pc", cooler->off_with_pc },
        };

        if(cooler->dark)
        {
            settings["own_display"] = cooler->device->OwnDisplay();
        }
        if(!cooler->device->OwnStandby().empty())
        {
            settings["own_standby"] = cooler->device->OwnStandby();
        }

        const std::optional<CoolingLevels> left = cooler->Held() ? cooler->cooling.Levels() : cooler->left;
        if(left)
        {
            settings["left_pump"] = left->pump_percent;
            settings["left_fan"]  = left->fan_percent;
        }
        saved[cooler->candidate.key] = settings.dump();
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
    /* Any signed-in program can send anything: a value of the wrong type throws */
    try
    {
        return(Answer(request));
    }
    catch(const json::exception&)
    {
        return(Error("bad request"));
    }
}

std::string CoolerHub::Answer(const std::string& request)
{
    json command = json::parse(request, nullptr, false);

    if(!command.is_object())
    {
        return(Error("bad request"));
    }

    std::lock_guard<std::mutex> lock(mutex);
    std::string                           cmd = command.value("cmd", std::string());

    if(cmd == "list")
    {
        json list = json::array();

        for(std::unique_ptr<Cooler>& entry : coolers)
        {
            Cooler&       cooler = *entry;
            const char*   state  = !cooler.Wanted() ? "standby"
                                 : !cooler.Connected() ? (cooler.lost ? "no_answer" : "no_access")
                                 : cooler.policy.FirmwareTrusted() ? "ready"
                                 : cooler.answered ? "unknown_firmware" : "no_answer";

            json item = {
                { "key",       cooler.candidate.key },
                { "name",      cooler.model.name },
                { "support",   cooler.model.support == Support::Verified ? "verified" : "experimental" },
                { "state",     state },
                { "firmware",  cooler.firmware.value_or("") },
                { "control",   cooler.control },
                { "pause_armoury", cooler.pause_armoury },
                { "mode",      cooler.mode },
                { "face",      cooler.face },
                { "accent",    cooler.accent },
                { "fit",       cooler.fit },
                { "turn",      cooler.turn },
                { "brightness", cooler.brightness },
                { "fahrenheit", cooler.fahrenheit },
                { "clock12",   cooler.clock12 },
                { "back",      cooler.back },
                { "layout",    json::parse(cooler.layout) },
                { "behind",    cooler.behind },
                { "off_with_pc", cooler.off_with_pc },
                { "frame",     cooler.frames },
                { "screen_taken", cooler.ScreenTaken(platform.Now()) },
                { "alert",     cooler.watch.Alert() == CoolingAlert::PumpStopped ? "pump_stopped"
                             : cooler.watch.Alert() == CoolingAlert::LiquidHot   ? "liquid_hot" : "" },
            };

            if(cooler.model.screen)
            {
                item["screen"] = {
                    { "width",     cooler.model.screen->width },
                    { "height",    cooler.model.screen->height },
                    { "round",     cooler.model.screen->shape == ScreenShape::Circle },
                    { "available", cooler.ports.bulk != nullptr },
                    { "frame_ms",  cooler.model.screen->min_frame_interval.count() },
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

        const std::string asus    = AsusCheck();
        const auto        seconds = asus == "asking" ? std::chrono::duration_cast<std::chrono::seconds>(platform.Now() - *asus_check_since).count() : 0;
        return(json{ { "ok", true }, { "coolers", list }, { "asus_check", asus }, { "asus_seconds", seconds } }.dump());
    }

    /* On its own Armoury Crate checks once a day, which it can't while it is paused */
    if(cmd == "asus_check")
    {
        if(!PausesArmoury())
        {
            return(Error("Armoury Crate isn't paused, so it checks by itself"));
        }
        if(AsusCheck() != "asking")
        {
            asus_check_since = platform.Now();
            asus_answered    = false;
        }
        return("{\"ok\":true}");
    }

    if(cmd == "drop")
    {
        return(Drop(command.value("name", std::string())));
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

    if(cmd == "pause_armoury")
    {
        cooler->pause_armoury = command.value("on", false);
        Save();
        return("{\"ok\":true}");
    }

    if(cmd == "builtin")
    {
        cooler->Choose("builtin");
        cooler->pending.reset();
        Save();
        return("{\"ok\":true}");
    }

    if(cmd == "picture")
    {
        if(!cooler->model.screen)
        {
            return(Error("no screen"));
        }

        const ScreenSpec                    spec  = cooler->Upright();
        std::optional<std::vector<uint8_t>> rgba  = DecodeBase64(command.value("rgba", std::string()));
        Frame                               frame(spec.width, spec.height);

        if(command.value("width", 0) != spec.width || command.value("height", 0) != spec.height || !rgba || rgba->size() != frame.rgba.size())
        {
            return(Error("the picture does not match the screen"));
        }

        frame.rgba = std::move(*rgba);
        return(ShowPicture(*cooler, std::move(frame)));
    }

    if(cmd == "face")
    {
        std::string face   = command.value("face", std::string());
        std::string accent = command.value("accent", cooler->accent);

        if(!IsName(face, LONGEST_FACE) || !IsColour(accent))
        {
            return(Error("unknown face"));
        }
        if(command.contains("layout"))
        {
            const std::optional<std::string> layout = CleanLayout(command["layout"].dump());
            if(!layout)
            {
                return(Error("that layout can't be shown"));
            }
            cooler->layout = *layout;
        }

        cooler->Choose("face");
        cooler->face   = face;
        cooler->accent = accent;
        cooler->pending.reset();
        Save();
        return("{\"ok\":true}");
    }

    /* The colour of the faces, whatever is chosen */
    if(cmd == "accent")
    {
        const std::string accent = command.value("accent", std::string());

        if(!IsColour(accent))
        {
            return(Error("unknown color"));
        }

        cooler->accent = accent;
        Save();
        return("{\"ok\":true}");
    }

    if(cmd == "gif")
    {
        std::optional<std::vector<uint8_t>> data = DecodeBase64(command.value("data", std::string()));
        return(PlayGif(*cooler, data.value_or(std::vector<uint8_t>()), command.value("fit", std::string("cover"))));
    }

    /* Behind a layout: without data it is asked for (of a clip, the first frame), empty data takes it away */
    if(cmd == "behind" && !command.contains("data"))
    {
        std::vector<uint8_t>         data   = ReadFile(cooler->BehindPath(folder));
        const std::vector<ClipFrame> frames = ReadClip(data);
        if(!frames.empty())
        {
            data = std::vector<uint8_t>(data.begin() + (std::ptrdiff_t)frames[0].at, data.begin() + (std::ptrdiff_t)(frames[0].at + frames[0].size));
        }
        return(json{ { "ok", cooler->behind && !data.empty() }, { "data", EncodeBase64(data) } }.dump());
    }
    if(cmd == "behind")
    {
        const std::optional<std::vector<uint8_t>> data = DecodeBase64(command.value("data", std::string()));

        return(data ? PutBehind(*cooler, *data) : Error("that picture can't be shown"));
    }

    if(cmd == "keep")
    {
        return(Keep(*cooler, command.value("name", std::string())));
    }
    if(cmd == "recall")
    {
        return(Recall(*cooler, command.value("name", std::string())));
    }

    if(cmd == "screen")
    {
        const unsigned int turn       = command.value("turn", cooler->turn);
        const unsigned int brightness = command.value("brightness", cooler->brightness);

        const std::string back = command.value("back", cooler->back);

        if(!IsTurn(turn) || !IsBrightness(brightness) || !IsBackground(back))
        {
            return(Error("the screen can't be set like that"));
        }

        cooler->turn       = turn;
        cooler->brightness = brightness;
        cooler->fahrenheit = command.value("fahrenheit", cooler->fahrenheit);
        cooler->clock12    = command.value("clock12", cooler->clock12);
        cooler->back       = back;
        cooler->off_with_pc = command.value("off_with_pc", cooler->off_with_pc);

        cooler->ShowAgain();
        Save();
        return("{\"ok\":true}");
    }

    if(cmd == "shown")
    {
        if(!cooler->shown)
        {
            return(Error("nothing of ours is on the screen"));
        }

        ScreenSpec small = cooler->Upright();
        while(std::max(small.width, small.height) > WIDEST_PREVIEW)
        {
            small.width  /= 2;
            small.height /= 2;
        }

        const std::optional<Frame> copy = FitToScreen(*cooler->shown, small, Fit::Cover);
        if(!copy)
        {
            return(Error("nothing of ours is on the screen"));
        }
        return(json{ { "ok", true }, { "width", copy->width }, { "height", copy->height }, { "rgba", EncodeBase64(copy->rgba) } }.dump());
    }

    return(Error("unknown command"));
}

/*---------------------------------------------------------*\
| Pictures and GIFs                                         |
\*---------------------------------------------------------*/
std::string CoolerHub::ShowPicture(Cooler& cooler, Frame frame)
{
    std::vector<char> file(PICTURE_MAGIC, PICTURE_MAGIC + 4);
    file.push_back((char)(frame.width & 0xFF));
    file.push_back((char)(frame.width >> 8));
    file.push_back((char)(frame.height & 0xFF));
    file.push_back((char)(frame.height >> 8));
    file.insert(file.end(), frame.rgba.begin(), frame.rgba.end());

    if(!WriteFile(cooler.PicturePath(folder), file.data(), file.size()))
    {
        return(Error("could not save the picture"));
    }

    cooler.picture     = std::move(frame);
    cooler.picture_new = true;
    cooler.Choose("picture");
    Save();
    return("{\"ok\":true}");
}

std::string CoolerHub::PlayGif(Cooler& cooler, const std::vector<uint8_t>& data, const std::string& fit)
{
    if(data.size() < 6 || data.size() > MAX_GIF_BYTES || (std::memcmp(data.data(), "GIF8", 4) != 0 && ReadClip(data).empty()))
    {
        return(Error("that animation can't be played"));
    }
    if(!IsFit(fit))
    {
        return(Error("unknown fit"));
    }
    if(!WriteFile(cooler.GifPath(folder), (const char*)data.data(), data.size()))
    {
        return(Error("could not save the GIF"));
    }

    cooler.Choose("gif");
    cooler.fit = fit;
    cooler.gif_version++;
    cooler.pending.reset();
    Save();
    return("{\"ok\":true}");
}

/* Without data, what was there goes */
std::string CoolerHub::PutBehind(Cooler& cooler, const std::vector<uint8_t>& data)
{
    if(data.size() > MAX_GIF_BYTES || (!data.empty() && !IsPicture(data)))
    {
        return(Error("that picture can't be shown"));
    }
    if(data.empty())
    {
        std::error_code gone;
        std::filesystem::remove(cooler.BehindPath(folder), gone);
    }
    else if(!WriteFile(cooler.BehindPath(folder), (const char*)data.data(), data.size()))
    {
        return(Error("could not save the picture"));
    }

    cooler.behind = !data.empty();
    cooler.behind_version++;
    Save();
    return("{\"ok\":true}");
}

std::filesystem::path CoolerHub::KeptPath(const std::string& name, const char* kind) const
{
    return(folder / "kept" / (name + kind));
}

std::string CoolerHub::Keep(const Cooler& cooler, const std::string& name)
{
    const bool picture = cooler.mode == "picture";
    const bool gif     = cooler.mode == "gif";

    if(!IsKeptName(name) || (!picture && !gif && !(cooler.mode == "face" && cooler.behind)))
    {
        return(Error("there is no picture to keep"));
    }

    /* A name that has a copy gets a new one in its place, once that is written */
    std::error_code                           none;
    const std::filesystem::directory_iterator kept(folder / "kept", none);
    const bool                                again = std::any_of(std::begin(KEPT_KINDS), std::end(KEPT_KINDS), [&](const char* kind)
    {
        std::error_code unknown;
        return(std::filesystem::exists(KeptPath(name, kind), unknown));
    });

    if(!none && !again && std::distance(begin(kept), end(kept)) >= MOST_KEPT)
    {
        return(Error("Your profiles hold too many pictures. Delete a profile you don't use."));
    }

    const std::vector<uint8_t> data = ReadFile(picture ? cooler.PicturePath(folder) : gif ? cooler.GifPath(folder) : cooler.BehindPath(folder));

    const std::string          now  = picture ? ".rgba" : gif ? ".gif" : ".behind";

    if(data.empty() || !WriteFile(KeptPath(name, now.c_str()), (const char*)data.data(), data.size()))
    {
        return(Error("The picture on the screen couldn't be kept in the profile."));
    }

    for(const char* kind : KEPT_KINDS)
    {
        std::error_code gone;
        if(kind != now) std::filesystem::remove(KeptPath(name, kind), gone);
    }
    return("{\"ok\":true}");
}

std::string CoolerHub::Recall(Cooler& cooler, const std::string& name)
{
    if(IsKeptName(name) && cooler.model.screen)
    {
        std::optional<Frame> picture = ReadPicture(KeptPath(name, ".rgba"));
        if(picture)
        {
            return(ShowPicture(cooler, std::move(*picture)));
        }

        const std::vector<uint8_t> gif = ReadFile(KeptPath(name, ".gif"));
        if(!gif.empty())
        {
            return(PlayGif(cooler, gif, "cover"));
        }

        const std::vector<uint8_t> behind = ReadFile(KeptPath(name, ".behind"));
        if(!behind.empty())
        {
            return(PutBehind(cooler, behind));
        }
    }
    return(Error("This profile's picture isn't on the PC any more. Put it on the screen and save the profile again."));
}

std::string CoolerHub::Drop(const std::string& name)
{
    if(!IsKeptName(name))
    {
        return(Error("unknown picture"));
    }

    for(const char* kind : KEPT_KINDS)
    {
        std::error_code gone;
        std::filesystem::remove(KeptPath(name, kind), gone);
    }
    return("{\"ok\":true}");
}

/*---------------------------------------------------------*\
| The screen player                                         |
\*---------------------------------------------------------*/
bool CoolerHub::PlayerWanted()
{
    std::lock_guard<std::mutex> lock(mutex);

    return(std::any_of(coolers.begin(), coolers.end(), [](const std::unique_ptr<Cooler>& cooler) { return(cooler->NeedsPlayer()); }));
}

std::string CoolerHub::PlayerScript(const Temperatures& temperatures)
{
    std::lock_guard<std::mutex> lock(mutex);
    json                        screens = json::array();

    for(const std::unique_ptr<Cooler>& entry : coolers)
    {
        const Cooler& cooler = *entry;

        if(!cooler.NeedsPlayer())
        {
            continue;
        }

        const ScreenSpec spec   = cooler.Upright();
        json             screen = {
            { "key",    cooler.candidate.key },
            { "width",  spec.width },
            { "height", spec.height },
            { "round",  spec.shape == ScreenShape::Circle },
            { "fahrenheit", cooler.fahrenheit },
            { "clock12", cooler.clock12 },
            { "back",   cooler.back },
            { "kind",   cooler.mode },
            { "face",   cooler.face },
            { "accent", cooler.accent },
            { "fit",    cooler.fit },
            { "gif",    cooler.GifPath(folder).u8string() },
            { "gif_version", cooler.gif_version },
            { "layout", json::parse(cooler.layout) },
            { "behind_version", cooler.behind_version },
        };
        if(cooler.behind)
        {
            screen["behind"] = cooler.BehindPath(folder).u8string();
        }

        /* A screen of its own shows the cooler next to it */
        const Cooler* source = &cooler;
        for(const std::unique_ptr<Cooler>& other : coolers)
        {
            source = (!source->reading && cooler.ScreenOnly() && other->reading) ? other.get() : source;
        }

        if(source->reading)
        {
            const CoolingReading& r = *source->reading;
            screen["coolant"]  = r.coolant_celsius ? json(*r.coolant_celsius) : json();
            screen["pump_rpm"] = r.pump_rpm ? json(*r.pump_rpm) : json();
            screen["fan_rpm"]  = r.fan_rpm ? json(*r.fan_rpm) : json();
        }

        screens.push_back(screen);
    }

    return(json{
        { "cpu",     temperatures.cpu ? json(*temperatures.cpu) : json() },
        { "gpu",     temperatures.gpu ? json(*temperatures.gpu) : json() },
        { "cpu_load", temperatures.cpu_load ? json(*temperatures.cpu_load) : json() },
        { "gpu_load", temperatures.gpu_load ? json(*temperatures.gpu_load) : json() },
        { "screens", screens },
    }.dump());
}

void CoolerHub::PlayerFrame(const std::string& key, Frame frame)
{
    std::lock_guard<std::mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr || !frame.Valid() || !cooler->PlaysLive())
    {
        return;
    }

    cooler->pending = std::move(frame);
}

/*---------------------------------------------------------*\
| Fan Control                                               |
\*---------------------------------------------------------*/
std::vector<TrapShackFanChannel> CoolerHub::FanChannels()
{
    std::lock_guard<std::mutex> lock(mutex);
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
            pump.own_switch  = true;
            pump.liquid_celsius = cooler.Coolant();
            channels.push_back(pump);
        }

        for(unsigned int channel = 0; channel < spec.fan_channels; channel++)
        {
            TrapShackFanChannel fan;
            fan.id          = cooler.candidate.key + ":fan" + (channel == 0 ? std::string() : std::to_string(channel + 1));
            fan.name        = "VRM Fan" + (spec.fan_channels > 1 ? " " + std::to_string(channel + 1) : std::string());
            fan.hardware    = cooler.model.name;
            fan.rpm         = (channel == 0 && cooler.reading && cooler.reading->fan_rpm) ? *cooler.reading->fan_rpm : -1;
            fan.percent     = (channel == 0 && cooler.reading && cooler.reading->fan_percent) ? (int)*cooler.reading->fan_percent : -1;
            fan.min_percent = spec.fan_floor_percent;
            fan.vrm         = true;
            fan.own_switch  = true;
            fan.liquid_celsius = cooler.Coolant();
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

    std::lock_guard<std::mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr || !cooler->control)
    {
        return;
    }

    if(!pump && channel >= cooler->fans.size())
    {
        return;
    }

    if((pump ? cooler->cooling.SetPump(percent) : cooler->cooling.SetFan(channel, percent)) == Status::Refused)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Setting one takes the whole cooler over, so the ones  |
    | nobody drives follow the coolant from here on         |
    \*-----------------------------------------------------*/
    if(!cooler->Held())
    {
        cooler->SetChannels(Channel::HandedBack);
    }

    (pump ? cooler->pump : cooler->fans[channel]) = Channel::Driven;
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

    std::lock_guard<std::mutex> lock(mutex);
    Cooler*                               cooler = Find(key);

    if(cooler == nullptr)
    {
        return;
    }

    if(pump && cooler->pump == Channel::Driven)
    {
        cooler->pump = Channel::HandedBack;
        cooler->cooling.HandBackPump(cooler->Coolant());
    }
    else if(!pump && channel < cooler->fans.size() && cooler->fans[channel] == Channel::Driven)
    {
        cooler->fans[channel] = Channel::HandedBack;
        cooler->cooling.HandBackFan(channel, cooler->Coolant());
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

std::string EncodeBase64(const std::vector<uint8_t>& data)
{
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);

    for(size_t i = 0; i < data.size(); i += 3)
    {
        const size_t have  = data.size() - i;
        unsigned int group = (unsigned int)data[i] << 16;
        group |= (have > 1) ? (unsigned int)data[i + 1] << 8 : 0u;
        group |= (have > 2) ? (unsigned int)data[i + 2] : 0u;

        out.push_back(ALPHABET[(group >> 18) & 63]);
        out.push_back(ALPHABET[(group >> 12) & 63]);
        out.push_back((have > 1) ? ALPHABET[(group >> 6) & 63] : '=');
        out.push_back((have > 2) ? ALPHABET[group & 63] : '=');
    }
    return(out);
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
