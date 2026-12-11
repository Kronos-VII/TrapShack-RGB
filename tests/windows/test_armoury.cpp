// Pausing Armoury Crate for real, with a service and a program that only share
// its names. Needs an administrator. Never runs where the real one is installed.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "ArmouryPrograms.h"

#include <cstdio>
#include <string>

namespace
{

const wchar_t* const SERVICE = L"ArmouryCrateService";
int                  failures = 0;

SERVICE_STATUS_HANDLE status_handle;
HANDLE                service_stop;

void Check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failures += ok ? 0 : 1;
}

/*-- The pretend service ------------------------------------*/
void Say(DWORD state)
{
    SERVICE_STATUS status = { SERVICE_WIN32_OWN_PROCESS, state, SERVICE_ACCEPT_STOP, 0, 0, 0, 0 };
    SetServiceStatus(status_handle, &status);
}

DWORD WINAPI Control(DWORD code, DWORD, LPVOID, LPVOID)
{
    if(code == SERVICE_CONTROL_STOP)
    {
        SetEvent(service_stop);
    }
    return NO_ERROR;
}

void WINAPI ServiceMain(DWORD, LPWSTR*)
{
    service_stop  = CreateEventW(NULL, TRUE, FALSE, NULL);
    status_handle = RegisterServiceCtrlHandlerExW(SERVICE, Control, NULL);
    Say(SERVICE_RUNNING);
    WaitForSingleObject(service_stop, INFINITE);
    Say(SERVICE_STOPPED);
}

/*-- The test ------------------------------------------------*/
DWORD State(SC_HANDLE service)
{
    SERVICE_STATUS status = {};
    QueryServiceStatus(service, &status);
    return status.dwCurrentState;
}

bool Becomes(SC_HANDLE service, DWORD state)
{
    for(int i = 0; i < 40 && State(service) != state; i++)
    {
        Sleep(250);
    }
    return State(service) == state;
}

DWORD StartType(SC_HANDLE service)
{
    BYTE  buffer[8192];
    DWORD needed = 0;
    QueryServiceConfigW(service, (QUERY_SERVICE_CONFIGW*)buffer, sizeof(buffer), &needed);
    return ((QUERY_SERVICE_CONFIGW*)buffer)->dwStartType;
}

void SetStartType(SC_HANDLE service, DWORD type)
{
    ChangeServiceConfigW(service, SERVICE_NO_CHANGE, type, SERVICE_NO_CHANGE, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
}

void Test(SC_HANDLE service, const std::wstring& self)
{
    // The program: this one under another name
    const std::wstring  program = self.substr(0, self.find_last_of(L'\\') + 1) + L"asus_framework.exe";
    STARTUPINFOW        startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    std::wstring        command = L"\"" + program + L"\" program";

    CopyFileW(self.c_str(), program.c_str(), FALSE);
    const bool started = CreateProcessW(program.c_str(), command.data(), NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process) != 0;
    StartServiceW(service, 0, NULL);
    Check(started && Becomes(service, SERVICE_RUNNING), "the pretend Armoury Crate runs");

    HANDLE               never = CreateEventW(NULL, TRUE, FALSE, NULL);
    aio::ArmouryPrograms armoury(never);
    Check(armoury.Running(), "it is noticed");

    armoury.Stop();
    Check(State(service) == SERVICE_STOPPED, "its service is stopped");
    Check(WaitForSingleObject(process.hProcess, 5000) == WAIT_OBJECT_0, "its program is closed");
    Check(StartType(service) == SERVICE_AUTO_START, "its service still starts with Windows");
    Check(!armoury.Running(), "it no longer runs");

    armoury.Start();
    Check(Becomes(service, SERVICE_RUNNING), "its service is started again");

    armoury.Stop();
    SetStartType(service, SERVICE_DISABLED);
    armoury.Start();
    Check(State(service) == SERVICE_STOPPED && StartType(service) == SERVICE_DISABLED, "one the user disabled stays that way");

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CloseHandle(never);
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    const std::wstring how = argc > 1 ? argv[1] : L"";

    if(how == L"service")
    {
        wchar_t             name[]  = L"ArmouryCrateService";
        SERVICE_TABLE_ENTRYW table[] = { { name, ServiceMain }, { NULL, NULL } };
        return StartServiceCtrlDispatcherW(table) ? 0 : 1;
    }
    if(how == L"program")
    {
        Sleep(120000);
        return 0;
    }

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);

    // Fails when there is a real one: that one is never touched
    const std::wstring command = L"\"" + std::wstring(self) + L"\" service";
    SC_HANDLE          manager = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT | SC_MANAGER_CREATE_SERVICE);
    SC_HANDLE          service = manager == NULL ? NULL
                               : CreateServiceW(manager, SERVICE, SERVICE, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START,
                                                SERVICE_ERROR_NORMAL, command.c_str(), NULL, NULL, NULL, NULL, NULL);
    if(service == NULL)
    {
        std::printf("FAIL could not make a pretend Armoury Crate (error %lu)\n", GetLastError());
        return 1;
    }

    Test(service, self);

    DeleteService(service);
    CloseServiceHandle(service);
    CloseServiceHandle(manager);
    return failures == 0 ? 0 : 1;
}
