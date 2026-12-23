#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#undef small
#undef near
#undef far
#include <stdexcept>
#include <vector>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

// PNG or JPG <-> pixels, with the decoder that is part of Windows.
namespace Picture
{
    template<class T> struct Com
    {
        T* p = nullptr;
        ~Com() { if (p) p->Release(); }
        T* operator->() const { return p; }
    };
    inline void Check(HRESULT hr) { if (FAILED(hr)) throw std::runtime_error("Windows could not convert a picture"); }

    // An FBX has metal as a number and roughness as a picture. The game wants one picture:
    // red metal, green occlusion, blue detail, alpha smoothness.
    inline std::vector<char> Mask(const std::vector<char>& roughness, unsigned char metal)
    {
        const HRESULT started = CoInitializeEx(nullptr, COINIT_MULTITHREADED);     // fails harmlessly where COM already runs
        struct Stop { bool on; ~Stop() { if (on) CoUninitialize(); } } stop{ SUCCEEDED(started) };
        Com<IWICImagingFactory> factory;
        Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p)));
        Com<IWICStream> in;
        Check(factory->CreateStream(&in.p));
        Check(in->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(roughness.data())), DWORD(roughness.size())));
        Com<IWICBitmapDecoder> decoder;
        Check(factory->CreateDecoderFromStream(in.p, nullptr, WICDecodeMetadataCacheOnDemand, &decoder.p));
        Com<IWICBitmapFrameDecode> frame;
        Check(decoder->GetFrame(0, &frame.p));
        Com<IWICFormatConverter> bgra;
        Check(factory->CreateFormatConverter(&bgra.p));
        Check(bgra->Initialize(frame.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
        UINT width = 0, height = 0;
        Check(bgra->GetSize(&width, &height));
        if (!width || !height || width > 8192 || height > 8192) throw std::runtime_error("a picture is larger than 8192 pixels");
        std::vector<BYTE> pixels(size_t(width) * height * 4);
        Check(bgra->CopyPixels(nullptr, width * 4, UINT(pixels.size()), pixels.data()));
        for (size_t i = 0; i < pixels.size(); i += 4)
        {
            const BYTE rough = pixels[i + 1];
            pixels[i] = pixels[i + 1] = 255;
            pixels[i + 2] = metal;
            pixels[i + 3] = BYTE(255 - rough);
        }
        Com<IStream> out;
        Check(CreateStreamOnHGlobal(nullptr, TRUE, &out.p));
        Com<IWICBitmapEncoder> encoder;
        Check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder.p));
        Check(encoder->Initialize(out.p, WICBitmapEncoderNoCache));
        Com<IWICBitmapFrameEncode> page;
        Check(encoder->CreateNewFrame(&page.p, nullptr));
        Check(page->Initialize(nullptr));
        Check(page->SetSize(width, height));
        WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
        Check(page->SetPixelFormat(&format));
        if (format != GUID_WICPixelFormat32bppBGRA) throw std::runtime_error("Windows could not convert a picture");
        Check(page->WritePixels(height, width * 4, UINT(pixels.size()), pixels.data()));
        Check(page->Commit());
        Check(encoder->Commit());
        STATSTG stat;
        Check(out->Stat(&stat, STATFLAG_NONAME));
        std::vector<char> png(size_t(stat.cbSize.QuadPart));
        Check(out->Seek({}, STREAM_SEEK_SET, nullptr));
        ULONG got = 0;
        Check(out->Read(png.data(), ULONG(png.size()), &got));
        if (got != png.size()) throw std::runtime_error("Windows could not convert a picture");
        return png;
    }
}
