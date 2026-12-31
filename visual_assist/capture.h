// Screen capture: GPU desktop duplication (fast), falling back to GDI. Neither blocks recorders.
#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include <opencv2/core.hpp>

// BGRA pixels -> small grey image, plus a mask of our own outline colour (254,1,1).
inline void Shrink(const uchar* src, int pitch, int sw, int sh, cv::Mat& gray, cv::Mat& own) {
    for (int y = 0; y < gray.rows; ++y) {
        const uchar* row = src + static_cast<size_t>(y * sh / gray.rows) * pitch;
        uchar *g = gray.ptr(y), *m = own.ptr(y);
        for (int x = 0; x < gray.cols; ++x) {
            const uchar* p = row + 4 * (x * sw / gray.cols);
            g[x] = static_cast<uchar>((p[0] * 29 + p[1] * 150 + p[2] * 77) >> 8);
            m[x] = p[2] >= 253 && p[1] <= 2 && p[0] <= 2 ? 255 : 0;
        }
    }
}

class Duplicator {
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGIOutputDuplication* dup = nullptr;
    ID3D11Texture2D* stage = nullptr;
    RECT screen{};
    DWORD retry = 0;
    template <class T> static void drop(T*& p) { if (p) { p->Release(); p = nullptr; } }
    bool open() {
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) return false;
        IDXGIDevice* dx = nullptr; IDXGIAdapter* ad = nullptr; IDXGIOutput* out = nullptr; IDXGIOutput1* out1 = nullptr;
        if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dx))) && SUCCEEDED(dx->GetAdapter(&ad))
            && SUCCEEDED(ad->EnumOutputs(0, &out)) && SUCCEEDED(out->QueryInterface(__uuidof(IDXGIOutput1), reinterpret_cast<void**>(&out1)))) {
            DXGI_OUTPUT_DESC d{};
            out->GetDesc(&d);
            screen = d.DesktopCoordinates;
            if (d.Rotation <= DXGI_MODE_ROTATION_IDENTITY) out1->DuplicateOutput(dev, &dup);
        }
        drop(out1); drop(out); drop(ad); drop(dx);
        return dup != nullptr;
    }
    void close() { drop(stage); drop(dup); drop(ctx); drop(dev); }
public:
    ~Duplicator() { close(); }
    // 1 = new frame, 0 = nothing changed, -1 = unavailable (use GDI).
    int grab(POINT at, int w, int h, cv::Mat& gray, cv::Mat& own) {
        if (!dup) {
            if (GetTickCount() - retry < 3000) return -1;
            retry = GetTickCount();
            if (!open()) { close(); return -1; }
        }
        const int x = at.x - screen.left, y = at.y - screen.top;
        if (x < 0 || y < 0 || at.x + w > screen.right || at.y + h > screen.bottom) return -1;
        DXGI_OUTDUPL_FRAME_INFO info{};
        IDXGIResource* res = nullptr;
        const HRESULT hr = dup->AcquireNextFrame(50, &info, &res);
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) return 0;
        if (FAILED(hr)) { close(); return -1; }
        int result = info.LastPresentTime.QuadPart ? -1 : 0; // 0: only the mouse moved
        ID3D11Texture2D* tex = nullptr;
        if (result && SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex)))) {
            D3D11_TEXTURE2D_DESC d{};
            if (stage) stage->GetDesc(&d);
            if (!stage || d.Width != static_cast<UINT>(w) || d.Height != static_cast<UINT>(h)) {
                drop(stage);
                tex->GetDesc(&d);
                d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1; d.Usage = D3D11_USAGE_STAGING;
                d.BindFlags = 0; d.MiscFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                dev->CreateTexture2D(&d, nullptr, &stage);
            }
            if (stage) {
                const D3D11_BOX box{static_cast<UINT>(x), static_cast<UINT>(y), 0, static_cast<UINT>(x + w), static_cast<UINT>(y + h), 1};
                ctx->CopySubresourceRegion(stage, 0, 0, 0, 0, tex, 0, &box);
                D3D11_MAPPED_SUBRESOURCE m{};
                if (SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &m))) {
                    Shrink(static_cast<const uchar*>(m.pData), m.RowPitch, w, h, gray, own);
                    ctx->Unmap(stage, 0);
                    result = 1;
                }
            }
        }
        drop(tex); drop(res);
        dup->ReleaseFrame();
        return result;
    }
};
