#pragma once

#include "Surface.h"

// 색상환 → 부모 창 알림: 사용자가 색을 골랐다 (wParam = COLORREF). 드래그하는 동안 계속 온다.
#define WM_COLORWHEEL_CHANGED (WM_APP + 20)

// =============================================================================
// CColorWheel : 원형 색상환 (HSV 색 고르기)
//
//  - 위: 원판. 각도 = 색상(H), 중심에서의 거리 = 채도(S). 색상이 잘 보이도록 원판은 항상 가장 밝게
//        칠하고, 실제로 고른 색(명도까지 반영)은 표시 원 안의 색과 도구 모음의 현재 색으로 보여 준다.
//  - 아래: 명도 막대. 왼쪽 검정 → 오른쪽 지금 색상 · 채도의 가장 밝은 색.
//  - 원판이나 막대를 누르거나 끌면 색이 바로 바뀌고, 부모에게 WM_COLORWHEEL_CHANGED 를 보낸다.
//  - 다른 곳(팔레트, 스포이트, 색 편집)에서 색이 바뀌면 SetColor 로 표시만 맞춘다 (알림 없음).
//  - 원판 그림은 크기가 바뀔 때만 다시 만들고(m_wheel), 가장자리는 1px 안티앨리어싱한다.
// =============================================================================
class CColorWheel : public CWnd
{
public:
    BOOL CreateWheel(CWnd* parent, UINT id);

    void SetColor(COLORREF color);
    COLORREF GetColor() const { return m_color; }

    // 명도 막대의 높이와 원판 사이 간격 (DPI 에 맞춘 픽셀)
    void SetBarMetrics(int barHeight, int gap);

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    DECLARE_MESSAGE_MAP()

private:
    enum class Drag { None, Wheel, Bar };

    void UpdateGeometry();              // 원판 크기 · 중심 · 막대 위치 계산
    void RenderWheel();                 // 원판 그림을 다시 만든다 (가장 밝은 명도)
    void PickAt(CPoint point);          // 끄는 중인 곳(원판/막대)의 점으로 색을 고른다

    double m_hue = 0.0;                 // 0 ~ 360
    double m_sat = 0.0;                 // 0 ~ 1
    double m_val = 0.0;                 // 0 ~ 1
    COLORREF m_color = RGB(0, 0, 0);

    CSurface m_wheel;                   // 원판 그림 캐시
    bool m_wheelValid = false;          // m_wheel 이 지금 크기에 맞게 그려져 있는지
    int m_diameter = 0;
    double m_radius = 0.0;
    double m_centerX = 0.0;             // 원판 중심 (클라이언트 좌표)
    double m_centerY = 0.0;
    CRect m_barRect = CRect(0, 0, 0, 0);
    int m_barHeight = 14;
    int m_gap = 10;

    Drag m_drag = Drag::None;
};
