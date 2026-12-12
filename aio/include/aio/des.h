// DES in CBC mode (FIPS 46-3, SP 800-38A). Long broken as a secret; the Turzx
// screens wrap their commands in it, so it is here to talk to them.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace aio
{

using DesKey = std::array<uint8_t, 8>;

// The text is filled up with zeros to whole blocks of 8
std::vector<uint8_t> DesCbcEncrypt(const DesKey& key, const DesKey& start, std::vector<uint8_t> text);
std::vector<uint8_t> DesCbcDecrypt(const DesKey& key, const DesKey& start, std::vector<uint8_t> text);

} // namespace aio
