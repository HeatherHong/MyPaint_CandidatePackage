#include "pch.h"
#include "UiTheme.h"

namespace
{
void AddRoundRectPath(Gdiplus::GraphicsPath& path, const Gdiplus::RectF& r, Gdiplus::REAL radius)
{
    Gdiplus::REAL maxRadius = (r.Width < r.Height ? r.Width : r.Height) / 2.0f;
    if (radius > maxRadius)
        radius = maxRadius;
    if (radius <= 0.0f)
    {
        path.AddRectangle(r);
        return;
    }

    const Gdiplus::REAL d = radius * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);                             // 왼쪽 위
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);               // 오른쪽 위
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);  // 오른쪽 아래
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);               // 왼쪽 아래
    path.CloseFigure();
}
}

namespace Theme
{
Gdiplus::Color ToColor(COLORREF color, BYTE alpha)
{
    return Gdiplus::Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color));
}

void FillRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, Gdiplus::REAL radius, const Gdiplus::Color& color)
{
    Gdiplus::GraphicsPath path;
    AddRoundRectPath(path, rect, radius);
    Gdiplus::SolidBrush brush(color);
    g.FillPath(&brush, &path);
}

void DrawRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, Gdiplus::REAL radius, const Gdiplus::Color& color, Gdiplus::REAL width)
{
    Gdiplus::GraphicsPath path;
    AddRoundRectPath(path, rect, radius);
    Gdiplus::Pen pen(color, width);
    g.DrawPath(&pen, &path);
}

void FillCircle(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL r, const Gdiplus::Color& color)
{
    Gdiplus::SolidBrush brush(color);
    g.FillEllipse(&brush, cx - r, cy - r, r * 2.0f, r * 2.0f);
}

void DrawCircle(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL r, const Gdiplus::Color& color, Gdiplus::REAL width)
{
    Gdiplus::Pen pen(color, width);
    g.DrawEllipse(&pen, cx - r, cy - r, r * 2.0f, r * 2.0f);
}
}
