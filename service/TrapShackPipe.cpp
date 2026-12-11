/*---------------------------------------------------------*\
| TrapShackPipe.cpp                                         |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackPipe.h"
#include "LogManager.h"

#include <sddl.h>

#include <exception>
#include <vector>

namespace TrapShackPipe
{

namespace
{
    const DWORD             EXCHANGE_MS     = 2000;     /* to send a request, and again to take the reply */
    const DWORD             RETRY_MS        = 500;
    const DWORD             BUFFER_BYTES    = 64 * 1024;
    const size_t            LONGEST_REPLY   = 16u * 1024u * 1024u;
    const char* const       FAILED          = "{\"ok\":false,\"error\":\"bad request\"}";

    /*-----------------------------------------------------*\
    | Reads and writes on one pipe, each given up on after  |
    | its time, or as soon as stop is set                   |
    \*-----------------------------------------------------*/
    class Pipe
    {
    public:
        Pipe(HANDLE new_handle, HANDLE new_stop) : handle(new_handle), stop(new_stop), event(CreateEventW(NULL, TRUE, FALSE, NULL))
        {
        }

        ~Pipe()
        {
            CloseHandle(handle);
            CloseHandle(event);
        }

        Pipe(const Pipe&)            = delete;
        Pipe& operator=(const Pipe&) = delete;

        bool Connect()
        {
            OVERLAPPED overlapped = Fresh();
            BOOL       done       = ConnectNamedPipe(handle, &overlapped);

            return((!done && GetLastError() == ERROR_PIPE_CONNECTED) || Finish(overlapped, done, INFINITE) == ERROR_SUCCESS);
        }

        void Disconnect()
        {
            DisconnectNamedPipe(handle);
        }

        bool Write(const std::string& text, DWORD timeout_ms)
        {
            OVERLAPPED overlapped = Fresh();
            BOOL       done       = WriteFile(handle, text.data(), (DWORD)text.size(), NULL, &overlapped);

            return(Finish(overlapped, done, timeout_ms) == ERROR_SUCCESS);
        }

        /*-------------------------------------------------*\
        | One whole message                                 |
        \*-------------------------------------------------*/
        bool Read(std::string& text, size_t longest, DWORD timeout_ms)
        {
            std::vector<char> buffer(BUFFER_BYTES);
            ULONGLONG         deadline = GetTickCount64() + timeout_ms;

            while(true)
            {
                ULONGLONG   now        = GetTickCount64();
                OVERLAPPED  overlapped = Fresh();
                BOOL        done       = ReadFile(handle, buffer.data(), BUFFER_BYTES, NULL, &overlapped);
                DWORD       error      = Finish(overlapped, done, (now < deadline) ? (DWORD)(deadline - now) : 0);

                if(error != ERROR_SUCCESS && error != ERROR_MORE_DATA)
                {
                    return(false);
                }

                text.append(buffer.data(), moved);

                if(text.size() > longest)
                {
                    return(false);
                }
                if(error == ERROR_SUCCESS)
                {
                    return(true);
                }
            }
        }

    private:
        OVERLAPPED Fresh()
        {
            OVERLAPPED overlapped = {};
            overlapped.hEvent = event;
            ResetEvent(event);
            return(overlapped);
        }

        DWORD Finish(OVERLAPPED& overlapped, BOOL done, DWORD timeout_ms)
        {
            DWORD error = done ? ERROR_SUCCESS : GetLastError();

            moved = 0;

            if(error == ERROR_IO_PENDING)
            {
                HANDLE waits[2] = { event, stop };

                if(WaitForMultipleObjects((stop != NULL) ? 2 : 1, waits, FALSE, timeout_ms) != WAIT_OBJECT_0)
                {
                    CancelIoEx(handle, &overlapped);
                }
            }
            else if(error != ERROR_SUCCESS && error != ERROR_MORE_DATA)
            {
                return(error);
            }

            /* Cancelled or not, the memory above is in use until this returns */
            return(GetOverlappedResult(handle, &overlapped, &moved, TRUE) ? ERROR_SUCCESS : GetLastError());
        }

        HANDLE  handle;
        HANDLE  stop;
        HANDLE  event;
        DWORD   moved = 0;
    };

    std::string Handle(const Server& server, const std::string& request)
    {
        /* The service must outlive anything a program can send it */
        try
        {
            return(server.handle(request));
        }
        catch(const std::exception& e)
        {
            LOG_WARNING("[TrapShack] A request could not be handled: %s", e.what());
            return(FAILED);
        }
    }
}

void Serve(const Server& server, HANDLE stop)
{
    SECURITY_ATTRIBUTES  attributes = { sizeof(attributes), NULL, FALSE };

    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(server.access, SDDL_REVISION_1, &attributes.lpSecurityDescriptor, NULL))
    {
        LOG_ERROR("[TrapShack] A pipe's security could not be set up (error %lu), not starting it", GetLastError());
        return;
    }

    while(WaitForSingleObject(stop, 0) != WAIT_OBJECT_0)
    {
        /* First instance: another program can't have taken the name before us */
        HANDLE handle = CreateNamedPipeW(server.name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                         PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                         1, BUFFER_BYTES, BUFFER_BYTES, 0, &attributes);

        if(handle == INVALID_HANDLE_VALUE)
        {
            WaitForSingleObject(stop, RETRY_MS);
            continue;
        }

        Pipe pipe(handle, stop);

        while(pipe.Connect())
        {
            std::string request;

            if(pipe.Read(request, server.longest_request, EXCHANGE_MS) && pipe.Write(Handle(server, request), EXCHANGE_MS))
            {
                /* Disconnecting throws away a reply not read yet, so wait for the caller to hang up */
                std::string nothing;
                pipe.Read(nothing, 0, EXCHANGE_MS);
            }

            pipe.Disconnect();
        }
    }

    LocalFree(attributes.lpSecurityDescriptor);
}

std::string Transact(const wchar_t* name, const std::string& request, unsigned int timeout_ms)
{
    /*-----------------------------------------------------*\
    | Ask only for what a request needs (no READ_CONTROL),  |
    | so a normal signed-in user can always connect, and    |
    | never let the other end act in the caller's name      |
    \*-----------------------------------------------------*/
    const DWORD     access   = FILE_READ_DATA | FILE_READ_ATTRIBUTES | FILE_WRITE_DATA | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;
    const DWORD     flags    = FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION;
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;

    HANDLE handle = CreateFileW(name, access, 0, NULL, OPEN_EXISTING, flags, NULL);

    while(handle == INVALID_HANDLE_VALUE)
    {
        ULONGLONG now = GetTickCount64();

        if(GetLastError() != ERROR_PIPE_BUSY || now >= deadline || !WaitNamedPipeW(name, (DWORD)(deadline - now)))
        {
            return(std::string());
        }
        handle = CreateFileW(name, access, 0, NULL, OPEN_EXISTING, flags, NULL);
    }

    Pipe  pipe(handle, NULL);
    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(handle, &mode, NULL, NULL);

    std::string reply;
    if(!pipe.Write(request, timeout_ms) || !pipe.Read(reply, LONGEST_REPLY, timeout_ms))
    {
        return(std::string());
    }
    return(reply);
}

}
