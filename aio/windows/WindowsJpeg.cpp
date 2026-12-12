/*---------------------------------------------------------*\
| WindowsJpeg.cpp                                           |
|                                                           |
|   Part of the TrapShack RGB project                       |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "WindowsJpeg.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace aio
{

namespace
{
    struct Com
    {
        const HRESULT started = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        ~Com() { if(SUCCEEDED(started)) CoUninitialize(); }
    };

    bool Encode(const Frame& frame, int quality, IStream* out)
    {
        std::vector<uint8_t>            bgr    = ToBgr888(frame);
        const UINT                      stride = frame.width * 3u;
        wchar_t                         name[] = L"ImageQuality";
        PROPBAG2                        option = {};
        VARIANT                         value  = {};
        WICPixelFormatGUID              format = GUID_WICPixelFormat24bppBGR;
        ComPtr<IWICImagingFactory>      factory;
        ComPtr<IWICBitmapEncoder>       encoder;
        ComPtr<IWICBitmapFrameEncode>   picture;
        ComPtr<IPropertyBag2>           options;

        option.pstrName = name;
        value.vt        = VT_R4;
        value.fltVal    = (float)quality / 100.0f;

        return(!bgr.empty()
            && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))
            && SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatJpeg, NULL, &encoder))
            && SUCCEEDED(encoder->Initialize(out, WICBitmapEncoderNoCache))
            && SUCCEEDED(encoder->CreateNewFrame(&picture, &options))
            && SUCCEEDED(options->Write(1, &option, &value))
            && SUCCEEDED(picture->Initialize(options.Get()))
            && SUCCEEDED(picture->SetSize(frame.width, frame.height))
            && SUCCEEDED(picture->SetPixelFormat(&format))
            && format == GUID_WICPixelFormat24bppBGR
            && SUCCEEDED(picture->WritePixels(frame.height, stride, (UINT)bgr.size(), bgr.data()))
            && SUCCEEDED(picture->Commit())
            && SUCCEEDED(encoder->Commit()));
    }
}

std::vector<uint8_t> WindowsJpeg(const Frame& frame, int quality)
{
    const Com            com;
    ComPtr<IStream>      stream;
    HGLOBAL              memory = NULL;
    STATSTG              about  = {};
    std::vector<uint8_t> jpeg;

    if(FAILED(CreateStreamOnHGlobal(NULL, TRUE, &stream)) || !Encode(frame, quality, stream.Get())
    || FAILED(stream->Stat(&about, STATFLAG_NONAME)) || FAILED(GetHGlobalFromStream(stream.Get(), &memory)))
    {
        return(jpeg);
    }

    const uint8_t* bytes = (const uint8_t*)GlobalLock(memory);
    if(bytes != NULL)
    {
        jpeg.assign(bytes, bytes + about.cbSize.QuadPart);
        GlobalUnlock(memory);
    }
    return(jpeg);
}

}
