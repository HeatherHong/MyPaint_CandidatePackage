#include "pch.h"
#include "EyedropperButton.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CEyedropperButton, CCreamButton)
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

void CEyedropperButton::Notify(EyedropperPhase phase, CPoint clientPoint)
{
    CPoint screen = clientPoint;
    ClientToScreen(&screen);
    CWnd* parent = GetParent();
    if (parent)
        parent->SendMessage(WM_EYEDROPPER, static_cast<WPARAM>(phase),
                            MAKELPARAM(static_cast<short>(screen.x), static_cast<short>(screen.y)));
}

void CEyedropperButton::OnLButtonDown(UINT /*nFlags*/, CPoint point)
{
    // 일반 버튼 동작(누름 → BN_CLICKED) 대신 직접 처리한다
    m_tracking = true;
    m_dragging = false;
    m_downPoint = point;
    SetChecked(true);
    SetCapture();
}

void CEyedropperButton::OnMouseMove(UINT nFlags, CPoint point)
{
    if (!m_tracking)
    {
        CCreamButton::OnMouseMove(nFlags, point);   // 마우스 올림 표시
        return;
    }

    if (!m_dragging)
    {
        // 손떨림으로 끌기가 시작되지 않도록 시스템의 끌기 기준 거리만큼 움직였을 때부터 끌기로 본다
        const int dx = point.x - m_downPoint.x;
        const int dy = point.y - m_downPoint.y;
        if ((dx < 0 ? -dx : dx) <= ::GetSystemMetrics(SM_CXDRAG) && (dy < 0 ? -dy : dy) <= ::GetSystemMetrics(SM_CYDRAG))
            return;
        m_dragging = true;
        Notify(EyedropperPhase::DragBegin, point);
    }
    ::SetCursor(::LoadCursor(nullptr, IDC_CROSS));
    Notify(EyedropperPhase::DragMove, point);
}

void CEyedropperButton::OnLButtonUp(UINT /*nFlags*/, CPoint point)
{
    if (!m_tracking)
        return;
    const bool dragged = m_dragging;
    m_tracking = false;             // ReleaseCapture → OnCaptureChanged 에서 "취소"로 보지 않도록 먼저 끈다
    m_dragging = false;
    if (GetCapture() == this)
        ReleaseCapture();
    SetChecked(false);
    Notify(dragged ? EyedropperPhase::DragEnd : EyedropperPhase::Clicked, point);
}

void CEyedropperButton::OnCaptureChanged(CWnd* pWnd)
{
    if (m_tracking)
    {
        const bool dragged = m_dragging;
        m_tracking = false;
        m_dragging = false;
        SetChecked(false);
        if (dragged)
            Notify(EyedropperPhase::Cancel, m_downPoint);
    }
    CButton::OnCaptureChanged(pWnd);
}
