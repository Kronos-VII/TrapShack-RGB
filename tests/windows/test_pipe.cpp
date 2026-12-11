// TrapShack's local pipes: whatever the other end does, nobody waits forever.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "TrapShackPipe.h"

#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{

// Everyone may connect: the tests do not run as SYSTEM
const wchar_t* const ACCESS = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;IU)(A;;GA;;;OW)";
int                  failures = 0;

void Check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += ok ? 0 : 1;
}

// A server that echoes, on a pipe of its own
struct Echo
{
    std::wstring name = L"\\\\.\\pipe\\TrapShackTest-" + std::to_wstring(GetCurrentProcessId());
    HANDLE       stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    std::thread  thread;

    Echo()
    {
        thread = std::thread([this]
        {
            TrapShackPipe::Serve({ name.c_str(), ACCESS, 1024 * 1024, [](const std::string& request) -> std::string
            {
                if(request == "throw")
                {
                    throw std::runtime_error("on purpose");
                }
                return "got " + request;
            } }, stop);
        });

        for(int i = 0; i < 100 && Ask("ready?").empty(); i++)
        {
            Sleep(20);
        }
    }

    ~Echo()
    {
        Stop();
        CloseHandle(stop);
    }

    void Stop()
    {
        SetEvent(stop);
        if(thread.joinable())
        {
            thread.join();
        }
    }

    std::string Ask(const std::string& text, unsigned int timeout_ms = 1000) { return TrapShackPipe::Transact(name.c_str(), text, timeout_ms); }

    HANDLE Connect()
    {
        WaitNamedPipeW(name.c_str(), 1000);
        return CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    }
};

} // namespace

int main()
{
    {
        Echo echo;
        Check(echo.Ask("hello") == "got hello", "a request is answered");

        const std::string big(500 * 1024, 'x');
        Check(echo.Ask(big, 3000) == "got " + big, "a long request and reply arrive whole");
        Check(echo.Ask(std::string(2 * 1024 * 1024, 'x')).empty(), "a request that is too long is refused");
        Check(echo.Ask("hello", 5000) == "got hello", "and the next one is answered");

        Check(!echo.Ask("throw").empty(), "a request that blows up gets an answer");
        Check(echo.Ask("hello") == "got hello", "and the next one is answered too");

        // Connects and never says a word
        HANDLE silent = echo.Connect();
        Check(silent != INVALID_HANDLE_VALUE, "a silent program connects");
        Check(echo.Ask("hello", 500).empty(), "while it holds the line, others give up in time");
        Check(echo.Ask("hello", 5000) == "got hello", "and are answered once it is cut off");
        CloseHandle(silent);

        // Connects, stays, and the service wants to stop
        silent = echo.Connect();
        const ULONGLONG before = GetTickCount64();
        echo.Stop();
        Check(GetTickCount64() - before < 1000, "stopping does not wait for a silent program");
        CloseHandle(silent);
    }

    Check(TrapShackPipe::Transact(L"\\\\.\\pipe\\TrapShackNobody", "hello", 500).empty(), "nobody there: no answer");

    std::printf("%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
