/*---------------------------------------------------------*\
| LianLiTinyuz.h                                            |
|                                                           |
|   tinyuz compression for Lian Li wireless RGB uploads.    |
|   The fan firmware decompresses animations with tinyuz,   |
|   so uploads must use the same stream format.             |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <cstdint>
#include <vector>

/*---------------------------------------------------------*\
| Compress with a 4 KB dictionary, matching the vendor      |
| uploader. Returns false if compression fails.             |
\*---------------------------------------------------------*/
bool LianLiTinyuzCompress(const std::vector<uint8_t>& input, std::vector<uint8_t>& output);
