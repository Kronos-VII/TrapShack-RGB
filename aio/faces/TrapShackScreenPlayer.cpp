/*---------------------------------------------------------*\
| TrapShackScreenPlayer.cpp                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackScreenPlayer.h"
#include "TrapShackScreenFaces.h"
#include "TrapShackPlayerProcess.h"
#include "aio/clip.h"
#include "aio/pacer.h"

#include <QBuffer>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace TrapShackScreenPlayer
{

namespace
{
    using Clock = std::chrono::steady_clock;

    const std::chrono::milliseconds FACE_EVERY(1000);
    const size_t                    GIF_CACHE_BYTES = 24u * 1024u * 1024u;

    /*-----------------------------------------------------*\
    | What the service last asked for                       |
    \*-----------------------------------------------------*/
    std::mutex          script_mutex;
    QByteArray          script;
    std::atomic<bool>   input_closed(false);
    HANDLE              news = NULL;        /* a new script, or the service went away */

    void ReadInput()
    {
        HANDLE     input = GetStdHandle(STD_INPUT_HANDLE);
        QByteArray pending;
        char       buffer[4096];
        DWORD      got = 0;

        while(ReadFile(input, buffer, sizeof(buffer), &got, NULL) && got > 0)
        {
            pending.append(buffer, (int)got);

            int end;
            while((end = pending.indexOf('\n')) >= 0)
            {
                std::lock_guard<std::mutex> lock(script_mutex);
                script = pending.left(end);
                pending.remove(0, end + 1);
                SetEvent(news);
            }
        }

        input_closed = true;
        SetEvent(news);
    }

    /*-----------------------------------------------------*\
    | Sleeps until the next frame is due, to the millisecond|
    | where Windows can (10 1803 and later); a plain sleep  |
    | is up to 16 ms late, which shows in a GIF             |
    \*-----------------------------------------------------*/
    class Alarm
    {
    public:
        Alarm() : timer(CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS))
        {
            if(timer == NULL)
            {
                timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
            }
        }
        ~Alarm() { CloseHandle(timer); }

        Alarm(const Alarm&)            = delete;
        Alarm& operator=(const Alarm&) = delete;

        void WaitUntil(Clock::time_point due)
        {
            LARGE_INTEGER in;
            in.QuadPart = -std::max<LONGLONG>(1, std::chrono::duration_cast<std::chrono::microseconds>(due - Clock::now()).count() * 10);

            HANDLE wakes[2] = { news, timer };
            SetWaitableTimer(timer, &in, 0, NULL, NULL, FALSE);
            WaitForMultipleObjects(2, wakes, FALSE, INFINITE);
        }

    private:
        HANDLE timer;
    };

    bool Write(const void* data, size_t size)
    {
        DWORD wrote = 0;
        return(WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), data, (DWORD)size, &wrote, NULL) && wrote == (DWORD)size);
    }

    bool Send(const QString& key, const aio::Frame& frame)
    {
        QByteArray name = key.toUtf8();
        QByteArray out;
        uint16_t   numbers[3] = { (uint16_t)name.size(), frame.width, frame.height };

        out.append(TrapShackPlayerProcess::MAGIC, 4);
        out.append((const char*)&numbers[0], 2);
        out.append(name);
        out.append((const char*)&numbers[1], 4);

        return(Write(out.constData(), (size_t)out.size()) && Write(frame.rgba.data(), frame.rgba.size()));
    }

    /*-----------------------------------------------------*\
    | One screen's playback                                 |
    \*-----------------------------------------------------*/
    struct Screen
    {
        QJsonObject                     settings;
        aio::ScreenSpec                 spec;
        aio::Fit                        fit = aio::Fit::Cover;

        /* Face */
        TrapShackScreenFaces::Values    shown;
        TrapShackScreenFaces::Past      past;
        bool                            drawn = false;
        Clock::time_point               next_face;
        QImage                          widgets;    /* a layout, to go over each frame of what plays behind it */

        /* GIF: frames fitted once and kept while they fit the budget, else decoded as they play */
        std::unique_ptr<QBuffer>        file;       /* read whole, so the service can replace the file meanwhile */
        std::unique_ptr<QImageReader>   reader;
        std::vector<std::pair<aio::Frame, int>> cache;
        size_t                          cache_bytes = 0;
        bool                            cache_complete = false;
        bool                            cache_full = false;
        size_t                          cache_at = 0;
        aio::Frame                      decoded;    /* the one just read, when it did not come from there */
        unsigned int                    frames_this_pass = 0;

        /* Or an animation the app made ready for this screen: small enough to read as it plays */
        std::vector<uint8_t>            clip;
        std::vector<aio::ClipFrame>     clip_frames;
        size_t                          clip_at = 0;

        aio::FramePacer                 pacer;
        Clock::time_point               retry_gif;

        bool Custom() const { return(settings.value("kind").toString() == "face" && settings.value("face").toString() == "custom"); }

        /* The file that plays, if any: the GIF, or what is behind a layout */
        QString File() const { return(settings.value("kind").toString() == "gif" ? settings.value("gif").toString() : Custom() ? settings.value("behind").toString() : QString()); }

        /* One picture behind a layout, once loaded: only drawn again with new readings */
        bool Still() const { return(Custom() && cache_complete && cache.size() == 1); }

        Clock::time_point Due(Clock::time_point now) const
        {
            return(File().isEmpty() || Still() ? next_face : std::max(pacer.Next(now), retry_gif));
        }
    };

    /* The next frame, which stays the screen's; none if the file does not play */
    const aio::Frame* NextGifFrame(Screen& screen, int& delay)
    {
        if(screen.cache_complete)
        {
            const std::pair<aio::Frame, int>& cached = screen.cache[screen.cache_at++ % screen.cache.size()];
            delay = cached.second;
            return(&cached.first);
        }

        if(!screen.clip_frames.empty())
        {
            const aio::ClipFrame&           next   = screen.clip_frames[screen.clip_at++ % screen.clip_frames.size()];
            const QImage                    image  = QImage::fromData(screen.clip.data() + next.at, (int)next.size, "JPG");
            std::optional<aio::Frame>       fitted = image.isNull() ? std::nullopt : aio::FitToScreen(TrapShackScreenFaces::ToFrame(image), screen.spec, screen.fit);
            if(!fitted)
            {
                return(nullptr);
            }
            screen.decoded = std::move(*fitted);
            delay          = (int)next.delay.count();
            return(&screen.decoded);
        }

        if(!screen.reader)
        {
            if(!screen.file)
            {
                QFile gif(screen.File());
                if(!gif.open(QIODevice::ReadOnly))
                {
                    return(nullptr);
                }
                const QByteArray data = gif.readAll();
                screen.clip.assign(data.begin(), data.end());
                screen.clip_frames = aio::ReadClip(screen.clip);
                if(!screen.clip_frames.empty())
                {
                    return(NextGifFrame(screen, delay));
                }
                std::vector<uint8_t>().swap(screen.clip);
                screen.file = std::make_unique<QBuffer>();
                screen.file->setData(data);
            }

            screen.file->close();
            screen.file->open(QIODevice::ReadOnly);
            screen.reader = std::make_unique<QImageReader>(screen.file.get());
            screen.frames_this_pass = 0;
        }

        QImage image = screen.reader->canRead() ? screen.reader->read() : QImage();

        if(image.isNull())
        {
            bool played = screen.frames_this_pass > 0;
            screen.reader.reset();

            if(!played)
            {
                return(nullptr);    /* unreadable: tried again later */
            }
            if(!screen.cache_full)
            {
                screen.cache_complete = true;       /* the whole GIF fits: play it from memory from now on */
                screen.file.reset();
            }
            return(NextGifFrame(screen, delay));
        }

        std::optional<aio::Frame> fitted = aio::FitToScreen(TrapShackScreenFaces::ToFrame(image), screen.spec, screen.fit);
        if(!fitted)
        {
            return(nullptr);
        }

        screen.frames_this_pass++;
        delay = screen.reader->nextImageDelay();
        screen.decoded = std::move(*fitted);

        if(!screen.cache_full)
        {
            screen.cache_bytes += screen.decoded.rgba.size();
            screen.cache_full   = screen.cache_bytes > GIF_CACHE_BYTES;
            if(screen.cache_full)
            {
                std::vector<std::pair<aio::Frame, int>>().swap(screen.cache);
            }
            else
            {
                screen.cache.emplace_back(screen.decoded, delay);
            }
        }
        return(&screen.decoded);
    }

    /* Draws the face again if it is due and reads differently now. Over: a layout without its backdrop */
    bool NewFace(Screen& screen, const TrapShackScreenFaces::Values& values, Clock::time_point now, QImage& image, bool over)
    {
        if(now < screen.next_face)
        {
            return(false);
        }
        screen.next_face = now + FACE_EVERY;

        const bool moved = screen.past.Add(values) && screen.Custom() && TrapShackScreenFaces::HasGraph(screen.settings.value("layout").toObject());
        if(screen.drawn && !moved && values == screen.shown)
        {
            return(false);
        }
        screen.shown = values;
        screen.drawn = true;

        const QSize  size(screen.spec.width, screen.spec.height);
        const bool   round = screen.spec.shape == aio::ScreenShape::Circle;
        const QColor accent(screen.settings.value("accent").toString());

        image = screen.Custom() ? TrapShackScreenFaces::RenderLayout(screen.settings.value("layout").toObject(), size, round, accent, values, over)
                                : TrapShackScreenFaces::Render(screen.settings.value("face").toString(), size, round, accent, values);
        return(true);
    }

    aio::Frame WithWidgets(const aio::Frame& behind, const QImage& widgets)
    {
        aio::Frame frame = behind;
        QImage     image(frame.rgba.data(), frame.width, frame.height, frame.width * 4, QImage::Format_RGBA8888);
        QPainter(&image).drawImage(0, 0, widgets);
        return(frame);
    }

    bool Play(Screen& screen, const QString& key, const TrapShackScreenFaces::Values& values, Clock::time_point now)
    {
        if(screen.Still())
        {
            return(!NewFace(screen, values, now, screen.widgets, true) || Send(key, WithWidgets(screen.cache.front().first, screen.widgets)));
        }

        if(!screen.File().isEmpty())
        {
            if(now < screen.retry_gif || !screen.pacer.Due(now))
            {
                return(true);
            }

            int               delay = 0;
            const aio::Frame* frame = NextGifFrame(screen, delay);
            if(frame == nullptr)
            {
                screen.retry_gif = now + std::chrono::seconds(1);

                /* Nothing to play behind a layout: the layout still shows */
                QImage image;
                return(!screen.Custom() || !NewFace(screen, values, now, image, false) || Send(key, TrapShackScreenFaces::ToFrame(image)));
            }

            if(!screen.pacer.Take(std::chrono::milliseconds(delay), now))
            {
                return(true);
            }
            if(screen.Custom())
            {
                NewFace(screen, values, now, screen.widgets, true);
                return(Send(key, WithWidgets(*frame, screen.widgets)));
            }
            return(Send(key, *frame));
        }

        QImage image;
        return(!NewFace(screen, values, now, image, false) || Send(key, TrapShackScreenFaces::ToFrame(image)));
    }
}

int Run(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    news = CreateEventW(NULL, FALSE, FALSE, NULL);
    Alarm alarm;

    std::thread reader(ReadInput);
    reader.detach();

    std::map<QString, Screen>   screens;
    QByteArray                  applied;
    double                      cpu = -1.0, gpu = -1.0, cpu_load = -1.0, gpu_load = -1.0;

    while(!input_closed)
    {
        Clock::time_point now = Clock::now();

        /* What to draw changed */
        QByteArray latest;
        {
            std::lock_guard<std::mutex> lock(script_mutex);
            latest = script;
        }

        if(latest != applied)
        {
            applied = latest;
            const QJsonObject         wanted = QJsonDocument::fromJson(latest).object();
            std::map<QString, Screen> kept;

            cpu = wanted.value("cpu").toDouble(-1.0);
            gpu = wanted.value("gpu").toDouble(-1.0);
            cpu_load = wanted.value("cpu_load").toDouble(-1.0);
            gpu_load = wanted.value("gpu_load").toDouble(-1.0);

            for(const QJsonValue& entry : wanted.value("screens").toArray())
            {
                QJsonObject settings = entry.toObject();
                QString     key      = settings.value("key").toString();
                Screen&     screen   = kept[key];

                std::map<QString, Screen>::iterator old = screens.find(key);
                bool same_look = old != screens.end()
                              && old->second.settings.value("kind") == settings.value("kind") && old->second.settings.value("face") == settings.value("face")
                              && old->second.settings.value("accent") == settings.value("accent") && old->second.settings.value("fit") == settings.value("fit")
                              && old->second.settings.value("gif_version") == settings.value("gif_version")
                              && old->second.settings.value("behind") == settings.value("behind") && old->second.settings.value("behind_version") == settings.value("behind_version")
                              && old->second.settings.value("width") == settings.value("width") && old->second.settings.value("height") == settings.value("height");
                if(same_look)
                {
                    screen       = std::move(old->second);
                    screen.drawn = screen.drawn && screen.settings.value("layout") == settings.value("layout");
                    if(!screen.drawn)
                    {
                        screen.next_face = now;     /* a widget moved: shown straight away */
                    }
                }

                screen.settings               = settings;
                screen.spec.width             = (uint16_t)settings.value("width").toInt();
                screen.spec.height            = (uint16_t)settings.value("height").toInt();
                screen.spec.shape             = settings.value("round").toBool() ? aio::ScreenShape::Circle : aio::ScreenShape::Rectangle;
                screen.fit                    = settings.value("fit").toString() == "contain" ? aio::Fit::Contain : aio::Fit::Cover;
            }

            screens = std::move(kept);
        }

        for(std::pair<const QString, Screen>& entry : screens)
        {
            const QJsonObject&           settings = entry.second.settings;
            TrapShackScreenFaces::Values values;

            values.cpu      = cpu;
            values.gpu      = gpu;
            values.cpu_load = cpu_load;
            values.gpu_load = gpu_load;
            values.coolant  = settings.value("coolant").isDouble() ? settings.value("coolant").toDouble() : -1.0;
            values.pump_rpm = settings.value("pump_rpm").isDouble() ? settings.value("pump_rpm").toInt() : -1;
            values.fan_rpm  = settings.value("fan_rpm").isDouble() ? settings.value("fan_rpm").toInt() : -1;
            values.now      = QDateTime::currentDateTime();
            values.fahrenheit = settings.value("fahrenheit").toBool();
            values.clock12    = settings.value("clock12").toBool();
            values.back       = settings.value("back").toString();
            values.past       = &entry.second.past;

            if(!Play(entry.second, entry.first, values, now))
            {
                return(0);      /* the service went away */
            }
        }

        /* Nothing to do until the next frame is due, or the service says something new */
        Clock::time_point next = now + FACE_EVERY;
        for(const std::pair<const QString, Screen>& entry : screens)
        {
            next = std::min(next, entry.second.Due(now));
        }
        alarm.WaitUntil(next);
    }

    return(0);
}

}
