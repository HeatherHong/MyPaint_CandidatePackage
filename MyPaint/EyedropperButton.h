#pragma once

#include "CreamButton.h"

// 스포이트 버튼 → 부모 창 알림 (wParam = EyedropperPhase, lParam = 화면 좌표 MAKELPARAM(x, y))
#define WM_EYEDROPPER (WM_APP + 30)

enum class EyedropperPhase
{
    DragBegin = 0,      // 버튼을 누른 채 끌기 시작
    DragMove,           // 끄는 중 (지금 위치의 색을 미리 보여 준다)
    DragEnd,            // 놓음 → 그 위치의 색으로 확정
    Clicked,            // 끌지 않고 눌렀다 뗌 → "다음 클릭에서 색 가져오기" 모드
    Cancel,             // 끄는 중에 캡처를 잃음 (Esc, Alt+Tab 등) → 원래 색으로
};

// =============================================================================
// CEyedropperButton : 색상환 옆의 스포이트 버튼
//
//  - 버튼을 누른 채 화면 어디로든 끌고 가서 놓으면 그 자리의 색을 가져온다.
//    누르고 있는 동안은 마우스 캡처가 유지되므로 다른 프로그램 창(참고 사진 등) 위의 색도 가져올 수 있다.
//  - 그냥 한 번 누르면 부모가 "다음 클릭에서 색 가져오기" 모드로 들어간다.
//  - 색을 실제로 읽는 일은 부모(대화 상자)가 한다. 이 버튼은 마우스 동작만 알린다.
// =============================================================================
class CEyedropperButton : public CCreamButton
{
protected:
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    DECLARE_MESSAGE_MAP()

private:
    void Notify(EyedropperPhase phase, CPoint clientPoint);

    bool m_tracking = false;    // 버튼을 누르고 있는 중
    bool m_dragging = false;    // 끌기 시작했음 (조금 움직인 뒤부터)
    CPoint m_downPoint = CPoint(0, 0);
};
