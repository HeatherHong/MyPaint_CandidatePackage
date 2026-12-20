#include "pch.h"
#include "CreamButton.h"
#include "UiTheme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
// 스포이트 그림: 45 도 기울어진 고무 꼭지 + 유리관. (cx, cy) 중심, size 는 그림 전체 높이
void DrawEyedropper(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL size, const Gdiplus::Color& color)
{
    const Gdiplus::REAL s = size;
    const Gdiplus::REAL stroke = s * 0.09f < 1.2f ? 1.2f : s * 0.09f;
    g.TranslateTransform(cx, cy);
    g.RotateTransform(45.0f);                                    // 꼭지가 오른쪽 위, 끝이 왼쪽 아래
    Theme::FillRoundRect(g, Gdiplus::RectF(-0.17f * s, -0.56f * s, 0.34f * s, 0.30f * s), 0.12f * s, color);   // 고무 꼭지
    Theme::FillRoundRect(g, Gdiplus::RectF(-0.27f * s, -0.28f * s, 0.54f * s, 0.10f * s), 0.04f * s, color);   // 목
    Theme::DrawRoundRect(g, Gdiplus::RectF(-0.10f * s, -0.17f * s, 0.20f * s, 0.50f * s), 0.07f * s, color, stroke);  // 유리관
    Gdiplus::Pen pen(color, stroke);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&pen, 0.0f, 0.34f * s, 0.0f, 0.50f * s);          // 끝
    g.ResetTransform();
}
}

BEGIN_MESSAGE_MAP(CCreamButton, CButton)
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_LBUTTONDBLCLK()
    ON_WM_ENABLE()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

BOOL CCreamButton::CreateCream(LPCTSTR text, CWnd* parent, UINT id)
{
    return Create(text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, CRect(0, 0, 10, 10), parent, id);
}

void CCreamButton::SetChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    if (GetSafeHwnd())
        Invalidate(FALSE);
}

void CCreamButton::DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    CDC* target = CDC::FromHandle(lpDrawItemStruct->hDC);
    const CRect rc(lpDrawItemStruct->rcItem);
    if (rc.IsRectEmpty())
        return;

    const UINT state = lpDrawItemStruct->itemState;
    const bool disabled = (state & ODS_DISABLED) != 0;
    const bool pressed = (state & ODS_SELECTED) != 0;
    const bool focused = (state & ODS_FOCUS) != 0 && (state & ODS_NOFOCUSRECT) == 0;

    // 상태별 색 고르기
    COLORREF face = Theme::Button;
    COLORREF border = Theme::ButtonBorder;
    COLORREF text = Theme::Text;
    if (disabled)
    {
        face = Theme::ButtonDisabled;
        border = Theme::Border;
        text = Theme::TextDisabled;
    }
    else if (m_checked)
    {
        face = (pressed || m_hover) ? Theme::AccentHover : Theme::Accent;
        border = face;
        text = Theme::TextStrong;
    }
    else if (pressed)
    {
        face = Theme::ButtonPressed;
        text = Theme::TextStrong;
    }
    else if (m_hover)
    {
        face = Theme::ButtonHover;
        text = Theme::TextStrong;
    }

    // 메모리 DC 에 다 그린 뒤 한 번에 복사 (마우스를 올릴 때 깜빡이지 않게)
    const int w = rc.Width();
    const int h = rc.Height();
    CDC mem;
    mem.CreateCompatibleDC(target);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(target, w, h);
    CBitmap* oldBitmap = mem.SelectObject(&bitmap);

    mem.FillSolidRect(0, 0, w, h, m_background);    // 둥근 모서리 바깥 = 버튼이 놓인 곳의 배경색

    // 글자 크기를 먼저 재 둔다 (그림이 있으면 그림 + 글자를 한 덩어리로 가운데 정렬)
    CString label;
    GetWindowText(label);
    CFont* font = GetFont();
    CFont* oldFont = font ? mem.SelectObject(font) : nullptr;
    const int iconSize = (m_icon != ButtonIcon::None && m_dotSize <= 0) ? h * 11 / 20 : 0;
    const int iconGap = iconSize > 0 ? h / 6 : 0;
    const int textW = mem.GetTextExtent(label).cx;
    const int groupLeft = (w - (iconSize + iconGap + textW)) / 2;

    {
        Gdiplus::Graphics g(mem.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        // 0.5 만큼 안쪽으로: 1px 테두리가 픽셀 경계에 걸쳐 흐려지지 않게
        const Gdiplus::RectF body(0.5f, 0.5f, static_cast<Gdiplus::REAL>(w) - 1.0f, static_cast<Gdiplus::REAL>(h) - 1.0f);
        const Gdiplus::REAL radius = body.Height / 2.0f;     // 캡슐 모양 (정사각형이면 원)
        Theme::FillRoundRect(g, body, radius, Theme::ToColor(face));
        Theme::DrawRoundRect(g, body, radius, Theme::ToColor(border), 1.0f);

        if (focused)
        {
            const Gdiplus::RectF ring(2.5f, 2.5f, static_cast<Gdiplus::REAL>(w) - 5.0f, static_cast<Gdiplus::REAL>(h) - 5.0f);
            Theme::DrawRoundRect(g, ring, ring.Height / 2.0f, Theme::ToColor(Theme::AccentHover), 1.5f);
        }

        if (m_dotSize > 0)
        {
            // 선 두께 미리보기: 실제 두께에 비례하는 점 (너무 작거나 크지 않게 조절)
            Gdiplus::REAL d = static_cast<Gdiplus::REAL>(m_dotSize + 2);
            const Gdiplus::REAL maxD = static_cast<Gdiplus::REAL>(h) - 10.0f;
            if (d > maxD)
                d = maxD;
            Theme::FillCircle(g, static_cast<Gdiplus::REAL>(w) / 2.0f, static_cast<Gdiplus::REAL>(h) / 2.0f, d / 2.0f,
                              Theme::ToColor(disabled ? Theme::TextDisabled : Theme::TextStrong));
        }
        else if (iconSize > 0 && m_icon == ButtonIcon::Eyedropper)
        {
            DrawEyedropper(g, static_cast<Gdiplus::REAL>(groupLeft) + static_cast<Gdiplus::REAL>(iconSize) / 2.0f, static_cast<Gdiplus::REAL>(h) / 2.0f,
                           static_cast<Gdiplus::REAL>(iconSize), Theme::ToColor(text));
        }
    }   // Graphics 가 여기서 소멸하면서 그리기를 끝낸다 → 그 다음 GDI 로 글자를 쓴다

    if (m_dotSize <= 0)
    {
        mem.SetBkMode(TRANSPARENT);
        mem.SetTextColor(text);
        if (iconSize > 0)
        {
            CRect textRect(groupLeft + iconSize + iconGap, 0, w, h);
            mem.DrawText(label, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        }
        else
        {
            CRect textRect(0, 0, w, h);
            textRect.DeflateRect(h / 4, 0);
            mem.DrawText(label, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
    }
    if (oldFont)
        mem.SelectObject(oldFont);

    target->BitBlt(rc.left, rc.top, w, h, &mem, 0, 0, SRCCOPY);
    mem.SelectObject(oldBitmap);
}

void CCreamButton::OnMouseMove(UINT nFlags, CPoint point)
{
    if (!m_hover)
    {
        // 마우스가 버튼을 떠날 때 WM_MOUSELEAVE 를 받도록 등록
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = GetSafeHwnd();
        if (::TrackMouseEvent(&tme))
        {
            m_hover = true;
            Invalidate(FALSE);
        }
    }
    CButton::OnMouseMove(nFlags, point);
}

void CCreamButton::OnMouseLeave()
{
    m_hover = false;
    Invalidate(FALSE);
    CButton::OnMouseLeave();
}

void CCreamButton::OnLButtonDblClk(UINT nFlags, CPoint point)
{
    // Owner Draw 버튼은 빠르게 두 번 누르면 두 번째 클릭이 BN_CLICKED 대신 BN_DOUBLECLICKED 가 된다.
    // 실행 취소를 연달아 누를 때 클릭이 빠지지 않도록 더블클릭을 일반 클릭으로 바꿔 준다.
    SendMessage(WM_LBUTTONDOWN, nFlags, MAKELPARAM(point.x, point.y));
}

void CCreamButton::OnEnable(BOOL bEnable)
{
    // 비활성 창은 WM_MOUSELEAVE 를 받지 못하므로, 비활성화될 때 마우스 올림 상태를 지운다
    if (!bEnable)
        m_hover = false;
    CButton::OnEnable(bEnable);
}

BOOL CCreamButton::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;    // DrawItem 이 전체를 그리므로 배경을 지우지 않는다 (깜빡임 방지)
}
