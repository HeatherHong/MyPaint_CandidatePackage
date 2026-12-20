#include "pch.h"
#include "ColorWheel.h"
#include "ColorMath.h"
#include "UiTheme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
constexpr double kPi = 3.14159265358979323846;

uint32_t ToPixel(COLORREF c)
{
    return (static_cast<uint32_t>(GetRValue(c)) << 16) |
           (static_cast<uint32_t>(GetGValue(c)) << 8) |
           static_cast<uint32_t>(GetBValue(c));
}

// 두 색을 t(0 ~ 1) 비율로 섞는다 (원판 가장자리 안티앨리어싱용)
uint32_t Mix(uint32_t from, uint32_t to, double t)
{
    auto channel = [t](uint32_t a, uint32_t b) {
        return static_cast<uint32_t>(static_cast<double>(a) + (static_cast<double>(b) - static_cast<double>(a)) * t + 0.5);
    };
    return (channel((from >> 16) & 0xFF, (to >> 16) & 0xFF) << 16) |
           (channel((from >> 8) & 0xFF, (to >> 8) & 0xFF) << 8) |
           channel(from & 0xFF, to & 0xFF);
}

double Clamp01(double v)
{
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

// 고른 위치 표시: 지금 색으로 채운 작은 원 + 흰 테두리 + 옅은 바깥선 (어떤 바탕에서도 보이게)
void DrawMarker(Gdiplus::Graphics& g, Gdiplus::REAL x, Gdiplus::REAL y, Gdiplus::REAL r, COLORREF color)
{
    Theme::FillCircle(g, x, y, r, Theme::ToColor(color));
    Theme::DrawCircle(g, x, y, r, Gdiplus::Color(255, 255, 255, 255), 2.5f);
    Theme::DrawCircle(g, x, y, r + 1.75f, Theme::ToColor(Theme::TextStrong, 140), 1.0f);
}
}

BEGIN_MESSAGE_MAP(CColorWheel, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

BOOL CColorWheel::CreateWheel(CWnd* parent, UINT id)
{
    LPCTSTR className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_HAND));
    return CWnd::CreateEx(0, className, _T(""), WS_CHILD | WS_VISIBLE, CRect(0, 0, 10, 10), parent, id);
}

void CColorWheel::SetBarMetrics(int barHeight, int gap)
{
    m_barHeight = barHeight;
    m_gap = gap;
    UpdateGeometry();
}

void CColorWheel::SetColor(COLORREF color)
{
    if (color == m_color)
        return;
    m_color = color;

    double h = 0.0, s = 0.0, v = 0.0;
    bool hasHue = false;
    ColorMath::RgbToHsv(color, h, s, v, hasHue);
    // 검정은 색상 · 채도가, 회색은 색상이 정해지지 않는다 → 표시가 튀지 않게 이전 값을 그대로 둔다
    if (v > 0.0)
    {
        if (hasHue)
            m_hue = h;
        m_sat = s;
    }
    m_val = v;
    if (GetSafeHwnd())
        Invalidate(FALSE);
}

void CColorWheel::UpdateGeometry()
{
    if (!GetSafeHwnd())
        return;
    CRect rc;
    GetClientRect(&rc);
    const int byHeight = rc.Height() - m_gap - m_barHeight;
    int diameter = rc.Width() < byHeight ? rc.Width() : byHeight;
    diameter = diameter < 0 ? 0 : diameter;

    if (diameter != m_diameter)
    {
        m_diameter = diameter;
        m_wheelValid = false;           // 크기가 바뀌었으니 원판을 다시 만든다
    }
    m_radius = diameter / 2.0 - 1.0;    // 1px 은 가장자리 안티앨리어싱 몫
    const int wheelLeft = (rc.Width() - diameter) / 2;
    m_centerX = wheelLeft + diameter / 2.0;     // 원판 그림을 놓는 정수 위치에 맞춘 중심 (반 픽셀 어긋남 방지)
    m_centerY = diameter / 2.0;

    const int left = static_cast<int>(m_centerX - m_radius);
    const int top = diameter + m_gap;
    m_barRect.SetRect(left, top, left + static_cast<int>(m_radius * 2.0), top + m_barHeight);
    Invalidate(FALSE);
}

void CColorWheel::RenderWheel()
{
    if (m_diameter <= 0)
        return;
    if (m_wheel.Width() != m_diameter || m_wheel.Height() != m_diameter)
    {
        if (!m_wheel.Create(m_diameter, m_diameter, Theme::Window))
            return;
    }

    const uint32_t background = ToPixel(Theme::Window);
    const double half = m_diameter / 2.0;
    uint32_t* bits = m_wheel.Bits();
    for (int y = 0; y < m_diameter; ++y)
    {
        for (int x = 0; x < m_diameter; ++x)
        {
            // 픽셀 중심 기준 좌표 (위쪽이 + 가 되도록 y 를 뒤집는다)
            const double dx = x + 0.5 - half;
            const double dy = half - (y + 0.5);
            const double dist = std::sqrt(dx * dx + dy * dy);
            const double coverage = Clamp01(m_radius + 0.5 - dist);   // 원 안 = 1, 밖 = 0, 경계 = 중간
            uint32_t pixel = background;
            if (coverage > 0.0)
            {
                double hue = std::atan2(dy, dx) * 180.0 / kPi;        // 오른쪽 = 0 도, 반시계 방향
                if (hue < 0.0)
                    hue += 360.0;
                const double sat = Clamp01(dist / m_radius);
                const uint32_t color = ToPixel(ColorMath::HsvToRgb(hue, sat, 1.0));
                pixel = coverage >= 1.0 ? color : Mix(background, color, coverage);
            }
            bits[static_cast<size_t>(y) * static_cast<size_t>(m_diameter) + static_cast<size_t>(x)] = pixel;
        }
    }
    m_wheelValid = true;
}

void CColorWheel::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    UpdateGeometry();
}

BOOL CColorWheel::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;    // OnPaint 가 전체를 그린다
}

void CColorWheel::OnPaint()
{
    CPaintDC dc(this);
    CRect rc;
    GetClientRect(&rc);
    if (rc.IsRectEmpty())
        return;

    if (!m_wheelValid)
        RenderWheel();              // 크기가 바뀌었을 때만 원판을 다시 만든다

    CDC mem;
    mem.CreateCompatibleDC(&dc);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height());
    CBitmap* oldBitmap = mem.SelectObject(&bitmap);
    mem.FillSolidRect(&rc, Theme::Window);

    const int wheelLeft = static_cast<int>(m_centerX - m_diameter / 2.0);
    if (m_wheel.IsValid() && m_diameter > 0)
        ::BitBlt(mem.GetSafeHdc(), wheelLeft, 0, m_diameter, m_diameter, m_wheel.Hdc(), 0, 0, SRCCOPY);

    {
        Gdiplus::Graphics g(mem.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        // 원판 위 고른 위치
        const double angle = m_hue * kPi / 180.0;
        const Gdiplus::REAL mx = static_cast<Gdiplus::REAL>(m_centerX + std::cos(angle) * m_sat * m_radius);
        const Gdiplus::REAL my = static_cast<Gdiplus::REAL>(m_centerY - std::sin(angle) * m_sat * m_radius);
        const Gdiplus::REAL markerR = static_cast<Gdiplus::REAL>(m_barHeight) * 0.45f;
        DrawMarker(g, mx, my, markerR, m_color);

        // 명도 막대: 검정 → 지금 색상 · 채도의 가장 밝은 색
        if (m_barRect.Width() > 0)
        {
            const Gdiplus::RectF bar(static_cast<Gdiplus::REAL>(m_barRect.left), static_cast<Gdiplus::REAL>(m_barRect.top),
                                     static_cast<Gdiplus::REAL>(m_barRect.Width()), static_cast<Gdiplus::REAL>(m_barRect.Height()));
            // 끝점을 1px 씩 밖으로: 그라데이션 브러시가 양 끝에서 반대 색으로 되감기는 줄무늬를 막는다
            Gdiplus::LinearGradientBrush brush(Gdiplus::PointF(bar.X - 1.0f, 0.0f), Gdiplus::PointF(bar.X + bar.Width + 1.0f, 0.0f),
                                               Gdiplus::Color(255, 0, 0, 0),
                                               Theme::ToColor(ColorMath::HsvToRgb(m_hue, m_sat, 1.0)));
            Gdiplus::GraphicsPath path;
            const Gdiplus::REAL r = bar.Height / 2.0f;
            path.AddArc(bar.X, bar.Y, r * 2.0f, r * 2.0f, 90.0f, 180.0f);
            path.AddArc(bar.X + bar.Width - r * 2.0f, bar.Y, r * 2.0f, r * 2.0f, 270.0f, 180.0f);
            path.CloseFigure();
            g.FillPath(&brush, &path);
            Gdiplus::Pen border(Theme::ToColor(Theme::ButtonBorder), 1.0f);
            g.DrawPath(&border, &path);

            const Gdiplus::REAL bx = bar.X + static_cast<Gdiplus::REAL>(m_val) * bar.Width;
            DrawMarker(g, bx, bar.Y + r, r + 1.0f, m_color);
        }
    }

    dc.BitBlt(0, 0, rc.Width(), rc.Height(), &mem, 0, 0, SRCCOPY);
    mem.SelectObject(oldBitmap);
}

void CColorWheel::OnLButtonDown(UINT nFlags, CPoint point)
{
    const double dx = point.x + 0.5 - m_centerX;
    const double dy = point.y + 0.5 - m_centerY;
    CRect barHit = m_barRect;
    barHit.InflateRect(m_barHeight / 2 + 2, 4);     // 막대 끝의 표시 원까지 누를 수 있게

    if (std::sqrt(dx * dx + dy * dy) <= m_radius + 4.0)
    {
        m_drag = Drag::Wheel;
        if (m_val < 0.2)
            m_val = 1.0;    // 검정에 가까운 색에서 원판을 누르면 고른 색상이 보이도록 밝기를 올려 준다
    }
    else if (barHit.PtInRect(point))
    {
        m_drag = Drag::Bar;
    }
    else
    {
        CWnd::OnLButtonDown(nFlags, point);
        return;
    }

    SetCapture();       // 원 밖으로 끌어도 계속 고를 수 있게
    PickAt(point);
}

void CColorWheel::OnMouseMove(UINT nFlags, CPoint point)
{
    if (m_drag != Drag::None)
        PickAt(point);
    CWnd::OnMouseMove(nFlags, point);
}

void CColorWheel::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (m_drag != Drag::None)
    {
        m_drag = Drag::None;
        if (GetCapture() == this)
            ReleaseCapture();
    }
    CWnd::OnLButtonUp(nFlags, point);
}

void CColorWheel::OnCaptureChanged(CWnd* pWnd)
{
    m_drag = Drag::None;
    CWnd::OnCaptureChanged(pWnd);
}

void CColorWheel::PickAt(CPoint point)
{
    if (m_drag == Drag::Wheel && m_radius > 0.0)
    {
        const double dx = point.x + 0.5 - m_centerX;
        const double dy = m_centerY - (point.y + 0.5);
        const double dist = std::sqrt(dx * dx + dy * dy);
        if (dist > 0.5)                 // 정중앙에서는 색상을 정할 수 없으므로 이전 색상 유지
        {
            m_hue = std::atan2(dy, dx) * 180.0 / kPi;
            if (m_hue < 0.0)
                m_hue += 360.0;
        }
        m_sat = Clamp01(dist / m_radius);   // 원 밖으로 나가면 가장 선명한 색
    }
    else if (m_drag == Drag::Bar && m_barRect.Width() > 0)
    {
        m_val = Clamp01(static_cast<double>(point.x - m_barRect.left) / m_barRect.Width());
    }
    else
    {
        return;
    }

    const COLORREF color = ColorMath::HsvToRgb(m_hue, m_sat, m_val);
    const bool changed = color != m_color;
    m_color = color;
    Invalidate(FALSE);                  // 표시 원은 RGB 가 같아도 움직였을 수 있다
    if (changed)
    {
        CWnd* parent = GetParent();
        if (parent)
            parent->SendMessage(WM_COLORWHEEL_CHANGED, static_cast<WPARAM>(color));
    }
}
