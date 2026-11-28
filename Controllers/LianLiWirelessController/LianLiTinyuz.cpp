/*---------------------------------------------------------*\
| LianLiTinyuz.cpp                                          |
|                                                           |
|   Memory-to-memory wrapper around the vendored tinyuz     |
|   encoder (MIT, github.com/sisong/tinyuz). Adapted from   |
|   the lian-li-linux project (MIT, sgtaziz).               |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "LianLiTinyuz.h"
#include "tinyuz/compress/tuz_enc.h"
#include <cstring>

namespace
{
    struct MemIn
    {
        const unsigned char*    data;
        size_t                  size;
    };

    struct MemOut
    {
        unsigned char*          buf;
        size_t                  capacity;
        size_t                  written;
    };

    hpatch_BOOL MemRead(const hpatch_TStreamInput* stream, hpatch_StreamPos_t pos, unsigned char* out, unsigned char* out_end)
    {
        const MemIn* in  = (const MemIn*)stream->streamImport;
        size_t       len = (size_t)(out_end - out);

        if(pos + len > in->size)
        {
            return hpatch_FALSE;
        }

        memcpy(out, in->data + pos, len);
        return hpatch_TRUE;
    }

    hpatch_BOOL MemWrite(const hpatch_TStreamOutput* stream, hpatch_StreamPos_t pos, const unsigned char* data, const unsigned char* data_end)
    {
        MemOut* out = (MemOut*)stream->streamImport;
        size_t  len = (size_t)(data_end - data);

        if(pos + len > out->capacity)
        {
            return hpatch_FALSE;
        }

        memcpy(out->buf + pos, data, len);

        size_t end = (size_t)pos + len;
        if(end > out->written)
        {
            out->written = end;
        }
        return hpatch_TRUE;
    }
}

bool LianLiTinyuzCompress(const std::vector<uint8_t>& input, std::vector<uint8_t>& output)
{
    output.clear();

    if(input.empty())
    {
        return false;
    }

    size_t capacity = (size_t)tuz_maxCompressedSize(input.size());
    output.resize(capacity);

    MemIn  in_mem  = { input.data(), input.size() };
    MemOut out_mem = { output.data(), capacity, 0 };

    hpatch_TStreamInput in_stream;
    memset(&in_stream, 0, sizeof(in_stream));
    in_stream.streamImport  = (void*)&in_mem;
    in_stream.streamSize    = input.size();
    in_stream.read          = MemRead;

    hpatch_TStreamOutput out_stream;
    memset(&out_stream, 0, sizeof(out_stream));
    out_stream.streamImport = (void*)&out_mem;
    out_stream.streamSize   = capacity;
    out_stream.write        = MemWrite;

    tuz_TCompressProps props = tuz_kDefaultCompressProps;
    props.dictSize  = 4096;
    props.threadNum = 1;

    hpatch_StreamPos_t result;
    try
    {
        result = tuz_compress(&out_stream, &in_stream, &props);
    }
    catch(...)
    {
        result = 0;
    }

    if(result == 0 || result > capacity)
    {
        output.clear();
        return false;
    }

    output.resize((size_t)result);
    return true;
}
