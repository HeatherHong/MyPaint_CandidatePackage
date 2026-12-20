#include "pch.h"
#include "Canvas.h"
#include "UiTheme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
constexpr int kPad = 16;             // 캔버스 둘레의 여백 (px) — 종이 카드와 그림자가 들어갈 자리
constexpr int kMat = 6;              // 그림을 감싸는 종이 카드의 테두리 폭 (px)
constexpr float kCardRadius = 10.0f; // 종이 카드의 모서리 반지름
constexpr size_t kMaxUndo = 30;      // 실행 취소 최대 단계
constexpr int kLineStep = 30;        // 스크롤 한 칸 (px)

// 확대 단계 (Ctrl+휠, 확대/축소 버튼)
const double kZoomLevels[] = { 0.125, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0 };
constexpr int kZoomLevelCount = static_cast<int>(sizeof(kZoomLevels) / sizeof(kZoomLevels[0]));

double ClampZoom(double zoom)
{
    return zoom < kZoomLevels[0] ? kZoomLevels[0] : (zoom > kZoomLevels[kZoomLevelCount - 1] ? kZoomLevels[kZoomLevelCount - 1] : zoom);
}

double NextZoomLevel(double current, bool zoomIn)
{
    if (zoomIn)
    {
        for (int i = 0; i < kZoomLevelCount; ++i)
        {
            if (kZoomLevels[i] > current * 1.001)
                return kZoomLevels[i];
        }
        return kZoomLevels[kZoomLevelCount - 1];
    }
    for (int i = kZoomLevelCount - 1; i >= 0; --i)
    {
        if (kZoomLevels[i] < current * 0.999)
            return kZoomLevels[i];
    }
    return kZoomLevels[0];
}

const COLORREF kEraserColor = RGB(255, 255, 255);   // 문서 배경(흰색)과 같은 색

int ClampInt(int v, int lo, int hi)
{
    if (hi < lo)
        hi = lo;
    return v < lo ? lo : (v > hi ? hi : v);
}

bool IsFreehand(Tool tool)
{
    return tool == Tool::Pencil || tool == Tool::Brush || tool == Tool::Eraser;
}

bool IsShape(Tool tool)
{
    return tool == Tool::Line || tool == Tool::Rect || tool == Tool::Ellipse;
}

// 선분 하나를 그린다. 시작점 == 끝점(클릭만 한 경우)이면 점을 찍는다.
void DrawSegment(HDC hdc, CPoint a, CPoint b, COLORREF color, int width)
{
    if (width <= 1)
    {
        HPEN pen = ::CreatePen(PS_SOLID, 1, color);
        HGDIOBJ oldPen = ::SelectObject(hdc, pen);
        ::MoveToEx(hdc, a.x, a.y, nullptr);
        ::LineTo(hdc, b.x, b.y);
        ::SelectObject(hdc, oldPen);
        ::DeleteObject(pen);
        ::SetPixelV(hdc, b.x, b.y, color);   // LineTo 는 끝점 픽셀을 그리지 않으므로 직접 찍는다
        return;
    }

    if (a == b)
    {
        // 두꺼운 펜으로 길이 0 인 선은 그려지지 않으므로 채워진 원으로 점을 찍는다
        HBRUSH brush = ::CreateSolidBrush(color);
        HGDIOBJ oldBrush = ::SelectObject(hdc, brush);
        HGDIOBJ oldPen = ::SelectObject(hdc, ::GetStockObject(NULL_PEN));
        const int r = width / 2;
        ::Ellipse(hdc, a.x - r, a.y - r, a.x - r + width + 1, a.y - r + width + 1);
        ::SelectObject(hdc, oldPen);
        ::SelectObject(hdc, oldBrush);
        ::DeleteObject(brush);
        return;
    }

    // 끝이 둥근 펜: 짧은 선분을 이어 그려도 이음새가 자연스럽다
    LOGBRUSH lb{};
    lb.lbStyle = BS_SOLID;
    lb.lbColor = color;
    HPEN pen = ::ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND,
                              static_cast<DWORD>(width), &lb, 0, nullptr);
    HGDIOBJ oldPen = ::SelectObject(hdc, pen);
    ::MoveToEx(hdc, a.x, a.y, nullptr);
    ::LineTo(hdc, b.x, b.y);
    ::SelectObject(hdc, oldPen);
    ::DeleteObject(pen);
}

// 직선/사각형/원 하나를 그린다 (a, b 는 드래그의 두 끝점)
void DrawShape(HDC hdc, Tool tool, CPoint a, CPoint b, COLORREF color, int width)
{
    if (tool == Tool::Line)
    {
        DrawSegment(hdc, a, b, color, width);
        return;
    }

    CRect r(a, b);
    r.NormalizeRect();
    r.right += 1;     // GDI 의 사각형은 오른쪽/아래 경계를 포함하지 않으므로 끝점까지 포함시킨다
    r.bottom += 1;

    // PS_INSIDEFRAME: 두꺼운 선이 사각형 바깥으로 삐져나가지 않게 한다
    HPEN pen = ::CreatePen(PS_INSIDEFRAME, width, color);
    HGDIOBJ oldPen = ::SelectObject(hdc, pen);
    HGDIOBJ oldBrush = ::SelectObject(hdc, ::GetStockObject(NULL_BRUSH));
    if (tool == Tool::Rect)
        ::Rectangle(hdc, r.left, r.top, r.right, r.bottom);
    else
        ::Ellipse(hdc, r.left, r.top, r.right, r.bottom);
    ::SelectObject(hdc, oldBrush);
    ::SelectObject(hdc, oldPen);
    ::DeleteObject(pen);
}

// Shift 를 누른 상태의 보정: 사각형/원은 정사각형/정원, 직선은 수평·수직·45°
CPoint ConstrainPoint(Tool tool, CPoint start, CPoint pt)
{
    const int dx = pt.x - start.x;
    const int dy = pt.y - start.y;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;

    if (tool == Tool::Line)
    {
        if (adx > ady * 2)
            return CPoint(pt.x, start.y);           // 수평
        if (ady > adx * 2)
            return CPoint(start.x, pt.y);           // 수직
    }
    const int side = adx > ady ? adx : ady;          // 45° 또는 정사각형
    return CPoint(start.x + (dx < 0 ? -side : side), start.y + (dy < 0 ? -side : side));
}
}

BEGIN_MESSAGE_MAP(CCanvas, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
    ON_WM_HSCROLL()
    ON_WM_VSCROLL()
    ON_WM_MOUSEWHEEL()
END_MESSAGE_MAP()

// -----------------------------------------------------------------------------
// 생성 / 문서
// -----------------------------------------------------------------------------

BOOL CCanvas::CreateCanvas(CWnd* parent, UINT id)
{
    LPCTSTR className = AfxRegisterWndClass(0, ::LoadCursor(nullptr, IDC_CROSS));
    if (!CWnd::CreateEx(0, className, _T(""),
                        WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL | WS_CLIPSIBLINGS,
                        CRect(0, 0, 100, 100), parent, id))
    {
        return FALSE;
    }
    UpdateScrollBars();
    return TRUE;
}

bool CCanvas::NewDocument(int width, int height)
{
    CancelDrag();
    if (!m_doc.Create(width, height))
        return false;
    m_undo.clear();
    m_redo.clear();
    m_modified = false;
    m_coalesceOpacityLayer = -1;
    m_scrollX = m_scrollY = 0;
    m_zoom = 1.0;
    OnDocumentChanged();
    NotifyParent(WM_CANVAS_CHANGED);
    NotifyParent(WM_CANVAS_ZOOMED);
    return true;
}

bool CCanvas::OpenImage(LPCTSTR path)
{
    CancelDrag();
    if (!m_doc.OpenImage(path))
        return false;
    m_undo.clear();
    m_redo.clear();
    m_modified = false;
    m_coalesceOpacityLayer = -1;
    m_scrollX = m_scrollY = 0;
    m_zoom = 1.0;
    OnDocumentChanged();
    NotifyParent(WM_CANVAS_CHANGED);

    // 창보다 큰 사진은 처음에 전체가 보이도록 줄여서 보여 준다
    if (GetSafeHwnd())
    {
        CRect rc;
        GetClientRect(&rc);
        if (ExtentWidth() > rc.Width() || ExtentHeight() > rc.Height())
            ZoomToFit();
    }
    NotifyParent(WM_CANVAS_ZOOMED);
    return true;
}

HRESULT CCanvas::SaveImage(LPCTSTR path) const
{
    return m_doc.SaveImage(path);
}

// 문서 크기가 바뀌었을 수 있으므로 대칭 중심과 스크롤 범위를 다시 맞추고, 화면 합성을 새로 한다
void CCanvas::OnDocumentChanged()
{
    m_symmetry.SetCenter(CPoint(m_doc.Width() / 2, m_doc.Height() / 2));
    MarkAllDirty();
    if (GetSafeHwnd())
    {
        UpdateScrollBars();
        Invalidate(FALSE);
    }
}

void CCanvas::NotifyParent(UINT message, WPARAM wParam, LPARAM lParam, bool post)
{
    if (!GetSafeHwnd())
        return;
    CWnd* parent = GetParent();
    if (!parent)
        return;
    if (post)
        parent->PostMessage(message, wParam, lParam);
    else
        parent->SendMessage(message, wParam, lParam);
}

// -----------------------------------------------------------------------------
// 실행 취소 / 다시 실행  (문서 상태 방식, 바뀌지 않은 레이어의 픽셀은 공유)
// -----------------------------------------------------------------------------

void CCanvas::PushUndo()
{
    PushUndoState(m_doc.CaptureState());
}

void CCanvas::PushUndoState(CLayeredDoc::State&& state)
{
    m_undo.push_back(std::move(state));
    if (m_undo.size() > kMaxUndo)
        m_undo.pop_front();          // 가장 오래된 단계부터 버린다
    m_redo.clear();                  // 새 작업을 하면 다시 실행 기록은 무효
    m_coalesceOpacityLayer = -1;     // 다른 작업이 끼어들면 불투명도 묶기도 끝난다
}

void CCanvas::Undo()
{
    if (m_dragging || m_undo.empty())
        return;
    m_redo.push_back(m_doc.CaptureState());
    if (!m_doc.RestoreState(m_undo.back()))
    {
        m_redo.pop_back();
        return;
    }
    m_undo.pop_back();
    m_modified = true;
    m_coalesceOpacityLayer = -1;
    OnDocumentChanged();
    NotifyParent(WM_CANVAS_CHANGED);
}

void CCanvas::Redo()
{
    if (m_dragging || m_redo.empty())
        return;
    m_undo.push_back(m_doc.CaptureState());
    if (!m_doc.RestoreState(m_redo.back()))
    {
        m_undo.pop_back();
        return;
    }
    m_redo.pop_back();
    m_modified = true;
    m_coalesceOpacityLayer = -1;
    OnDocumentChanged();
    NotifyParent(WM_CANVAS_CHANGED);
}

// -----------------------------------------------------------------------------
// 레이어
//  공통 순서: 그리던 것 확정 → 바꾸기 전 상태 저장 → 바꾸기 → 성공했을 때만 실행 취소 기록에 넣기
// -----------------------------------------------------------------------------

void CCanvas::OnLayersChanged()
{
    m_modified = true;
    MarkAllDirty();
    Invalidate(FALSE);
    NotifyParent(WM_CANVAS_CHANGED);
}

void CCanvas::SelectLayer(int index)
{
    if (!m_doc.IsValidLayer(index) || index == m_doc.ActiveLayer())
        return;
    CancelDrag();
    m_doc.SetActiveLayer(index);     // 선택만 바꾸는 것은 그림을 바꾸지 않으므로 실행 취소 기록에 넣지 않는다
    m_coalesceOpacityLayer = -1;
    NotifyParent(WM_CANVAS_CHANGED);
}

void CCanvas::AddLayer()
{
    CancelDrag();
    CLayeredDoc::State before = m_doc.CaptureState();
    if (!m_doc.AddLayer())
        return;
    PushUndoState(std::move(before));
    OnLayersChanged();
}

void CCanvas::DeleteLayer()
{
    CancelDrag();
    CLayeredDoc::State before = m_doc.CaptureState();
    if (!m_doc.DeleteLayer())
        return;
    PushUndoState(std::move(before));
    OnLayersChanged();
}

void CCanvas::MoveLayer(int delta)
{
    CancelDrag();
    CLayeredDoc::State before = m_doc.CaptureState();
    if (!m_doc.MoveLayer(delta))
        return;
    PushUndoState(std::move(before));
    OnLayersChanged();
}

void CCanvas::MergeLayerDown()
{
    CancelDrag();
    CLayeredDoc::State before = m_doc.CaptureState();
    if (!m_doc.MergeDown())
        return;
    PushUndoState(std::move(before));
    OnLayersChanged();
}

void CCanvas::SetLayerVisible(int index, bool visible)
{
    if (!m_doc.IsValidLayer(index) || m_doc.IsLayerVisible(index) == visible)
        return;
    CancelDrag();
    PushUndo();
    m_doc.SetLayerVisible(index, visible);
    OnLayersChanged();
}

void CCanvas::SetLayerOpacity(int index, int opacity)
{
    opacity = ClampInt(opacity, 0, 100);
    if (!m_doc.IsValidLayer(index) || m_doc.LayerOpacity(index) == opacity)
        return;
    if (m_coalesceOpacityLayer != index)
    {
        // 슬라이더를 끄는 동안 값이 수십 번 바뀌어도 실행 취소는 한 단계만 남긴다
        CancelDrag();
        PushUndo();
        m_coalesceOpacityLayer = index;
    }
    m_doc.SetLayerOpacity(index, opacity);
    OnLayersChanged();
}

void CCanvas::EndLayerEdit()
{
    m_coalesceOpacityLayer = -1;
}

// -----------------------------------------------------------------------------
// 도구 설정
// -----------------------------------------------------------------------------

void CCanvas::SetTool(Tool tool)
{
    CancelDrag();
    m_tool = tool;
}

void CCanvas::SetSymmetry(SymmetryMode mode)
{
    CancelDrag();
    m_symmetry.SetMode(mode);
    if (GetSafeHwnd())
        Invalidate(FALSE);           // 가이드 선을 다시 그린다
}

int CCanvas::ToolWidth() const
{
    switch (m_tool)
    {
    case Tool::Pencil: return 1;
    case Tool::Eraser: return m_penWidth * 2 < 4 ? 4 : m_penWidth * 2;   // 지우개는 조금 크게
    default:           return m_penWidth;
    }
}

COLORREF CCanvas::ToolColor() const
{
    return m_tool == Tool::Eraser ? kEraserColor : m_color;
}

COLORREF CCanvas::MaskColor() const
{
    // 지우개: 배경 레이어에서는 흰색으로 칠하고(마스크 유지), 다른 레이어에서는 투명하게 만든다(마스크 지움)
    if (m_tool == Tool::Eraser && !m_doc.IsActiveBackground())
        return RGB(0, 0, 0);
    return RGB(255, 255, 255);
}

bool CCanvas::CanDrawOnActiveLayer() const
{
    if (m_doc.IsActiveVisible())
        return true;
    ::MessageBeep(MB_ICONWARNING);   // 숨긴 레이어에 그리면 결과가 보이지 않으므로 막는다
    return false;
}

// -----------------------------------------------------------------------------
// 좌표 / 스크롤
// -----------------------------------------------------------------------------

// 문서 (0,0) 이 화면의 어디에 오는지.
// 창이 문서보다 크면 가운데에 놓고 (책상 위의 종이처럼), 작으면 스크롤 위치를 따른다.
CPoint CCanvas::DocOrigin() const
{
    CRect rc;
    GetClientRect(&rc);
    const int x = ExtentWidth() <= rc.Width() ? (rc.Width() - ZoomedWidth()) / 2 : kPad - m_scrollX;
    const int y = ExtentHeight() <= rc.Height() ? (rc.Height() - ZoomedHeight()) / 2 : kPad - m_scrollY;
    return CPoint(x, y);
}

int CCanvas::ZoomedWidth() const
{
    return static_cast<int>(std::lround(m_doc.Width() * m_zoom));
}

int CCanvas::ZoomedHeight() const
{
    return static_cast<int>(std::lround(m_doc.Height() * m_zoom));
}

CPoint CCanvas::ClientToDoc(CPoint client) const
{
    const CPoint origin = DocOrigin();
    // 확대했을 때 화면의 여러 픽셀이 문서의 한 픽셀이 된다.
    // 그릴 때 문서 픽셀 i 는 화면 [lround(i×비율), lround((i+1)×비율)) 에 놓이므로, 같은 반올림 규칙으로 되돌린다
    // (100%, 200% 같은 정수 비율이 아닌 "맞춤" 비율에서도 경계가 1px 어긋나지 않게)
    auto toDoc = [this](int offset) {
        int i = static_cast<int>(std::floor(offset / m_zoom));
        if (std::lround((i + 1) * m_zoom) <= offset)
            ++i;
        else if (std::lround(i * m_zoom) > offset)
            --i;
        return i;
    };
    return CPoint(toDoc(client.x - origin.x), toDoc(client.y - origin.y));
}

bool CCanvas::ColorAtScreenPoint(CPoint screen, COLORREF& color) const
{
    if (!GetSafeHwnd())
        return false;
    CPoint client = screen;
    ScreenToClient(&client);
    CRect rc;
    GetClientRect(&rc);
    if (!rc.PtInRect(client))
        return false;                // 스크롤 막대 위나 캔버스 창 밖
    const CPoint pt = ClientToDoc(client);
    if (!m_doc.Contains(pt.x, pt.y))
        return false;
    // 화면 픽셀이 아니라 레이어 합성 색을 읽는다 (대칭 가이드 선이나 체크무늬가 섞이지 않게)
    color = m_doc.GetVisibleColor(pt.x, pt.y);
    return true;
}

// -----------------------------------------------------------------------------
// 확대 / 축소
// -----------------------------------------------------------------------------

void CCanvas::ZoomAround(double zoom, CPoint anchor)
{
    zoom = ClampZoom(zoom);
    if (!GetSafeHwnd())
    {
        m_zoom = zoom;
        return;
    }
    if (std::fabs(zoom - m_zoom) < 1e-9)
        return;

    // anchor 아래에 있던 문서 위치(소수)를 기억했다가, 확대 뒤에도 같은 자리에 오도록 스크롤을 맞춘다
    const CPoint origin = DocOrigin();
    const double docX = (anchor.x - origin.x) / m_zoom;
    const double docY = (anchor.y - origin.y) / m_zoom;
    m_zoom = zoom;
    const double newOriginX = anchor.x - docX * m_zoom;
    const double newOriginY = anchor.y - docY * m_zoom;
    ScrollTo(static_cast<int>(std::lround(kPad - newOriginX)), static_cast<int>(std::lround(kPad - newOriginY)));  // 범위 밖이면 여기서 잘린다
    NotifyParent(WM_CANVAS_ZOOMED);
}

void CCanvas::SetZoom(double zoom)
{
    if (!GetSafeHwnd())
    {
        m_zoom = ClampZoom(zoom);
        return;
    }
    CRect rc;
    GetClientRect(&rc);
    ZoomAround(zoom, rc.CenterPoint());
}

void CCanvas::ZoomIn()
{
    SetZoom(NextZoomLevel(m_zoom, true));
}

void CCanvas::ZoomOut()
{
    SetZoom(NextZoomLevel(m_zoom, false));
}

void CCanvas::ZoomToFit()
{
    if (!GetSafeHwnd() || m_doc.Width() <= 0 || m_doc.Height() <= 0)
        return;
    CRect rc;
    GetClientRect(&rc);
    const double availW = rc.Width() - (kPad + kMat) * 2.0;
    const double availH = rc.Height() - (kPad + kMat) * 2.0;
    if (availW <= 0.0 || availH <= 0.0)
        return;
    const double byWidth = availW / m_doc.Width();
    const double byHeight = availH / m_doc.Height();
    m_zoom = ClampZoom(byWidth < byHeight ? byWidth : byHeight);
    m_scrollX = m_scrollY = 0;
    UpdateScrollBars();
    Invalidate(FALSE);
    NotifyParent(WM_CANVAS_ZOOMED);
}

int CCanvas::ExtentWidth() const
{
    return ZoomedWidth() + kPad * 2;
}

int CCanvas::ExtentHeight() const
{
    return ZoomedHeight() + kPad * 2;
}

void CCanvas::UpdateScrollBars()
{
    if (!GetSafeHwnd())
        return;

    CRect rc;
    GetClientRect(&rc);
    m_scrollX = ClampInt(m_scrollX, 0, ExtentWidth() - rc.Width());
    m_scrollY = ClampInt(m_scrollY, 0, ExtentHeight() - rc.Height());

    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;

    si.nMin = 0;
    si.nMax = ExtentWidth() - 1;
    si.nPage = static_cast<UINT>(rc.Width());
    si.nPos = m_scrollX;
    SetScrollInfo(SB_HORZ, &si, TRUE);

    si.nMax = ExtentHeight() - 1;
    si.nPage = static_cast<UINT>(rc.Height());
    si.nPos = m_scrollY;
    SetScrollInfo(SB_VERT, &si, TRUE);
}

void CCanvas::ScrollTo(int x, int y)
{
    m_scrollX = x;
    m_scrollY = y;
    UpdateScrollBars();              // 범위 밖이면 여기서 잘라 낸다
    Invalidate(FALSE);
}

int CCanvas::GetTrackPos(int bar)
{
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    GetScrollInfo(bar, &si, SIF_TRACKPOS);
    return si.nTrackPos;
}

void CCanvas::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    UpdateScrollBars();
    Invalidate(FALSE);
}

void CCanvas::OnHScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    CRect rc;
    GetClientRect(&rc);
    int pos = m_scrollX;
    switch (nSBCode)
    {
    case SB_LINELEFT:      pos -= kLineStep; break;
    case SB_LINERIGHT:     pos += kLineStep; break;
    case SB_PAGELEFT:      pos -= rc.Width(); break;
    case SB_PAGERIGHT:     pos += rc.Width(); break;
    case SB_LEFT:          pos = 0; break;
    case SB_RIGHT:         pos = ExtentWidth(); break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: pos = GetTrackPos(SB_HORZ); break;
    default: return;
    }
    ScrollTo(pos, m_scrollY);
}

void CCanvas::OnVScroll(UINT nSBCode, UINT /*nPos*/, CScrollBar* /*pScrollBar*/)
{
    CRect rc;
    GetClientRect(&rc);
    int pos = m_scrollY;
    switch (nSBCode)
    {
    case SB_LINEUP:        pos -= kLineStep; break;
    case SB_LINEDOWN:      pos += kLineStep; break;
    case SB_PAGEUP:        pos -= rc.Height(); break;
    case SB_PAGEDOWN:      pos += rc.Height(); break;
    case SB_TOP:           pos = 0; break;
    case SB_BOTTOM:        pos = ExtentHeight(); break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: pos = GetTrackPos(SB_VERT); break;
    default: return;
    }
    ScrollTo(m_scrollX, pos);
}

BOOL CCanvas::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
    if (nFlags & MK_CONTROL)
    {
        // Ctrl + 휠: 마우스가 가리키는 곳을 중심으로 확대/축소
        CPoint client = pt;          // WM_MOUSEWHEEL 의 좌표는 화면 좌표
        ScreenToClient(&client);
        ZoomAround(NextZoomLevel(m_zoom, zDelta > 0), client);
        return TRUE;
    }

    const int step = -zDelta * kLineStep * 3 / WHEEL_DELTA;
    if (nFlags & MK_SHIFT)
        ScrollTo(m_scrollX + step, m_scrollY);       // Shift + 휠 = 가로 스크롤
    else
        ScrollTo(m_scrollX, m_scrollY + step);
    return TRUE;
}

// -----------------------------------------------------------------------------
// 그리기 (대칭 적용)
// -----------------------------------------------------------------------------

void CCanvas::DrawStroke(CPoint from, CPoint to)
{
    const COLORREF color = ToolColor();
    const COLORREF mask = MaskColor();
    const int width = ToolWidth();
    const int margin = width / 2 + 2;
    for (int i = 0; i < m_symmetry.Count(); ++i)
    {
        const CPoint a = m_symmetry.Apply(i, from);
        const CPoint b = m_symmetry.Apply(i, to);
        DrawSegment(m_doc.ActiveColorHdc(), a, b, color, width);   // 색
        DrawSegment(m_doc.ActiveMaskHdc(), a, b, mask, width);     // 칠한 자리 표시

        CRect changed(a, b);
        changed.NormalizeRect();
        changed.InflateRect(margin, margin);
        MarkDirty(changed);          // 바뀐 부분만 다시 합성한다
    }
    m_doc.MarkActiveChanged();
}

void CCanvas::DrawShapeWithSymmetry(HDC hdc, CPoint a, CPoint b, COLORREF color) const
{
    for (int i = 0; i < m_symmetry.Count(); ++i)
        DrawShape(hdc, m_tool, m_symmetry.Apply(i, a), m_symmetry.Apply(i, b), color, ToolWidth());
}

// 대칭 축을 점선으로 표시한다 (화면에만 그리고, 그림 파일에는 저장되지 않는다)
void CCanvas::DrawGuides(HDC hdc) const
{
    const SymmetryMode mode = m_symmetry.Mode();
    if (mode == SymmetryMode::None)
        return;

    const CPoint c = m_symmetry.Center();
    const int w = m_doc.Width();
    const int h = m_doc.Height();
    const int len = w > h ? w : h;

    HPEN pen = ::CreatePen(PS_DOT, 0, Theme::Guide);    // 두께 0 = 확대해도 항상 1px 점선
    HGDIOBJ oldPen = ::SelectObject(hdc, pen);
    const int oldBkMode = ::SetBkMode(hdc, TRANSPARENT);

    auto line = [hdc](int x1, int y1, int x2, int y2) {
        ::MoveToEx(hdc, x1, y1, nullptr);
        ::LineTo(hdc, x2, y2);
    };

    if (mode == SymmetryMode::Vertical || mode == SymmetryMode::Quad || mode == SymmetryMode::Kaleido8)
        line(c.x, 0, c.x, h);
    if (mode == SymmetryMode::Horizontal || mode == SymmetryMode::Quad || mode == SymmetryMode::Kaleido8)
        line(0, c.y, w, c.y);
    if (mode == SymmetryMode::Kaleido8)
    {
        line(c.x - len, c.y - len, c.x + len, c.y + len);
        line(c.x - len, c.y + len, c.x + len, c.y - len);
    }

    ::SetBkMode(hdc, oldBkMode);
    ::SelectObject(hdc, oldPen);
    ::DeleteObject(pen);
}

// -----------------------------------------------------------------------------
// 화면 표시 (더블 버퍼)
// -----------------------------------------------------------------------------

void CCanvas::MarkDirty(const CRect& rect)
{
    CRect merged;
    merged.UnionRect(&m_dirty, &rect);
    m_dirty = merged;
}

void CCanvas::MarkAllDirty()
{
    m_dirty.SetRect(0, 0, m_doc.Width(), m_doc.Height());
}

void CCanvas::UpdateView()
{
    if (!m_view.IsValid() || m_view.Width() != m_doc.Width() || m_view.Height() != m_doc.Height())
    {
        if (!m_view.Create(m_doc.Width(), m_doc.Height()))
            return;
        MarkAllDirty();
    }
    if (!m_dirty.IsRectEmpty())
    {
        m_doc.Composite(m_view, m_dirty, true);
        m_dirty.SetRectEmpty();
    }
}

BOOL CCanvas::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;    // 배경은 OnPaint 에서 한 번에 그리므로 지우지 않는다 (깜빡임 방지)
}

void CCanvas::OnPaint()
{
    CPaintDC dc(this);

    CRect rc;
    GetClientRect(&rc);
    if (rc.IsRectEmpty())
        return;

    UpdateView();    // 바뀐 레이어 영역만 다시 합성

    // 1) 화면 크기의 메모리 비트맵을 만든다
    CDC mem;
    mem.CreateCompatibleDC(&dc);
    CBitmap backBuffer;
    backBuffer.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height());
    CBitmap* oldBitmap = mem.SelectObject(&backBuffer);
    HDC hdc = mem.GetSafeHdc();

    // 2) 작업 영역 배경 + 종이 카드(둥근 모서리, 옅은 그림자) + 합성된 그림
    mem.FillSolidRect(&rc, Theme::Workspace);
    const CPoint origin = DocOrigin();
    const int w = m_doc.Width();
    const int h = m_doc.Height();
    const int zw = ZoomedWidth();       // 화면에 보이는 그림 크기
    const int zh = ZoomedHeight();
    {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const Gdiplus::RectF card(static_cast<Gdiplus::REAL>(origin.x - kMat), static_cast<Gdiplus::REAL>(origin.y - kMat),
                                  static_cast<Gdiplus::REAL>(zw + kMat * 2), static_cast<Gdiplus::REAL>(zh + kMat * 2));

        // 아래로 살짝 내려간 반투명 층을 몇 겹 겹쳐서 부드러운 그림자를 만든다
        for (int i = 4; i >= 1; --i)
        {
            Gdiplus::RectF shadow = card;
            shadow.Inflate(static_cast<Gdiplus::REAL>(i), static_cast<Gdiplus::REAL>(i));
            shadow.Offset(0.0f, 3.0f);
            Theme::FillRoundRect(g, shadow, kCardRadius + static_cast<float>(i), Theme::ToColor(Theme::Shadow, 12));
        }
        Theme::FillRoundRect(g, card, kCardRadius, Theme::ToColor(Theme::Paper));
        Gdiplus::RectF edge = card;
        edge.Inflate(-0.5f, -0.5f);
        Theme::DrawRoundRect(g, edge, kCardRadius, Theme::ToColor(Theme::Border), 1.0f);
    }   // GDI+ 그리기를 여기서 끝내고 GDI 로 문서를 복사한다
    if (std::fabs(m_zoom - 1.0) < 1e-9)
    {
        ::BitBlt(hdc, origin.x, origin.y, w, h, m_view.Hdc(), 0, 0, SRCCOPY);
    }
    else
    {
        // 화면에 보이는 부분만 늘이거나 줄여서 복사한다 (크게 확대해도 빠르게)
        const int srcL = ClampInt(static_cast<int>(std::floor(-origin.x / m_zoom)), 0, w);
        const int srcT = ClampInt(static_cast<int>(std::floor(-origin.y / m_zoom)), 0, h);
        const int srcR = ClampInt(static_cast<int>(std::ceil((rc.Width() - origin.x) / m_zoom)), 0, w);
        const int srcB = ClampInt(static_cast<int>(std::ceil((rc.Height() - origin.y) / m_zoom)), 0, h);
        if (srcR > srcL && srcB > srcT)
        {
            const int dstL = origin.x + static_cast<int>(std::lround(srcL * m_zoom));
            const int dstT = origin.y + static_cast<int>(std::lround(srcT * m_zoom));
            const int dstR = origin.x + static_cast<int>(std::lround(srcR * m_zoom));
            const int dstB = origin.y + static_cast<int>(std::lround(srcB * m_zoom));
            // 확대: 픽셀이 또렷한 네모로 보이게 / 축소: 부드럽게 평균 내기
            ::SetStretchBltMode(hdc, m_zoom > 1.0 ? COLORONCOLOR : HALFTONE);
            ::SetBrushOrgEx(hdc, 0, 0, nullptr);        // HALFTONE 사용 시 필요
            ::StretchBlt(hdc, dstL, dstT, dstR - dstL, dstB - dstT,
                         m_view.Hdc(), srcL, srcT, srcR - srcL, srcB - srcT, SRCCOPY);
        }
    }

    // 3) 도형 미리보기와 대칭 가이드는 "문서 좌표"로 그린다
    //    월드 변환으로 "문서 좌표 × 확대 비율 + origin" 을 한 번에 적용한다 (선 두께도 함께 확대된다)
    const int oldGraphicsMode = ::SetGraphicsMode(hdc, GM_ADVANCED);
    XFORM xf{};
    xf.eM11 = static_cast<FLOAT>(m_zoom);
    xf.eM22 = static_cast<FLOAT>(m_zoom);
    xf.eDx = static_cast<FLOAT>(origin.x);
    xf.eDy = static_cast<FLOAT>(origin.y);
    ::SetWorldTransform(hdc, &xf);
    ::IntersectClipRect(hdc, 0, 0, w, h);
    if (m_dragging && IsShape(m_tool))
        DrawShapeWithSymmetry(hdc, m_start, m_current, m_color);
    DrawGuides(hdc);
    ::SelectClipRgn(hdc, nullptr);
    ::ModifyWorldTransform(hdc, nullptr, MWT_IDENTITY);
    ::SetGraphicsMode(hdc, oldGraphicsMode);

    // 4) 완성된 화면을 한 번에 복사
    dc.BitBlt(0, 0, rc.Width(), rc.Height(), &mem, 0, 0, SRCCOPY);
    mem.SelectObject(oldBitmap);
}

// -----------------------------------------------------------------------------
// 마우스 입력
// -----------------------------------------------------------------------------

void CCanvas::OnLButtonDown(UINT nFlags, CPoint point)
{
    SetFocus();     // 마우스 휠 스크롤을 받기 위해
    const CPoint pt = ClientToDoc(point);

    // 그림 바깥 여백을 누르면 아무것도 하지 않는다 (빈 실행 취소 단계와 "수정됨" 표시가 생기지 않게)
    if (!m_doc.Contains(pt.x, pt.y))
        return;

    if (m_tool == Tool::Picker)
    {
        m_color = m_doc.GetVisibleColor(pt.x, pt.y);     // 화면에 보이는 색 (모든 레이어를 합친 색)
        NotifyParent(WM_CANVAS_COLORPICKED, static_cast<WPARAM>(m_color));
        return;
    }

    if (!CanDrawOnActiveLayer())
        return;

    if (m_tool == Tool::Fill)
    {
        // 현재 레이어 안에서 채운다. 실제로 바뀐 곳이 있을 때만 실행 취소 기록을 남긴다.
        CLayeredDoc::State before = m_doc.CaptureState();
        bool changed = false;
        for (int i = 0; i < m_symmetry.Count(); ++i)
        {
            const CPoint p = m_symmetry.Apply(i, pt);
            if (m_doc.FillActive(p.x, p.y, m_color))
                changed = true;
        }
        if (!changed)
            return;
        PushUndoState(std::move(before));
        m_modified = true;
        MarkAllDirty();
        Invalidate(FALSE);
        NotifyParent(WM_CANVAS_CHANGED);
        return;
    }

    // 자유 그리기 / 도형: 드래그 시작
    m_dragging = true;
    m_start = m_last = m_current = pt;
    SetCapture();   // 캔버스 밖으로 나가도 마우스 메시지를 계속 받는다

    if (IsFreehand(m_tool))
    {
        PushUndo();             // 획 하나 = 실행 취소 한 단계
        m_modified = true;
        DrawStroke(pt, pt);     // 클릭만 해도 점이 찍히도록
    }
    CWnd::OnLButtonDown(nFlags, point);
    Invalidate(FALSE);
}

void CCanvas::OnMouseMove(UINT nFlags, CPoint point)
{
    const CPoint pt = ClientToDoc(point);

    // 마우스가 캔버스 창을 떠날 때 WM_MOUSELEAVE 를 받도록 등록 (상태 표시줄 좌표 지우기용)
    if (!m_trackingLeave)
    {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = GetSafeHwnd();
        m_trackingLeave = ::TrackMouseEvent(&tme) != FALSE;
    }

    // 상태 표시줄용 좌표 (Post: 그리기를 방해하지 않도록 비동기)
    if (m_doc.Contains(pt.x, pt.y))
        NotifyParent(WM_CANVAS_CURSOR, static_cast<WPARAM>(pt.x), static_cast<LPARAM>(pt.y), true);
    else
        NotifyParent(WM_CANVAS_CURSOR, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1), true);

    if (!m_dragging)
        return;

    if (IsFreehand(m_tool))
    {
        DrawStroke(m_last, pt);
        m_last = pt;
    }
    else
    {
        m_current = (nFlags & MK_SHIFT) ? ConstrainPoint(m_tool, m_start, pt) : pt;
    }
    Invalidate(FALSE);
}

void CCanvas::OnMouseLeave()
{
    m_trackingLeave = false;
    NotifyParent(WM_CANVAS_CURSOR, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1), true);
    CWnd::OnMouseLeave();
}

void CCanvas::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (m_dragging && IsShape(m_tool))
    {
        const CPoint pt = ClientToDoc(point);
        m_current = (nFlags & MK_SHIFT) ? ConstrainPoint(m_tool, m_start, pt) : pt;
    }
    FinishDrag();
}

void CCanvas::OnCaptureChanged(CWnd* pWnd)
{
    // Alt+Tab 등으로 마우스 캡처를 잃으면 그리던 것을 확정한다
    FinishDrag();
    CWnd::OnCaptureChanged(pWnd);
}

void CCanvas::FinishDrag()
{
    if (!m_dragging)
        return;
    m_dragging = false;              // ReleaseCapture → OnCaptureChanged 재진입 방지를 위해 먼저 끈다
    if (GetCapture() == this)
        ReleaseCapture();

    if (IsShape(m_tool))
    {
        PushUndo();
        // 미리보기를 현재 레이어에 확정: 색 서피스에는 실제 색, 마스크에는 "칠해짐"(흰색)
        DrawShapeWithSymmetry(m_doc.ActiveColorHdc(), m_start, m_current, m_color);
        DrawShapeWithSymmetry(m_doc.ActiveMaskHdc(), m_start, m_current, RGB(255, 255, 255));
        m_doc.MarkActiveChanged();
        MarkAllDirty();
        m_modified = true;
    }
    Invalidate(FALSE);
    NotifyParent(WM_CANVAS_CHANGED);
}

void CCanvas::CancelDrag()
{
    if (!m_dragging)
        return;
    if (IsFreehand(m_tool))
    {
        FinishDrag();                // 자유 그리기는 이미 그려졌으므로 그대로 확정
        return;
    }
    m_dragging = false;              // 도형은 미리보기만 지우면 취소된다
    if (GetCapture() == this)
        ReleaseCapture();
    Invalidate(FALSE);
}
