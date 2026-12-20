#include "pch.h"
#include "Surface.h"

namespace
{
constexpr uint32_t kRgbMask = 0x00FFFFFF;
constexpr size_t kMaxPixels = 8000u * 8000u;   // 너무 큰 이미지는 메모리 보호를 위해 열지 않는다

uint32_t ToPixel(COLORREF c)
{
    // COLORREF 는 0x00BBGGRR, DIB 픽셀은 0x00RRGGBB 이므로 R 과 B 위치를 바꾼다
    return (static_cast<uint32_t>(GetRValue(c)) << 16) |
           (static_cast<uint32_t>(GetGValue(c)) << 8) |
           static_cast<uint32_t>(GetBValue(c));
}
}

CSurface::~CSurface()
{
    Destroy();
}

bool CSurface::Create(int width, int height, COLORREF fill)
{
    Destroy();
    if (width <= 0 || height <= 0 ||
        static_cast<size_t>(width) * static_cast<size_t>(height) > kMaxPixels)
    {
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;          // 음수 = top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screen = ::GetDC(nullptr);
    m_hdc = ::CreateCompatibleDC(screen);
    ::ReleaseDC(nullptr, screen);
    if (!m_hdc)
        return false;

    void* bits = nullptr;
    m_hBitmap = ::CreateDIBSection(m_hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!m_hBitmap || !bits)
    {
        Destroy();
        return false;
    }

    m_bits = static_cast<uint32_t*>(bits);
    m_width = width;
    m_height = height;
    m_hOldBitmap = ::SelectObject(m_hdc, m_hBitmap);

    Clear(fill);
    return true;
}

void CSurface::Destroy()
{
    if (m_hdc)
    {
        if (m_hOldBitmap)
            ::SelectObject(m_hdc, m_hOldBitmap);
        ::DeleteDC(m_hdc);
    }
    if (m_hBitmap)
        ::DeleteObject(m_hBitmap);

    m_hdc = nullptr;
    m_hBitmap = nullptr;
    m_hOldBitmap = nullptr;
    m_bits = nullptr;
    m_width = 0;
    m_height = 0;
}

void CSurface::Clear(COLORREF color)
{
    if (!m_bits)
        return;
    ::GdiFlush();
    const uint32_t px = ToPixel(color);
    const size_t count = PixelCount();
    for (size_t i = 0; i < count; ++i)
        m_bits[i] = px;
}

void CSurface::Swap(CSurface& other)
{
    std::swap(m_hdc, other.m_hdc);
    std::swap(m_hBitmap, other.m_hBitmap);
    std::swap(m_hOldBitmap, other.m_hOldBitmap);
    std::swap(m_bits, other.m_bits);
    std::swap(m_width, other.m_width);
    std::swap(m_height, other.m_height);
}

bool CSurface::LoadFromFile(LPCTSTR path)
{
    CImage image;
    if (FAILED(image.Load(path)))
        return false;

    // 임시 서피스에 먼저 읽어 들이고, 모두 성공했을 때만 현재 그림과 맞바꾼다.
    // (너무 큰 이미지 등으로 실패해도 지금 그리던 그림은 그대로 남는다)
    CSurface loaded;
    if (!loaded.Create(image.GetWidth(), image.GetHeight()))
        return false;

    // 흰 배경 위에 그리므로 투명 PNG 는 흰 배경과 합성된다
    image.Draw(loaded.m_hdc, 0, 0);

    ::GdiFlush();
    const size_t count = loaded.PixelCount();
    for (size_t i = 0; i < count; ++i)
        loaded.m_bits[i] &= kRgbMask;               // 알파 바이트 정리

    Swap(loaded);                                   // 예전 그림은 loaded 가 소멸하면서 정리된다
    return true;
}

HRESULT CSurface::SaveToFile(LPCTSTR path) const
{
    if (!m_hdc)
        return E_FAIL;

    // 24bpp 로 저장한다. (32bpp 로 저장하면 알파 값 0 때문에 PNG 가 투명하게 보일 수 있다)
    CImage image;
    if (!image.Create(m_width, m_height, 24))
        return E_FAIL;

    HDC dst = image.GetDC();
    ::BitBlt(dst, 0, 0, m_width, m_height, m_hdc, 0, 0, SRCCOPY);
    image.ReleaseDC();

    // 확장자(.png/.bmp/.jpg)를 보고 형식을 자동으로 고른다
    return image.Save(path);
}
