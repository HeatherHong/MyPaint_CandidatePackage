#include "pch.h"
#include "Symmetry.h"

namespace
{
struct TransformTable
{
    const int* ids;
    int count;
};

const int kNone[] = { 0 };
const int kVertical[] = { 0, 1 };
const int kHorizontal[] = { 0, 2 };
const int kQuad[] = { 0, 1, 2, 3 };
const int kKaleido8[] = { 0, 1, 2, 3, 4, 5, 6, 7 };

TransformTable GetTable(SymmetryMode mode)
{
    switch (mode)
    {
    case SymmetryMode::Vertical:   return { kVertical, static_cast<int>(_countof(kVertical)) };
    case SymmetryMode::Horizontal: return { kHorizontal, static_cast<int>(_countof(kHorizontal)) };
    case SymmetryMode::Quad:       return { kQuad, static_cast<int>(_countof(kQuad)) };
    case SymmetryMode::Kaleido8:   return { kKaleido8, static_cast<int>(_countof(kKaleido8)) };
    case SymmetryMode::None:
    default:                       return { kNone, static_cast<int>(_countof(kNone)) };
    }
}
}

int CSymmetry::Count() const
{
    return GetTable(m_mode).count;
}

CPoint CSymmetry::Apply(int index, CPoint p) const
{
    const TransformTable table = GetTable(m_mode);
    if (index < 0 || index >= table.count)
        return p;

    const int dx = p.x - m_center.x;
    const int dy = p.y - m_center.y;
    int tx = dx;
    int ty = dy;

    switch (table.ids[index])
    {
    case 1: tx = -dx; ty = dy;  break;   // 좌우 반전
    case 2: tx = dx;  ty = -dy; break;   // 상하 반전
    case 3: tx = -dx; ty = -dy; break;   // 180° 회전
    case 4: tx = dy;  ty = dx;  break;   // 대각선 반전
    case 5: tx = -dy; ty = dx;  break;   // 90° 회전
    case 6: tx = dy;  ty = -dx; break;   // 270° 회전
    case 7: tx = -dy; ty = -dx; break;   // 반대 대각선 반전
    default: break;                      // 0: 원본
    }
    return CPoint(m_center.x + tx, m_center.y + ty);
}
