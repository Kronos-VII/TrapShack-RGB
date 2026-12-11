// The real screen player, started the way the service does. Has to run as
// SYSTEM, as the service does (see run_tests.ps1).
//
//   test_player.exe <TrapShack RGB.exe> <a .gif file>
//
// SPDX-License-Identifier: GPL-2.0-or-later
#include "TrapShackPlayerProcess.h"

#include <sddl.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <tlhelp32.h>

namespace
{

int failures = 0;

void Check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += ok ? 0 : 1;
}

// The account the one child of this process runs under
std::wstring ChildAccount()
{
    std::wstring   account;
    PROCESSENTRY32 entry    = {};
    HANDLE         snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    entry.dwSize = sizeof(entry);

    for(BOOL more = Process32First(snapshot, &entry); more; more = Process32Next(snapshot, &entry))
    {
        if(entry.th32ParentProcessID != GetCurrentProcessId())
        {
            continue;
        }

        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
        HANDLE token   = NULL;
        BYTE   buffer[256];
        DWORD  size    = 0;
        LPWSTR text    = NULL;

        if(OpenProcessToken(process, TOKEN_QUERY, &token) && GetTokenInformation(token, TokenUser, buffer, sizeof(buffer), &size)
        && ConvertSidToStringSidW(((TOKEN_USER*)buffer)->User.Sid, &text))
        {
            account = text;
            LocalFree(text);
        }
        CloseHandle(token);
        CloseHandle(process);
    }

    CloseHandle(snapshot);
    return account;
}

std::string Escaped(const wchar_t* path)
{
    std::string out;
    for(; *path != L'\0'; path++)
    {
        out += (*path == L'\\') ? std::string("\\\\") : std::string(1, (char)*path);
    }
    return out;
}

bool WaitFor(const std::atomic<int>& frames, int wanted, TrapShackPlayerProcess& player, const std::string& script)
{
    for(int i = 0; i < 30 && frames < wanted && !player.Ended(); i++)
    {
        player.Send(script);
        Sleep(1000);
    }
    return frames >= wanted;
}

} // namespace

int wmain(int argc, wchar_t* argv[])
{
    if(argc != 3)
    {
        return 2;
    }

    std::atomic<int>       faces(0), gifs(0);
    TrapShackPlayerProcess player([&](const std::string& key, aio::Frame frame)
    {
        if(frame.width == 320 && frame.height == 240)
        {
            (key == "face" ? faces : gifs)++;
        }
    });

    std::string reason;
    const bool  started = player.Start(argv[1], reason);
    Check(started, "the player starts");
    std::printf("%s\n", reason.c_str());

    if(started)
    {
        const std::string head = "{\"cpu\":50,\"gpu\":40,\"screens\":[{\"width\":320,\"height\":240,\"round\":false,\"accent\":\"#c8102e\",\"fit\":\"cover\",\"gif_version\":1,";

        Check(WaitFor(faces, 1, player, head + "\"key\":\"face\",\"kind\":\"face\",\"face\":\"temps\"}]}\n"), "it draws a live face");
        Check(ChildAccount() == L"S-1-5-19", "it runs as LOCAL SERVICE");
        Check(WaitFor(gifs, 3, player, head + "\"key\":\"gif\",\"kind\":\"gif\",\"face\":\"temps\",\"gif\":\"" + Escaped(argv[2]) + "\"}]}\n"), "it plays a GIF");

        player.Stop();
        Check(!player.Started(), "it stops");
    }

    std::printf("%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
