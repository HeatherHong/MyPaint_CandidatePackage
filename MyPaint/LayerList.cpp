#include "pch.h"
#include "LayerList.h"
#include "UiTheme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CLayerList, CListBox)
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONDBLCLK()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

BOOL CLayerList::CreateList(CWnd* parent, UINT id)
{
    const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                        LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT;
    return Create(style, CRect(0, 0, 10, 10), parent, id);
}

void CLayerList::SetMetrics(int rowHeight, int eyeWidth, int thumbWidth, int thumbHeight)
{
    m_rowHeight = rowHeight;
    m_eyeWidth = eyeWidth;
    m_thumbWidth = thumbWidth;
    m_thumbHeight = thumbHeight;
    if (GetSafeHwnd())
    {
        SetItemHeight(0, static_cast<UINT>(rowHeight));     // LBS_OWNERDRAWFIXED: 모든 줄의 높이
        Invalidate();
    }
}

int CLayerList::LayerFromItem(int item) const
{
    return m_doc ? m_doc->LayerCount() - 1 - item : -1;
}

int CLayerList::ItemFromLayer(int layer) const
{
    return m_doc ? m_doc->LayerCount() - 1 - layer : -1;
}

void CLayerList::Refresh()
{
    if (!m_doc || !GetSafeHwnd())
        return;

    const int count = m_doc->LayerCount();
    bool rebuild = GetCount() != count;
    for (int item = 0; !rebuild && item < count; ++item)
    {
        CString text;
        GetText(item, text);
        if (text != m_doc->LayerName(LayerFromItem(item)))
            rebuild = true;                 // 순서가 바뀌었다
    }

    if (rebuild)
    {
        SetRedraw(FALSE);
        ResetContent();
        for (int item = 0; item < count; ++item)
            AddString(m_doc->LayerName(LayerFromItem(item)));   // 글자는 접근성(화면 낭독기)용, 실제 표시는 DrawItem
        SetRedraw(TRUE);
    }

    SetCurSel(ItemFromLayer(m_doc->ActiveLayer()));
    Invalidate(rebuild ? TRUE : FALSE);     // 미리보기 · 불투명도 · 눈 아이콘을 다시 그린다
}

void CLayerList::MeasureItem(LPMEASUREITEMSTRUCT lpMeasureItemStruct)
{
    lpMeasureItemStruct->itemHeight = static_cast<UINT>(m_rowHeight);
}

BOOL CLayerList::OnEraseBkgnd(CDC* pDC)
{
    // 줄이 없는 아래쪽 빈 곳도 크림색으로 (줄은 DrawItem 이 덮어 그린다)
    CRect rc;
    GetClientRect(&rc);
    pDC->FillSolidRect(&rc, Theme::Window);
    return TRUE;
}

void CLayerList::DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    if (!m_doc || lpDrawItemStruct->itemID == static_cast<UINT>(-1))
        return;     // 목록이 비어 있을 때 포커스 표시용 호출

    const int layer = LayerFromItem(static_cast<int>(lpDrawItemStruct->itemID));
    if (!m_doc->IsValidLayer(layer))
        return;

    CDC* target = CDC::FromHandle(lpDrawItemStruct->hDC);
    const CRect rc(lpDrawItemStruct->rcItem);
    const int w = rc.Width();
    const int h = rc.Height();
    if (w <= 0 || h <= 0)
        return;

    const bool selected = (lpDrawItemStruct->itemState & ODS_SELECTED) != 0;
    const bool visible = m_doc->IsLayerVisible(layer);

    CDC mem;
    mem.CreateCompatibleDC(target);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(target, w, h);
    CBitmap* oldBitmap = mem.SelectObject(&bitmap);
    mem.FillSolidRect(0, 0, w, h, Theme::Window);

    {
        Gdiplus::Graphics g(mem.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        // 선택된 줄: 캐러멜색 둥근 바탕 (다른 "선택됨" 표시와 같은 색)
        if (selected)
        {
            const Gdiplus::RectF row(1.5f, 1.5f, static_cast<Gdiplus::REAL>(w) - 3.0f, static_cast<Gdiplus::REAL>(h) - 3.0f);
            Theme::FillRoundRect(g, row, static_cast<Gdiplus::REAL>(h) / 4.0f, Theme::ToColor(Theme::Accent));
        }

        // 눈 아이콘: 보이면 진한 눈, 숨기면 흐린 눈 + 사선
        const Gdiplus::REAL k = static_cast<Gdiplus::REAL>(m_eyeWidth) / 32.0f;    // DPI 배율
        const Gdiplus::REAL ex = static_cast<Gdiplus::REAL>(m_eyeWidth) / 2.0f;
        const Gdiplus::REAL ey = static_cast<Gdiplus::REAL>(h) / 2.0f;
        const Gdiplus::Color eyeColor = Theme::ToColor(visible ? Theme::TextStrong : Theme::TextDisabled);
        Gdiplus::Pen pen(eyeColor, 1.6f * k);
        g.DrawEllipse(&pen, ex - 8.0f * k, ey - 5.0f * k, 16.0f * k, 10.0f * k);
        if (visible)
            Theme::FillCircle(g, ex, ey, 2.6f * k, eyeColor);
        else
            g.DrawLine(&pen, ex - 8.0f * k, ey + 6.0f * k, ex + 8.0f * k, ey - 6.0f * k);
    }

    // 미리보기: 문서 비율을 유지해서 칸 안에 맞춘다
    const int docW = m_doc->Width();
    const int docH = m_doc->Height();
    int thumbW = m_thumbWidth;
    int thumbH = m_thumbHeight;
    if (docW > 0 && docH > 0)
    {
        if (static_cast<long long>(docW) * m_thumbHeight > static_cast<long long>(docH) * m_thumbWidth)
            thumbH = static_cast<int>(static_cast<long long>(docH) * m_thumbWidth / docW);
        else
            thumbW = static_cast<int>(static_cast<long long>(docW) * m_thumbHeight / docH);
    }
    thumbW = thumbW < 1 ? 1 : thumbW;
    thumbH = thumbH < 1 ? 1 : thumbH;
    const int thumbX = m_eyeWidth + (m_thumbWidth - thumbW) / 2;
    const int thumbY = (h - thumbH) / 2;

    std::vector<uint32_t> pixels;
    m_doc->LayerThumbnail(layer, thumbW, thumbH, pixels);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = thumbW;
    bmi.bmiHeader.biHeight = -thumbH;       // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    ::SetDIBitsToDevice(mem.GetSafeHdc(), thumbX, thumbY, static_cast<DWORD>(thumbW), static_cast<DWORD>(thumbH),
                        0, 0, 0, static_cast<UINT>(thumbH), pixels.data(), &bmi, DIB_RGB_COLORS);
    CBrush frame(Theme::ButtonBorder);
    CRect frameRect(thumbX - 1, thumbY - 1, thumbX + thumbW + 1, thumbY + thumbH + 1);
    mem.FrameRect(&frameRect, &frame);

    // 글자: 이름(왼쪽)과 불투명도(오른쪽)
    CFont* font = GetFont();
    CFont* oldFont = font ? mem.SelectObject(font) : nullptr;
    mem.SetBkMode(TRANSPARENT);

    const int margin = h / 4;
    const int textLeft = m_eyeWidth + m_thumbWidth + margin;
    CString opacity;
    opacity.Format(_T("%d%%"), m_doc->LayerOpacity(layer));
    CRect opacityRect(textLeft, 0, w - margin, h);
    mem.SetTextColor(selected ? Theme::TextStrong : Theme::Text);
    mem.DrawText(opacity, &opacityRect, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    const CSize opacitySize = mem.GetTextExtent(opacity);
    CRect nameRect(textLeft, 0, w - margin - opacitySize.cx - margin, h);
    mem.SetTextColor(visible ? Theme::TextStrong : Theme::TextDisabled);
    mem.DrawText(m_doc->LayerName(layer), &nameRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (oldFont)
        mem.SelectObject(oldFont);

    target->BitBlt(rc.left, rc.top, w, h, &mem, 0, 0, SRCCOPY);
    mem.SelectObject(oldBitmap);
}

bool CLayerList::HandleEyeClick(CPoint point)
{
    if (!m_doc || point.x >= m_eyeWidth)
        return false;
    BOOL outside = TRUE;
    const UINT item = ItemFromPoint(point, outside);
    if (outside || static_cast<int>(item) >= GetCount())
        return false;
    CWnd* parent = GetParent();
    if (parent)
        parent->SendMessage(WM_LAYERLIST_TOGGLE, static_cast<WPARAM>(LayerFromItem(static_cast<int>(item))));
    return true;
}

void CLayerList::OnLButtonDown(UINT nFlags, CPoint point)
{
    if (HandleEyeClick(point))
        return;         // 눈 아이콘: 선택은 바꾸지 않고 보이기/숨기기만
    CListBox::OnLButtonDown(nFlags, point);
}

void CLayerList::OnLButtonDblClk(UINT nFlags, CPoint point)
{
    // 눈 아이콘을 빠르게 두 번 누르면 두 번째 클릭이 더블클릭으로 오므로 같은 처리를 한다
    if (HandleEyeClick(point))
        return;
    CListBox::OnLButtonDblClk(nFlags, point);
}
