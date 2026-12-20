#pragma once

// =============================================================================
// CCreamButton : 크림 테마의 캡슐(알약) 모양 버튼 (Owner Draw)
//
//  - 일반 CButton 은 바탕색을 바꿀 수 없으므로 BS_OWNERDRAW 로 만들고 DrawItem 에서 직접 그린다.
//  - 상태별 색: 보통(밀크티) / 마우스 올림 / 누름 / 선택됨(캐러멜) / 비활성
//  - "선택됨"은 Owner Draw 버튼이 체크 상태를 갖지 않으므로 m_checked 로 직접 관리한다.
//    (도구 · 두께 · 대칭 버튼처럼 여러 개 중 하나를 고르는 버튼에 사용)
//  - SetDotSize(n) 을 쓰면 글자 대신 지름 n 의 점을 그린다 (선 두께 미리보기).
//  - SetIcon(...) 을 쓰면 글자 왼쪽에 작은 그림을 함께 그린다 (스포이트 버튼).
// =============================================================================
enum class ButtonIcon
{
    None,
    Eyedropper,
};

class CCreamButton : public CButton
{
public:
    BOOL CreateCream(LPCTSTR text, CWnd* parent, UINT id);

    void SetChecked(bool checked);
    bool IsChecked() const { return m_checked; }

    void SetDotSize(int size) { m_dotSize = size; }
    void SetIcon(ButtonIcon icon) { m_icon = icon; }
    void SetBackground(COLORREF color) { m_background = color; }   // 둥근 모서리 바깥 색 (놓인 곳의 배경색)

protected:
    void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct) override;

    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
    afx_msg void OnEnable(BOOL bEnable);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    DECLARE_MESSAGE_MAP()

private:
    bool m_checked = false;
    bool m_hover = false;
    int m_dotSize = 0;      // 0 이면 글자를 그린다
    ButtonIcon m_icon = ButtonIcon::None;
    COLORREF m_background = RGB(250, 243, 232);     // Theme::Window
};
