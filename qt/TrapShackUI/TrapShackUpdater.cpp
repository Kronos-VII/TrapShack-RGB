/*---------------------------------------------------------*\
| TrapShackUpdater.cpp                                      |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackUpdater.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <algorithm>
#include <string>
#include <vector>
#include "nlohmann/json.hpp"

/*---------------------------------------------------------*\
| Written by "6 - Build on this PC.bat" for every build     |
\*---------------------------------------------------------*/
#if defined(__has_include)
#if __has_include("TrapShackVersion.h")
#include "TrapShackVersion.h"
#endif
#endif

#ifndef TRAPSHACK_VERSION
#define TRAPSHACK_VERSION "0"
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#endif

using json = nlohmann::json;

namespace TrapShackUpdater
{

QString CurrentVersion()
{
    return(QString(TRAPSHACK_VERSION));
}

bool IsNewer(const QString& a, const QString& b)
{
    auto parts = [](QString text)
    {
        text = text.trimmed();
        if(text.startsWith('v') || text.startsWith('V')) text = text.mid(1);

        std::vector<long long> numbers;
        for(const QString& piece : text.split('.'))
        {
            bool ok = false;
            long long value = piece.toLongLong(&ok);
            numbers.push_back(ok ? value : 0);
        }
        return(numbers);
    };

    std::vector<long long> x = parts(a);
    std::vector<long long> y = parts(b);
    size_t count = std::max(x.size(), y.size());

    for(size_t i = 0; i < count; i++)
    {
        long long xv = (i < x.size()) ? x[i] : 0;
        long long yv = (i < y.size()) ? y[i] : 0;
        if(xv != yv) return(xv > yv);
    }

    return(false);
}

bool Matches(const QString& path, const QString& digest)
{
    static const QString KIND = "sha256:";

    QFile              file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);

    return(digest.startsWith(KIND) && file.open(QIODevice::ReadOnly) && hash.addData(&file)
        && hash.result().toHex() == digest.mid(KIND.size()).toLower().toLatin1());
}

#ifdef _WIN32

static const wchar_t* API_HOST   = L"api.github.com";
static const wchar_t* API_PATH   = L"/repos/Kronos-VII/TrapShack-RGB/releases/latest";
static const wchar_t* USER_AGENT = L"TrapShackRGB-Updater";

/*---------------------------------------------------------*\
| One HTTPS GET. Redirects (GitHub sends downloads to its   |
| file servers) are followed by WinHTTP. With a sink, the   |
| body goes there in pieces; otherwise it is returned.      |
\*---------------------------------------------------------*/
static bool HttpGet(const std::wstring& url, std::string* body, std::function<bool(const char*, DWORD, qint64)> sink, QString& error)
{
    URL_COMPONENTS parts;
    ZeroMemory(&parts, sizeof(parts));
    parts.dwStructSize      = sizeof(parts);
    parts.dwHostNameLength  = (DWORD)-1;
    parts.dwUrlPathLength   = (DWORD)-1;
    parts.dwExtraInfoLength = (DWORD)-1;

    if(!WinHttpCrackUrl(url.c_str(), 0, 0, &parts))
    {
        error = "Bad address";
        return(false);
    }

    std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if(parts.lpszExtraInfo) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);

    bool      ok      = false;
    HINTERNET session = WinHttpOpen(USER_AGENT, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET connect = session ? WinHttpConnect(session, host.c_str(), parts.nPort, 0) : NULL;
    HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", path.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                     (parts.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0) : NULL;

    if(session)
    {
        WinHttpSetTimeouts(session, 10000, 10000, 15000, 30000);
    }

    if(request)
    {
        const wchar_t* headers = L"Accept: application/vnd.github+json, application/octet-stream\r\n";

        if(WinHttpSendRequest(request, headers, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, NULL))
        {
            DWORD status = 0, size = sizeof(status);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);

            wchar_t length_text[32] = { 0 };
            DWORD   length_size     = sizeof(length_text);
            qint64  total           = -1;
            if(WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, length_text, &length_size, WINHTTP_NO_HEADER_INDEX))
            {
                total = _wtoi64(length_text);
            }

            if(status == 200)
            {
                ok = true;
                std::vector<char> buffer(64 * 1024);

                for(;;)
                {
                    DWORD read = 0;
                    if(!WinHttpReadData(request, buffer.data(), (DWORD)buffer.size(), &read))
                    {
                        ok    = false;
                        error = "The connection dropped";
                        break;
                    }
                    if(read == 0) break;

                    if(sink)
                    {
                        if(!sink(buffer.data(), read, total)) { ok = false; error = "Could not save the download"; break; }
                    }
                    else if(body)
                    {
                        body->append(buffer.data(), read);
                        if(body->size() > 4 * 1024 * 1024) { ok = false; error = "Reply too large"; break; }
                    }
                }
            }
            else if(status == 404)
            {
                error = "No update has been published yet";
            }
            else if(status == 403 || status == 429)
            {
                error = "GitHub is busy, try again later";
            }
            else
            {
                error = QString("GitHub answered %1").arg(status);
            }
        }
        else
        {
            error = "No internet connection";
        }
    }
    else
    {
        error = "No internet connection";
    }

    if(request) WinHttpCloseHandle(request);
    if(connect) WinHttpCloseHandle(connect);
    if(session) WinHttpCloseHandle(session);

    return(ok);
}

bool FetchLatest(Release& release, QString& error)
{
    std::string body;
    std::wstring url = std::wstring(L"https://") + API_HOST + API_PATH;

    if(!HttpGet(url, &body, nullptr, error))
    {
        return(false);
    }

    try
    {
        json reply = json::parse(body);

        release.version = QString::fromStdString(reply.value("tag_name", std::string()));
        if(release.version.startsWith('v') || release.version.startsWith('V')) release.version = release.version.mid(1);
        release.notes   = QString::fromStdString(reply.value("body", std::string()));

        if(reply.contains("assets") && reply["assets"].is_array())
        {
            for(const json& asset : reply["assets"])
            {
                QString name = QString::fromStdString(asset.value("name", std::string()));
                if(name.endsWith("-Setup.exe", Qt::CaseInsensitive))
                {
                    release.url  = QString::fromStdString(asset.value("browser_download_url", std::string()));
                    release.size = asset.value("size", (qint64)0);
                    if(asset.contains("digest") && asset["digest"].is_string()) release.digest = QString::fromStdString(asset["digest"].get<std::string>());
                    break;
                }
            }
        }
    }
    catch(...)
    {
        error = "Could not read GitHub's reply";
        return(false);
    }

    if(release.version.isEmpty() || release.url.isEmpty())
    {
        error = "The latest release has no installer attached";
        return(false);
    }

    /*-----------------------------------------------------*\
    | Only ever download from GitHub itself                 |
    \*-----------------------------------------------------*/
    if(!release.url.startsWith("https://github.com/Kronos-VII/TrapShack-RGB/releases/download/"))
    {
        error = "Unexpected download address";
        return(false);
    }

    return(true);
}

bool Download(const Release& release, const QString& path, std::function<void(int)> progress, QString& error)
{
    /* Installers of earlier updates are of no more use */
    const QFileInfo place(path);
    for(const QString& old : place.dir().entryList({ "TrapShack-RGB-Setup-*.exe" }, QDir::Files))
    {
        QFile::remove(place.dir().filePath(old));
    }

    QFile file(path);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        error = "Could not save the download";
        return(false);
    }

    qint64 written  = 0;
    int    reported = -1;

    bool ok = HttpGet(release.url.toStdWString(), nullptr, [&](const char* data, DWORD size, qint64 total)
    {
        if(file.write(data, size) != (qint64)size) return(false);
        written += size;

        qint64 expected = (release.size > 0) ? release.size : total;
        if(progress && expected > 0)
        {
            int percent = (int)(written * 100 / expected);
            if(percent != reported) { reported = percent; progress(percent); }
        }
        return(true);
    }, error);

    file.close();

    if(ok && release.size > 0 && written != release.size)
    {
        ok    = false;
        error = "The download was incomplete";
    }

    /* Damaged or changed on its way here: it never runs */
    if(ok && !release.digest.isEmpty() && !Matches(path, release.digest))
    {
        ok    = false;
        error = "The download isn't the file that was published";
    }

    if(!ok)
    {
        QFile::remove(path);
    }

    return(ok);
}

bool RunInstaller(const QString& path)
{
    /*-----------------------------------------------------*\
    | Silent: no wizard, just a progress bar. The installer |
    | closes the app and the service, updates, and opens   |
    | the new version when it is done.                      |
    \*-----------------------------------------------------*/
    std::wstring file = path.toStdWString();
    HINSTANCE result = ShellExecuteW(NULL, L"open", file.c_str(), L"/SILENT /SP- /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS", NULL, SW_SHOWNORMAL);
    return((INT_PTR)result > 32);
}

#else

bool FetchLatest(Release&, QString& error)                                       { error = "Updates are Windows only"; return(false); }
bool Download(const Release&, const QString&, std::function<void(int)>, QString& error) { error = "Updates are Windows only"; return(false); }
bool RunInstaller(const QString&)                                                { return(false); }

#endif

}
