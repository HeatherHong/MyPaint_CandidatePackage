#pragma once

#include <cmath>

// =============================================================================
// RGB ↔ HSV 변환 (색상환에서 사용)
//  - H(색상): 0 ~ 360 도 (0 = 빨강, 120 = 초록, 240 = 파랑)
//  - S(채도): 0 ~ 1 (0 = 회색, 1 = 가장 선명)
//  - V(명도): 0 ~ 1 (0 = 검정, 1 = 가장 밝음)
// =============================================================================
namespace ColorMath
{
inline int ToByte(double value)
{
    const int v = static_cast<int>(value * 255.0 + 0.5);
    return v < 0 ? 0 : (v > 255 ? 255 : v);
}

inline COLORREF HsvToRgb(double h, double s, double v)
{
    h = std::fmod(h, 360.0);
    if (h < 0.0)
        h += 360.0;
    const double c = v * s;                                     // 가장 강한 채널과 가장 약한 채널의 차이
    const double hp = h / 60.0;                                 // 색상환을 60 도씩 6 구간으로 나눈다
    const double x = c * (1.0 - std::fabs(std::fmod(hp, 2.0) - 1.0));
    double r = 0.0, g = 0.0, b = 0.0;
    switch (static_cast<int>(hp))
    {
    case 0:  r = c; g = x; b = 0; break;    // 빨강 → 노랑
    case 1:  r = x; g = c; b = 0; break;    // 노랑 → 초록
    case 2:  r = 0; g = c; b = x; break;    // 초록 → 청록
    case 3:  r = 0; g = x; b = c; break;    // 청록 → 파랑
    case 4:  r = x; g = 0; b = c; break;    // 파랑 → 자홍
    default: r = c; g = 0; b = x; break;    // 자홍 → 빨강
    }
    const double m = v - c;
    return RGB(ToByte(r + m), ToByte(g + m), ToByte(b + m));
}

// 회색(채도 0)이면 색상이 정해지지 않으므로 hasHue = false 로 알려 준다 (호출하는 쪽이 이전 색상을 유지)
inline void RgbToHsv(COLORREF color, double& h, double& s, double& v, bool& hasHue)
{
    const double r = GetRValue(color) / 255.0;
    const double g = GetGValue(color) / 255.0;
    const double b = GetBValue(color) / 255.0;
    const double maxC = r > g ? (r > b ? r : b) : (g > b ? g : b);
    const double minC = r < g ? (r < b ? r : b) : (g < b ? g : b);
    const double d = maxC - minC;

    v = maxC;
    s = maxC > 0.0 ? d / maxC : 0.0;
    hasHue = d > 0.0;
    if (!hasHue)
    {
        h = 0.0;
        return;
    }
    if (maxC == r)
        h = 60.0 * std::fmod((g - b) / d, 6.0);
    else if (maxC == g)
        h = 60.0 * ((b - r) / d + 2.0);
    else
        h = 60.0 * ((r - g) / d + 4.0);
    if (h < 0.0)
        h += 360.0;
}
}
