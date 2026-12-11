/*---------------------------------------------------------*\
| TrapShackPlayerProcess.h                                  |
|                                                           |
|   Runs the screen player (--screen-player) as a separate  |
|   program. It decodes GIFs people found on the internet,  |
|   so it gets no more rights than it needs: Windows' own   |
|   LOCAL SERVICE account with its privileges removed, only |
|   its two pipe ends, and a job that ends with the         |
|   service.                                                |
|                                                           |
|   One thread starts, feeds and stops it; frames arrive on |
|   a thread of its own.                                    |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <functional>
#include <string>
#include <thread>

#include "aio/frame.h"

class TrapShackPlayerProcess
{
public:
    /*-----------------------------------------------------*\
    | Frames from the player: this, then the key's length   |
    | (2 bytes), the key, width and height (2 bytes each,   |
    | little endian) and width * height RGBA bytes          |
    \*-----------------------------------------------------*/
    static constexpr char MAGIC[4] = { 'T', 'S', 'F', '1' };

    using FrameHandler = std::function<void(const std::string& key, aio::Frame frame)>;

    explicit TrapShackPlayerProcess(FrameHandler on_frame);
    ~TrapShackPlayerProcess();

    TrapShackPlayerProcess(const TrapShackPlayerProcess&)            = delete;
    TrapShackPlayerProcess& operator=(const TrapShackPlayerProcess&) = delete;

    bool    Start(const std::wstring& program, std::string& reason);    /* why not goes in reason */
    bool    Started() const { return(process != NULL); }
    bool    Ended() const;                          /* started, then stopped by itself */
    bool    Send(const std::string& line);          /* false when it stopped listening */
    void    Stop();

private:
    bool    Launch(const std::wstring& program, HANDLE child_in, HANDLE child_out, std::string& reason);
    void    ReadFrames();

    FrameHandler    on_frame;
    HANDLE          process     = NULL;
    HANDLE          job         = NULL;
    HANDLE          to_player   = NULL;
    HANDLE          from_player = NULL;
    std::thread     reader;
};
