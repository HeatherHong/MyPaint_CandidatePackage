#pragma once

// =============================================================================
// CSurface : 픽셀 데이터를 담는 32bpp DIB(Device Independent Bitmap) 래퍼
//
//  - CreateDIBSection 으로 만들기 때문에
//      1) GDI 함수(LineTo, Ellipse ...)로 그릴 수 있고
//      2) Bits() 포인터로 픽셀 메모리에 직접 접근할 수도 있다 (합성, 채우기, 실행 취소용 사본).
//  - 픽셀 형식: 0x00RRGGBB (메모리 순서 B, G, R, X), top-down (y=0 이 맨 위 줄)
//  - 주의: GDI 는 그리기를 모아서(batch) 처리하므로, 픽셀 메모리를 직접 읽거나 쓰기 전에
//          GdiFlush() 를 호출해야 한다. Bits() 가 이를 대신 해 준다.
//  - 레이어 하나는 CSurface 두 장(색 + 마스크)으로 이루어진다 → Document.h
// =============================================================================
class CSurface
{
public:
    CSurface() = default;
    ~CSurface();

    CSurface(const CSurface&) = delete;
    CSurface& operator=(const CSurface&) = delete;

    bool Create(int width, int height, COLORREF fill = RGB(255, 255, 255));
    void Destroy();

    bool IsValid() const { return m_hBitmap != nullptr; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }
    HDC Hdc() const { return m_hdc; }   // 이 DC 에 GDI 로 그리면 비트맵에 바로 그려진다

    // 픽셀 메모리 (GDI 로 그린 내용이 반영되도록 GdiFlush 를 먼저 호출한다)
    uint32_t* Bits() { ::GdiFlush(); return m_bits; }
    const uint32_t* Bits() const { ::GdiFlush(); return m_bits; }

    void Clear(COLORREF color);

    // CImage(ATL, Windows SDK 포함)로 BMP/PNG/JPG/GIF 를 읽고 쓴다
    bool LoadFromFile(LPCTSTR path);
    HRESULT SaveToFile(LPCTSTR path) const;

private:
    void Swap(CSurface& other);         // 두 서피스의 내용(비트맵, DC)을 통째로 맞바꾼다
    size_t PixelCount() const { return static_cast<size_t>(m_width) * static_cast<size_t>(m_height); }

    HDC m_hdc = nullptr;
    HBITMAP m_hBitmap = nullptr;
    HGDIOBJ m_hOldBitmap = nullptr;
    uint32_t* m_bits = nullptr;
    int m_width = 0;
    int m_height = 0;
};
