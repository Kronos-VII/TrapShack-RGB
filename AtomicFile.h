/*---------------------------------------------------------*\
| AtomicFile.h                                              |
|                                                           |
|   Crash-safe settings files. A power cut or crash in the  |
|   middle of a save can no longer leave a half-written     |
|   file behind:                                            |
|                                                           |
|     1. the new contents go to "<file>.tmp" and are        |
|        flushed to disk                                    |
|     2. the current file becomes "<file>.bak"              |
|     3. "<file>.tmp" is renamed to "<file>"                |
|                                                           |
|   Reading falls back to "<file>.bak" if the main file is  |
|   missing or does not parse.                              |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include "filesystem.h"
#include "nlohmann/json.hpp"

namespace AtomicFile
{

inline filesystem::path WithSuffix(const filesystem::path& path, const char* suffix)
{
    filesystem::path result = path;
    result += suffix;
    return(result);
}

inline bool Write(const filesystem::path& path, const std::string& data)
{
    filesystem::path tmp_path = WithSuffix(path, ".tmp");
    filesystem::path bak_path = WithSuffix(path, ".bak");

    {
        std::ofstream file(tmp_path, std::ios::out | std::ios::binary | std::ios::trunc);

        if(!file)
        {
            return(false);
        }

        file << data;
        file.flush();

        if(!file)
        {
            file.close();
            std::error_code ignore;
            filesystem::remove(tmp_path, ignore);
            return(false);
        }
    }

    std::error_code error;

    if(filesystem::exists(path, error))
    {
        filesystem::rename(path, bak_path, error);
        if(error)
        {
            /*---------------------------------------------*\
            | Keep going: a missing backup is not a reason  |
            | to lose the new contents                      |
            \*---------------------------------------------*/
            error.clear();
            filesystem::copy_file(path, bak_path, filesystem::copy_options::overwrite_existing, error);
            error.clear();
        }
    }

    filesystem::rename(tmp_path, path, error);

    if(error)
    {
        /*-------------------------------------------------*\
        | Rename failed (file locked by a virus scanner,    |
        | for example): write in place as a last resort     |
        \*-------------------------------------------------*/
        std::ofstream file(path, std::ios::out | std::ios::binary | std::ios::trunc);
        file << data;
        std::error_code ignore;
        filesystem::remove(tmp_path, ignore);
        return(static_cast<bool>(file));
    }

    return(true);
}

inline bool WriteJson(const filesystem::path& path, const nlohmann::json& data, int indent = 4)
{
    std::string text;

    try
    {
        text = data.dump(indent);
    }
    catch(const std::exception&)
    {
        return(false);
    }

    text += "\n";
    return(Write(path, text));
}

/*---------------------------------------------------------*\
| Reads JSON from path, or from its backup if the main file |
| is missing or damaged. Returns false if neither works.    |
\*---------------------------------------------------------*/
inline bool ReadJson(const filesystem::path& path, nlohmann::json& out)
{
    const filesystem::path candidates[] = { path, WithSuffix(path, ".bak") };

    for(const filesystem::path& candidate : candidates)
    {
        std::ifstream file(candidate, std::ios::in | std::ios::binary);

        if(!file)
        {
            continue;
        }

        try
        {
            nlohmann::json parsed;
            file >> parsed;
            out = parsed;
            return(true);
        }
        catch(const std::exception&)
        {
            continue;
        }
    }

    return(false);
}

}
