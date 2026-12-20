#include "pch.h"
#include "MyPaint.h"
#include "MyPaintDlg.h"
#include "UiTheme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

namespace
{
constexpr int kDefaultWidth = 960;      // 새 그림의 기본 크기
constexpr int kDefaultHeight = 640;

struct ToolInfo
{
    Tool tool;
    LPCTSTR name;
};

const ToolInfo kTools[] = {
    { Tool::Pencil,  _T("연필") },
    { Tool::Brush,   _T("브러시") },
    { Tool::Eraser,  _T("지우개") },
    { Tool::Line,    _T("직선") },
    { Tool::Rect,    _T("사각형") },
    { Tool::Ellipse, _T("원") },
    { Tool::Fill,    _T("채우기") },
    { Tool::Picker,  _T("스포이트") },
};
static_assert(static_cast<int>(sizeof(kTools) / sizeof(kTools[0])) == kToolCount, "도구 버튼 목록과 Tool 열거형의 개수가 달라요");
static_assert(IDC_TOOL_LAST - IDC_TOOL_FIRST + 1 == kToolCount, "도구 버튼 ID 범위를 확인하세요");

// 팔레트 (2줄 × 10색)
//  1줄: 기본 색 — 검정 · 회색 · 코코아와 선명한 원색
//  2줄: 크림 테마 파스텔 — 흰색 · 캐러멜 · 벚꽃 · 살구 · 크림 옐로 · 말차 · 안개 블루 · 밀크티 · 라벤더
const COLORREF kPalette[] = {
    RGB(0, 0, 0),       RGB(127, 127, 127), RGB(110, 90, 75),   RGB(237, 28, 36),   RGB(255, 127, 39),
    RGB(255, 201, 14),  RGB(34, 177, 76),   RGB(0, 162, 232),   RGB(63, 72, 204),   RGB(163, 73, 164),
    RGB(255, 255, 255), RGB(195, 195, 195), RGB(200, 162, 124), RGB(243, 213, 208), RGB(246, 200, 160),
    RGB(246, 227, 180), RGB(207, 224, 195), RGB(201, 216, 228), RGB(239, 226, 208), RGB(218, 208, 230),
};
constexpr int kPaletteCount = static_cast<int>(sizeof(kPalette) / sizeof(kPalette[0]));
constexpr int kPaletteColumns = 10;

const int kWidths[] = { 1, 2, 4, 8, 12, 20 };
constexpr int kDefaultWidthIndex = 2;   // 4 px
static_assert(static_cast<int>(sizeof(kWidths) / sizeof(kWidths[0])) == CMyPaintDlg::kWidthCount, "두께 목록 개수를 확인하세요");
static_assert(IDC_WIDTH_LAST - IDC_WIDTH_FIRST + 1 == CMyPaintDlg::kWidthCount, "두께 버튼 ID 범위를 확인하세요");

struct SymmetryInfo
{
    LPCTSTR button;     // 버튼에 쓰는 짧은 이름
    LPCTSTR status;     // 상태 표시줄에 쓰는 이름
    int buttonWidth;    // 96 DPI 기준 버튼 너비
};

const SymmetryInfo kSymmetry[] = {      // SymmetryMode 순서와 같아야 한다
    { _T("없음"),   _T("대칭 없음"),      52 },
    { _T("좌우"),   _T("좌우 대칭"),      52 },
    { _T("상하"),   _T("상하 대칭"),      52 },
    { _T("4방향"),  _T("4방향 대칭"),     60 },
    { _T("만화경"), _T("8방향 만화경"),   64 },
};
static_assert(static_cast<int>(sizeof(kSymmetry) / sizeof(kSymmetry[0])) == CMyPaintDlg::kSymmetryCount, "대칭 목록과 SymmetryMode 개수를 확인하세요");
static_assert(IDC_SYMMETRY_LAST - IDC_SYMMETRY_FIRST + 1 == CMyPaintDlg::kSymmetryCount, "대칭 버튼 ID 범위를 확인하세요");

const TCHAR kOpenFilter[] =
    _T("이미지 파일 (*.png;*.bmp;*.jpg;*.jpeg;*.gif)|*.png;*.bmp;*.jpg;*.jpeg;*.gif|모든 파일 (*.*)|*.*||");
const TCHAR kSaveFilter[] =
    _T("PNG (*.png)|*.png|BMP (*.bmp)|*.bmp|JPEG (*.jpg)|*.jpg||");

// 둥근 색 칸 하나. 흰색처럼 밝은 색도 보이도록 옅은 테두리를 두르고, 선택된 색에는 캐러멜 고리를 그린다.
void DrawSwatch(Gdiplus::Graphics& g, const CRect& r, COLORREF color, bool selected, float ringGap, float ringWidth)
{
    const Gdiplus::REAL cx = static_cast<Gdiplus::REAL>(r.left + r.right) / 2.0f;
    const Gdiplus::REAL cy = static_cast<Gdiplus::REAL>(r.top + r.bottom) / 2.0f;
    const Gdiplus::REAL radius = static_cast<Gdiplus::REAL>(r.Width()) / 2.0f;

    Theme::FillCircle(g, cx, cy, radius, Theme::ToColor(color));
    Theme::DrawCircle(g, cx, cy, radius - 0.5f, Theme::ToColor(Theme::Text, 60), 1.0f);
    if (selected)
        Theme::DrawCircle(g, cx, cy, radius + ringGap, Theme::ToColor(Theme::Accent), ringWidth);
}
}

BEGIN_MESSAGE_MAP(CMyPaintDlg, CDialog)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_CTLCOLOR()
    ON_WM_SETCURSOR()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_LBUTTONDOWN()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_CAPTURECHANGED()
    ON_WM_CLOSE()
    ON_BN_CLICKED(IDC_BTN_NEW, &CMyPaintDlg::OnFileNew)
    ON_BN_CLICKED(IDC_BTN_OPEN, &CMyPaintDlg::OnFileOpen)
    ON_BN_CLICKED(IDC_BTN_SAVE, &CMyPaintDlg::OnFileSave)
    ON_BN_CLICKED(IDC_BTN_SAVEAS, &CMyPaintDlg::OnFileSaveAs)
    ON_BN_CLICKED(IDC_BTN_UNDO, &CMyPaintDlg::OnUndo)
    ON_BN_CLICKED(IDC_BTN_REDO, &CMyPaintDlg::OnRedo)
    ON_BN_CLICKED(IDC_BTN_COLOR, &CMyPaintDlg::OnEditColor)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_TOOL_FIRST, IDC_TOOL_LAST, &CMyPaintDlg::OnToolClicked)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_WIDTH_FIRST, IDC_WIDTH_LAST, &CMyPaintDlg::OnWidthClicked)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_SYMMETRY_FIRST, IDC_SYMMETRY_LAST, &CMyPaintDlg::OnSymmetryClicked)
    ON_LBN_SELCHANGE(IDC_LAYER_LIST, &CMyPaintDlg::OnLayerSelChange)
    ON_BN_CLICKED(IDC_LAYER_ADD, &CMyPaintDlg::OnLayerAdd)
    ON_BN_CLICKED(IDC_LAYER_DELETE, &CMyPaintDlg::OnLayerDelete)
    ON_BN_CLICKED(IDC_LAYER_UP, &CMyPaintDlg::OnLayerUp)
    ON_BN_CLICKED(IDC_LAYER_DOWN, &CMyPaintDlg::OnLayerDown)
    ON_BN_CLICKED(IDC_LAYER_MERGE, &CMyPaintDlg::OnLayerMerge)
    ON_WM_HSCROLL()
    ON_MESSAGE(WM_LAYERLIST_TOGGLE, &CMyPaintDlg::OnLayerToggle)
    ON_MESSAGE(WM_COLORWHEEL_CHANGED, &CMyPaintDlg::OnColorWheelChanged)
    ON_MESSAGE(WM_EYEDROPPER, &CMyPaintDlg::OnEyedropper)
    ON_MESSAGE(WM_CANVAS_ZOOMED, &CMyPaintDlg::OnCanvasZoomed)
    ON_BN_CLICKED(IDC_ZOOM_OUT, &CMyPaintDlg::OnZoomOut)
    ON_BN_CLICKED(IDC_ZOOM_RESET, &CMyPaintDlg::OnZoomReset)
    ON_BN_CLICKED(IDC_ZOOM_IN, &CMyPaintDlg::OnZoomIn)
    ON_BN_CLICKED(IDC_ZOOM_FIT, &CMyPaintDlg::OnZoomFit)
    ON_MESSAGE(WM_CANVAS_CHANGED, &CMyPaintDlg::OnCanvasChanged)
    ON_MESSAGE(WM_CANVAS_COLORPICKED, &CMyPaintDlg::OnCanvasColorPicked)
    ON_MESSAGE(WM_CANVAS_CURSOR, &CMyPaintDlg::OnCanvasCursor)
    ON_MESSAGE(WM_DPICHANGED, &CMyPaintDlg::OnDpiChanged)
END_MESSAGE_MAP()

CMyPaintDlg::CMyPaintDlg(CWnd* pParent) : CDialog(IDD_MYPAINT_DIALOG, pParent)
{
}

void CMyPaintDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}

// -----------------------------------------------------------------------------
// 초기화 / 레이아웃
// -----------------------------------------------------------------------------

BOOL CMyPaintDlg::OnInitDialog()
{
    CDialog::OnInitDialog();

    // 프로그램 아이콘: 큰 아이콘(Alt+Tab)과 작은 아이콘(제목 표시줄)을 각각 알맞은 크기로 읽는다
    m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    m_hIconSmall = static_cast<HICON>(::LoadImage(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_MAINFRAME), IMAGE_ICON,
                                                  ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON),
                                                  LR_SHARED));
    SetIcon(m_hIcon, TRUE);
    SetIcon(m_hIconSmall ? m_hIconSmall : m_hIcon, FALSE);

    m_bgBrush.CreateSolidBrush(Theme::Window);
    m_statusBrush.CreateSolidBrush(Theme::StatusBar);

    // 자식 창 영역은 대화 상자가 다시 칠하지 않게 해서 크기 조절 시 깜빡임을 줄인다
    ModifyStyle(0, WS_CLIPCHILDREN);

    const UINT dpi = ::GetDpiForWindow(GetSafeHwnd());
    m_dpi = dpi ? static_cast<int>(dpi) : 96;

    CreateUiFont(m_font);
    CreateControls();

    m_canvas.NewDocument(kDefaultWidth, kDefaultHeight);
    m_canvas.CreateCanvas(this, IDC_CANVAS);

    SelectTool(Tool::Brush);
    SelectWidth(kDefaultWidthIndex);
    SelectSymmetry(SymmetryMode::None);

    // 처음 창 크기: 화면 작업 영역 안에서 최대 1280 × 860 (96 DPI 기준)
    CRect work;
    ::SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
    const int width = S(1280) < work.Width() ? S(1280) : work.Width();
    const int height = S(860) < work.Height() ? S(860) : work.Height();
    SetWindowPos(nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOMOVE);
    CenterWindow();

    Layout();
    UpdateTitle();
    UpdateCommandState();
    UpdateStatus();
    RefreshLayerPanel();

    m_canvas.SetFocus();
    return FALSE;   // 포커스를 직접 지정했으므로 FALSE
}

void CMyPaintDlg::CreateUiFont(CFont& font) const
{
    LOGFONT lf{};
    lf.lfHeight = -MulDiv(9, m_dpi, 72);    // 9pt
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    _tcscpy_s(lf.lfFaceName, _T("Malgun Gothic"));
    font.CreateFontIndirect(&lf);
}

void CMyPaintDlg::CreateControls()
{
    auto makeButton = [&](CCreamButton& button, LPCTSTR text, UINT id) {
        button.CreateCream(text, this, id);
        m_fontTargets.push_back(&button);
    };

    makeButton(m_btnNew, _T("새로 만들기"), IDC_BTN_NEW);
    makeButton(m_btnOpen, _T("열기"), IDC_BTN_OPEN);
    makeButton(m_btnSave, _T("저장"), IDC_BTN_SAVE);
    makeButton(m_btnSaveAs, _T("다른 이름으로 저장"), IDC_BTN_SAVEAS);
    makeButton(m_btnUndo, _T("실행 취소"), IDC_BTN_UNDO);
    makeButton(m_btnRedo, _T("다시 실행"), IDC_BTN_REDO);

    // 도구 · 두께 · 대칭 버튼: 여러 개 중 하나만 "선택됨"(캐러멜 색)으로 표시한다
    for (int i = 0; i < kToolCount; ++i)
        makeButton(m_toolButtons[i], kTools[i].name, IDC_TOOL_FIRST + i);

    makeButton(m_btnColor, _T("색 편집..."), IDC_BTN_COLOR);

    for (int i = 0; i < kWidthCount; ++i)
    {
        CString text;
        text.Format(_T("%d px"), kWidths[i]);        // 화면에는 점을 그리고, 글자는 접근성용으로 남겨 둔다
        makeButton(m_widthButtons[i], text, IDC_WIDTH_FIRST + i);
        m_widthButtons[i].SetDotSize(kWidths[i]);
    }

    for (int i = 0; i < kSymmetryCount; ++i)
        makeButton(m_symmetryButtons[i], kSymmetry[i].button, IDC_SYMMETRY_FIRST + i);

    const CRect r(0, 0, 10, 10);    // 실제 위치는 Layout() 에서 정한다
    m_lblWidth.Create(_T("두께"), WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblWidth);
    m_lblSymmetry.Create(_T("대칭"), WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblSymmetry);

    m_status.Create(_T(""), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, r, this);
    m_fontTargets.push_back(&m_status);

    // 색상환
    m_lblColor.Create(_T("색상환"), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblColor);
    m_colorWheel.CreateWheel(this, IDC_COLOR_WHEEL);
    makeButton(m_btnPicker, _T("스포이트"), IDC_WHEEL_PICKER);
    m_btnPicker.SetIcon(ButtonIcon::Eyedropper);

    // 확대/축소 (상태 표시줄 위에 놓이므로 둥근 모서리 바깥을 상태 표시줄 색으로)
    makeButton(m_btnZoomOut, _T("−"), IDC_ZOOM_OUT);
    makeButton(m_btnZoomReset, _T("100%"), IDC_ZOOM_RESET);
    makeButton(m_btnZoomIn, _T("+"), IDC_ZOOM_IN);
    makeButton(m_btnZoomFit, _T("맞춤"), IDC_ZOOM_FIT);
    for (CCreamButton* button : { &m_btnZoomOut, &m_btnZoomReset, &m_btnZoomIn, &m_btnZoomFit })
        button->SetBackground(Theme::StatusBar);

    // 레이어 패널
    m_lblLayers.Create(_T("레이어"), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblLayers);
    m_layerList.CreateList(this, IDC_LAYER_LIST);
    m_layerList.SetDocument(&m_canvas.Document());
    m_fontTargets.push_back(&m_layerList);
    makeButton(m_btnLayerAdd, _T("추가"), IDC_LAYER_ADD);
    makeButton(m_btnLayerDelete, _T("삭제"), IDC_LAYER_DELETE);
    makeButton(m_btnLayerMerge, _T("병합"), IDC_LAYER_MERGE);
    makeButton(m_btnLayerUp, _T("▲ 위로"), IDC_LAYER_UP);
    makeButton(m_btnLayerDown, _T("▼ 아래로"), IDC_LAYER_DOWN);
    m_lblOpacity.Create(_T("불투명도"), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblOpacity);
    m_sliderOpacity.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, r, this, IDC_LAYER_OPACITY);
    m_sliderOpacity.SetRange(0, 100);
    m_sliderOpacity.SetPageSize(10);
    m_sliderOpacity.SetPos(100);
    m_lblOpacityValue.Create(_T("100%"), WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE, r, this);
    m_fontTargets.push_back(&m_lblOpacityValue);

    for (CWnd* wnd : m_fontTargets)
        wnd->SetFont(&m_font);
}

void CMyPaintDlg::Layout()
{
    if (!m_canvas.GetSafeHwnd())
        return;     // 컨트롤이 아직 만들어지지 않았다 (OnInitDialog 이전의 WM_SIZE)

    CRect client;
    GetClientRect(&client);
    const int clientW = client.Width();
    const int clientH = client.Height();

    // 간격은 8px 단위를 기본으로 한다
    const int pad = S(16);          // 창 가장자리 여백
    const int gap = S(4);           // 같은 그룹 안 버튼 사이
    const int groupGap = S(24);     // 그룹 사이 (가운데에 구분선)
    const int rowH = S(32);
    const int rowGap = S(8);

    int x = pad;
    int y = S(12);
    m_separators.clear();

    auto place = [&](CWnd& wnd, int width) {
        wnd.MoveWindow(x, y, width, rowH);
        x += width + gap;
    };
    auto separator = [&]() {
        const int prevRight = x - gap;                  // 바로 앞 컨트롤의 오른쪽 끝
        const int sx = prevRight + groupGap / 2;
        m_separators.emplace_back(sx, y + S(6), sx + 1, y + rowH - S(6));
        x = prevRight + groupGap;
    };

    // 1행: 파일 | 실행 취소 | 도구
    place(m_btnNew, S(96));
    place(m_btnOpen, S(56));
    place(m_btnSave, S(56));
    place(m_btnSaveAs, S(132));
    separator();
    place(m_btnUndo, S(80));
    place(m_btnRedo, S(80));
    separator();
    for (CCreamButton& button : m_toolButtons)
        place(button, S(60));

    // 2행: 현재 색 | 색 편집 | 팔레트 | 두께 | 대칭
    x = pad;
    y += rowH + rowGap;
    m_colorRect.SetRect(x, y, x + rowH, y + rowH);
    x += rowH + S(8);
    place(m_btnColor, S(84));
    x += S(12) - gap;

    const int cellGap = S(4);
    const int cell = (rowH - cellGap) / 2;
    m_paletteRects.clear();
    for (int i = 0; i < kPaletteCount; ++i)
    {
        const int cx = x + (i % kPaletteColumns) * (cell + cellGap);
        const int cy = y + (i / kPaletteColumns) * (rowH - cell);   // 1줄은 위, 2줄은 아래에 붙인다
        m_paletteRects.emplace_back(cx, cy, cx + cell, cy + cell);
    }
    x += kPaletteColumns * (cell + cellGap) - cellGap + gap;
    separator();

    place(m_lblWidth, S(32));
    x += S(4);
    for (CCreamButton& button : m_widthButtons)
        place(button, rowH);                // 정사각형 → 둥근 단추 모양
    separator();

    place(m_lblSymmetry, S(32));
    x += S(4);
    for (int i = 0; i < kSymmetryCount; ++i)
        place(m_symmetryButtons[i], S(kSymmetry[i].buttonWidth));

    m_toolbarHeight = y + rowH + S(12);

    // 아래쪽 상태 표시줄, 가운데 캔버스
    m_statusHeight = S(28);
    // 상태 표시줄 오른쪽: [−] [100%] [+] [맞춤]
    const int zoomH = m_statusHeight - S(6);
    const int zoomY = clientH - m_statusHeight + S(3) + 1;
    int zx = clientW - pad - S(52);
    m_btnZoomFit.MoveWindow(zx, zoomY, S(52), zoomH);
    zx -= gap + S(28);
    m_btnZoomIn.MoveWindow(zx, zoomY, S(28), zoomH);
    zx -= gap + S(60);
    m_btnZoomReset.MoveWindow(zx, zoomY, S(60), zoomH);
    zx -= gap + S(28);
    m_btnZoomOut.MoveWindow(zx, zoomY, S(28), zoomH);
    const int statusW = zx - S(12) - pad;
    m_status.MoveWindow(pad, clientH - m_statusHeight + 1, statusW > 0 ? statusW : 0, m_statusHeight - 1);
    const int canvasH = clientH - m_statusHeight - m_toolbarHeight;
    const int panelW = S(236);
    m_panelLeft = clientW - panelW;
    m_canvas.MoveWindow(0, m_toolbarHeight, m_panelLeft, canvasH > 0 ? canvasH : 0);

    LayoutPanel();

    Invalidate(FALSE);      // 도구 모음 배경 · 팔레트 · 구분선 다시 그리기 (자식 창은 WS_CLIPCHILDREN 으로 제외)
}

// 오른쪽 패널: 위에서부터 색상환 · 레이어 제목 · 목록, 아래에서부터 불투명도 · 버튼 2줄.
// 색상환과 레이어 사이 경계선은 끌어서 위아래로 옮길 수 있다 (m_wheelSize96).
void CMyPaintDlg::LayoutPanel()
{
    if (!m_layerList.GetSafeHwnd())
        return;

    CRect client;
    GetClientRect(&client);
    const int clientW = client.Width();
    const int clientH = client.Height();
    const int panelW = clientW - m_panelLeft;
    const int gap = S(4);

    const int ppad = S(12);
    const int px = m_panelLeft + ppad;
    const int pw = panelW - ppad * 2;
    int py = m_toolbarHeight + S(10);
    const int pickerW = S(92);
    m_lblColor.MoveWindow(px, py, pw - pickerW - gap, S(24));
    m_btnPicker.MoveWindow(px + pw - pickerW, py - S(1), pickerW, S(26));
    py += S(28);
    m_colorTop = py;                // 색상환 크기는 아래쪽 배치를 정한 뒤에 계산한다

    const int panelBottom = clientH - m_statusHeight - S(12);
    const int btnH = S(30);
    const int opacityH = S(28);
    const int opacityY = panelBottom - opacityH;
    m_lblOpacity.MoveWindow(px, opacityY, S(56), opacityH);
    m_lblOpacityValue.MoveWindow(px + pw - S(40), opacityY, S(40), opacityH);
    m_sliderOpacity.MoveWindow(px + S(58), opacityY, pw - S(58) - S(42), opacityH);

    const int row2Y = opacityY - S(10) - btnH;      // ▲ 위로 / ▼ 아래로
    const int half = (pw - gap) / 2;
    m_btnLayerUp.MoveWindow(px, row2Y, half, btnH);
    m_btnLayerDown.MoveWindow(px + half + gap, row2Y, pw - half - gap, btnH);

    const int row1Y = row2Y - S(6) - btnH;          // 추가 / 삭제 / 병합
    const int third = (pw - gap * 2) / 3;
    m_btnLayerAdd.MoveWindow(px, row1Y, third, btnH);
    m_btnLayerDelete.MoveWindow(px + third + gap, row1Y, third, btnH);
    m_btnLayerMerge.MoveWindow(px + (third + gap) * 2, row1Y, pw - (third + gap) * 2, btnH);

    // 색상환 지름
    //  - 레이어 목록이 최소 2줄은 보이도록 남는 공간(space) 안에서 정한다
    //  - 경계선을 끈 적이 없으면 자동(96 ~ 176px), 끈 적이 있으면 그 크기(72px ~ 패널 너비)
    const int space = (row1Y - S(10)) - m_colorTop - S(16) - S(28) - S(44) * 2 - S(10) - S(14);
    int diameter = 0;
    if (m_wheelSize96 > 0)
    {
        const int minD = S(72);
        int maxD = pw < space ? pw : space;
        maxD = maxD < minD ? minD : maxD;
        diameter = S(m_wheelSize96);
        diameter = diameter > maxD ? maxD : (diameter < minD ? minD : diameter);
    }
    else
    {
        const int maxD = pw < S(176) ? pw : S(176);
        diameter = space > maxD ? maxD : (space < S(96) ? S(96) : space);
    }
    m_wheelDiameter = diameter;

    const int barH = S(14);
    const int wheelGap = S(10);
    const int sectionGap = S(16);
    const int wheelH = diameter + wheelGap + barH;
    m_colorWheel.SetBarMetrics(barH, wheelGap);
    m_colorWheel.MoveWindow(px, m_colorTop, pw, wheelH);
    py = m_colorTop + wheelH + sectionGap;
    m_panelDividerY = py - sectionGap / 2;

    m_lblLayers.MoveWindow(px, py, pw, S(24));
    py += S(28);

    const int listH = row1Y - S(10) - py;
    m_layerList.SetMetrics(S(44), S(32), S(44), S(30));
    m_layerList.MoveWindow(px, py, pw, listH > 0 ? listH : 0);

    // 패널 배경(구분선 · 손잡이)을 다시 그린다
    InvalidateRect(CRect(m_panelLeft, m_toolbarHeight, clientW, clientH - m_statusHeight), FALSE);
}

void CMyPaintDlg::OnSize(UINT nType, int cx, int cy)
{
    CDialog::OnSize(nType, cx, cy);
    if (nType != SIZE_MINIMIZED)
        Layout();
}

void CMyPaintDlg::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
    CDialog::OnGetMinMaxInfo(lpMMI);
    lpMMI->ptMinTrackSize.x = S(1150);     // 도구 모음 1행이 다 보이는 너비
    lpMMI->ptMinTrackSize.y = S(640);     // 색상환과 레이어 목록 2줄이 들어가는 높이
}

LRESULT CMyPaintDlg::OnDpiChanged(WPARAM wParam, LPARAM lParam)
{
    // 창을 DPI 가 다른 모니터로 옮겼을 때: 글꼴과 배치를 새 DPI 로 다시 계산
    m_dpi = LOWORD(wParam);

    CFont newFont;
    CreateUiFont(newFont);
    for (CWnd* wnd : m_fontTargets)
        wnd->SetFont(&newFont);
    m_font.DeleteObject();
    m_font.Attach(newFont.Detach());

    const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
    SetWindowPos(nullptr, suggested->left, suggested->top,
                 suggested->right - suggested->left, suggested->bottom - suggested->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    Layout();
    return 0;
}

// -----------------------------------------------------------------------------
// 배경 · 팔레트 그리기 (크림 테마)
// -----------------------------------------------------------------------------

BOOL CMyPaintDlg::OnEraseBkgnd(CDC* /*pDC*/)
{
    return TRUE;    // OnPaint 가 배경까지 한 번에 그리므로 지우지 않는다 (깜빡임 방지)
}

void CMyPaintDlg::OnPaint()
{
    CPaintDC dc(this);
    CRect client;
    GetClientRect(&client);
    if (client.IsRectEmpty())
        return;

    // 더블 버퍼: 둥근 색 칸을 다시 그릴 때 안티앨리어싱 가장자리가 겹쳐 진해지지 않도록 배경부터 새로 칠한다
    CDC mem;
    mem.CreateCompatibleDC(&dc);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&dc, client.Width(), client.Height());
    CBitmap* oldBitmap = mem.SelectObject(&bitmap);

    // 크림 배경, 도구 모음 아래 선, 상태 표시줄
    mem.FillSolidRect(&client, Theme::Window);
    mem.FillSolidRect(0, m_toolbarHeight - 1, client.Width(), 1, Theme::Border);
    const int statusTop = client.bottom - m_statusHeight;
    mem.FillSolidRect(0, statusTop, client.Width(), m_statusHeight, Theme::StatusBar);
    mem.FillSolidRect(0, statusTop, client.Width(), 1, Theme::Border);
    for (const CRect& sep : m_separators)
        mem.FillSolidRect(&sep, Theme::Border);
    if (statusTop > m_toolbarHeight)
        mem.FillSolidRect(m_panelLeft, m_toolbarHeight, 1, statusTop - m_toolbarHeight, Theme::Border);  // 캔버스 | 오른쪽 패널
    if (m_panelDividerY > 0)    // 색상환 | 레이어 경계선 (끄는 중에는 캐러멜색)
        mem.FillSolidRect(m_panelLeft + S(12), m_panelDividerY, client.Width() - m_panelLeft - S(24), 1,
                          m_splitterDragging ? Theme::Accent : Theme::Border);

    {
        Gdiplus::Graphics g(mem.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

        const COLORREF current = m_canvas.GetColor();

        // 현재 색: 큰 원 + 캐러멜 고리
        CRect currentRect = m_colorRect;
        currentRect.DeflateRect(S(4), S(4));
        DrawSwatch(g, currentRect, current, true, static_cast<float>(S(2)), static_cast<float>(S(2)));

        // 팔레트: 지금 색과 같은 칸에 고리를 그린다
        for (size_t i = 0; i < m_paletteRects.size(); ++i)
            DrawSwatch(g, m_paletteRects[i], kPalette[i], kPalette[i] == current, static_cast<float>(S(2)) + 0.5f, 1.5f);

        // 경계선 가운데 손잡이: 끌 수 있다는 것을 보여 주는 작은 캡슐
        if (m_panelDividerY > 0)
        {
            const Gdiplus::REAL gripW = static_cast<Gdiplus::REAL>(S(28));
            const Gdiplus::REAL gripH = static_cast<Gdiplus::REAL>(S(5));
            const Gdiplus::REAL gripX = static_cast<Gdiplus::REAL>(m_panelLeft + client.Width()) / 2.0f - gripW / 2.0f;
            const Gdiplus::REAL gripY = static_cast<Gdiplus::REAL>(m_panelDividerY) + 0.5f - gripH / 2.0f;
            const Gdiplus::RectF grip(gripX, gripY, gripW, gripH);
            Theme::FillRoundRect(g, grip, gripH / 2.0f, Theme::ToColor(m_splitterDragging ? Theme::Accent : Theme::ButtonBorder));
        }
    }

    dc.BitBlt(0, 0, client.Width(), client.Height(), &mem, 0, 0, SRCCOPY);
    mem.SelectObject(oldBitmap);
}

HBRUSH CMyPaintDlg::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
    if (nCtlColor == CTLCOLOR_DLG)
        return m_bgBrush;

    if (nCtlColor == CTLCOLOR_LISTBOX)   // 레이어 목록의 빈 곳
    {
        pDC->SetBkColor(Theme::Window);
        return m_bgBrush;
    }

    if (nCtlColor == CTLCOLOR_STATIC)    // 글자 라벨 · 상태 표시줄 · 슬라이더 배경
    {
        const bool isStatus = pWnd && pWnd->GetSafeHwnd() == m_status.GetSafeHwnd();
        pDC->SetTextColor(Theme::Text);  // 순수한 검정 대신 코코아색 글자
        pDC->SetBkColor(isStatus ? Theme::StatusBar : Theme::Window);
        return isStatus ? m_statusBrush : m_bgBrush;
    }
    return CDialog::OnCtlColor(pDC, pWnd, nCtlColor);
}

BOOL CMyPaintDlg::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
    // 색 칸 위에서는 손가락 모양 커서로 "누를 수 있다"는 것을 보여 준다
    if (pWnd == this && nHitTest == HTCLIENT)
    {
        CPoint pt;
        ::GetCursorPos(&pt);
        ScreenToClient(&pt);
        if (m_colorRect.PtInRect(pt) || HitTestPalette(pt) >= 0)
        {
            ::SetCursor(::LoadCursor(nullptr, IDC_HAND));
            return TRUE;
        }
        if (HitTestSplitter(pt))
        {
            ::SetCursor(::LoadCursor(nullptr, IDC_SIZENS));   // 위아래로 끌 수 있다
            return TRUE;
        }
    }
    return CDialog::OnSetCursor(pWnd, nHitTest, message);
}

int CMyPaintDlg::HitTestPalette(CPoint point) const
{
    for (size_t i = 0; i < m_paletteRects.size(); ++i)
    {
        if (m_paletteRects[i].PtInRect(point))
            return static_cast<int>(i);
    }
    return -1;
}

bool CMyPaintDlg::HitTestSplitter(CPoint point) const
{
    // 경계선 위아래 몇 픽셀까지 잡을 수 있게 한다 (그 위아래는 색상환 · "레이어" 글자 컨트롤이라 겹치지 않는다)
    return m_panelDividerY > 0 && point.x >= m_panelLeft &&
           point.y >= m_panelDividerY - S(7) && point.y <= m_panelDividerY + S(7);
}

void CMyPaintDlg::OnMouseMove(UINT nFlags, CPoint point)
{
    if (m_pickMode == PickMode::Click)
    {
        // 스포이트 모드: 마우스 아래의 색을 미리 보여 준다 (취소하면 원래 색으로 돌아간다)
        ::SetCursor(::LoadCursor(nullptr, IDC_CROSS));
        CPoint screen = point;
        ClientToScreen(&screen);
        COLORREF color = 0;
        if (SampleColorAt(screen, color))
            SetCurrentColor(color);
        return;
    }
    if (m_splitterDragging)
    {
        // 경계선 위치 → 색상환 지름 (LayoutPanel 이 허용 범위로 잘라 낸다)
        const int dividerY = point.y - m_splitterOffset;
        const int diameter = dividerY - m_colorTop - S(10) - S(14) - S(16) / 2;
        const int size96 = MulDiv(diameter > 1 ? diameter : 1, 96, m_dpi);   // DPI 가 바뀌어도 같은 크기가 되도록 96 DPI 기준으로 저장
        if (size96 != m_wheelSize96)
        {
            m_wheelSize96 = size96;
            LayoutPanel();
        }
    }
    CDialog::OnMouseMove(nFlags, point);
}

void CMyPaintDlg::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (m_splitterDragging)
    {
        m_splitterDragging = false;
        if (GetCapture() == this)
            ReleaseCapture();
        m_wheelSize96 = MulDiv(m_wheelDiameter, 96, m_dpi);   // 실제로 쓰인(잘린) 크기로 맞춰 둔다
        InvalidateRect(CRect(m_panelLeft, m_panelDividerY - S(8), m_panelLeft + S(400), m_panelDividerY + S(8)), FALSE);
    }
    CDialog::OnLButtonUp(nFlags, point);
}

void CMyPaintDlg::OnCaptureChanged(CWnd* pWnd)
{
    if (m_pickMode == PickMode::Click)
    {
        // 다른 프로그램을 누르거나 Alt+Tab 으로 캡처를 잃음 → 취소
        m_pickMode = PickMode::None;
        m_btnPicker.SetChecked(false);
        SetCurrentColor(m_colorBeforePick);
        UpdateStatus();
    }
    if (m_splitterDragging)
    {
        m_splitterDragging = false;
        InvalidateRect(CRect(m_panelLeft, m_panelDividerY - S(8), m_panelLeft + S(400), m_panelDividerY + S(8)), FALSE);
    }
    CDialog::OnCaptureChanged(pWnd);
}

void CMyPaintDlg::OnLButtonDown(UINT nFlags, CPoint point)
{
    if (m_pickMode == PickMode::Click)
    {
        // 캡처 중이라 캔버스 · 팔레트 등 이 프로그램의 어느 곳을 눌러도 여기로 온다
        CPoint screen = point;
        ClientToScreen(&screen);
        CRect pickerRect;
        m_btnPicker.GetWindowRect(&pickerRect);
        if (pickerRect.PtInRect(screen))
        {
            EndClickPicking(true);          // 스포이트 버튼을 다시 누르면 취소
            return;
        }
        COLORREF color = 0;
        const bool ok = SampleColorAt(screen, color);
        EndClickPicking(!ok);
        if (ok)
            SetCurrentColor(color);
        m_canvas.SetFocus();
        return;
    }
    if (HitTestSplitter(point))
    {
        m_splitterDragging = true;
        m_splitterOffset = point.y - m_panelDividerY;     // 누른 곳과 선 사이 간격을 유지하며 끈다
        SetCapture();
        InvalidateRect(CRect(m_panelLeft, m_panelDividerY - S(8), m_panelLeft + S(400), m_panelDividerY + S(8)), FALSE);
        return;
    }
    if (m_colorRect.PtInRect(point))
    {
        OnEditColor();
        return;
    }
    const int index = HitTestPalette(point);
    if (index >= 0)
    {
        SetCurrentColor(kPalette[index]);
        return;
    }
    CDialog::OnLButtonDown(nFlags, point);
}

void CMyPaintDlg::InvalidateToolbar()
{
    CRect client;
    GetClientRect(&client);
    InvalidateRect(CRect(0, 0, client.Width(), m_toolbarHeight), FALSE);
}

void CMyPaintDlg::SetCurrentColor(COLORREF color)
{
    m_canvas.SetColor(color);
    m_colorWheel.SetColor(color);   // 색상환 표시도 맞춘다
    InvalidateToolbar();    // 현재 색 원과 팔레트의 선택 고리를 다시 그린다
}

void CMyPaintDlg::OnEditColor()
{
    CColorDialog dlg(m_canvas.GetColor(), CC_FULLOPEN | CC_RGBINIT, this);
    if (dlg.DoModal() == IDOK)
        SetCurrentColor(dlg.GetColor());
    m_canvas.SetFocus();
}

// -----------------------------------------------------------------------------
// 도구 / 두께 / 대칭
// -----------------------------------------------------------------------------

void CMyPaintDlg::SelectTool(Tool tool)
{
    m_canvas.SetTool(tool);
    for (int i = 0; i < kToolCount; ++i)
        m_toolButtons[i].SetChecked(i == static_cast<int>(tool));
}

void CMyPaintDlg::SelectWidth(int index)
{
    if (index < 0 || index >= kWidthCount)
        return;
    m_widthIndex = index;
    m_canvas.SetPenWidth(kWidths[index]);
    for (int i = 0; i < kWidthCount; ++i)
        m_widthButtons[i].SetChecked(i == index);
}

void CMyPaintDlg::SelectSymmetry(SymmetryMode mode)
{
    m_canvas.SetSymmetry(mode);
    for (int i = 0; i < kSymmetryCount; ++i)
        m_symmetryButtons[i].SetChecked(i == static_cast<int>(mode));
    UpdateStatus();
}

void CMyPaintDlg::OnToolClicked(UINT id)
{
    SelectTool(static_cast<Tool>(id - IDC_TOOL_FIRST));
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnWidthClicked(UINT id)
{
    SelectWidth(static_cast<int>(id - IDC_WIDTH_FIRST));
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnSymmetryClicked(UINT id)
{
    SelectSymmetry(static_cast<SymmetryMode>(id - IDC_SYMMETRY_FIRST));
    m_canvas.SetFocus();
}

// -----------------------------------------------------------------------------
// 캔버스 알림
// -----------------------------------------------------------------------------

LRESULT CMyPaintDlg::OnCanvasChanged(WPARAM, LPARAM)
{
    UpdateTitle();
    UpdateCommandState();
    UpdateStatus();
    RefreshLayerPanel();
    return 0;
}

LRESULT CMyPaintDlg::OnCanvasColorPicked(WPARAM, LPARAM)
{
    m_colorWheel.SetColor(m_canvas.GetColor());
    InvalidateToolbar();    // 캔버스가 이미 색을 바꿨으므로 표시만 갱신
    return 0;
}

LRESULT CMyPaintDlg::OnColorWheelChanged(WPARAM wParam, LPARAM)
{
    // 색상환에서 고른 색: 색상환은 이미 그 색을 보여 주고 있으므로 캔버스와 도구 모음만 바꾼다
    m_canvas.SetColor(static_cast<COLORREF>(wParam));
    InvalidateToolbar();
    return 0;
}

LRESULT CMyPaintDlg::OnCanvasCursor(WPARAM wParam, LPARAM lParam)
{
    const CPoint cursor(static_cast<int>(static_cast<INT_PTR>(wParam)),
                        static_cast<int>(lParam));
    if (cursor != m_cursor)
    {
        m_cursor = cursor;
        UpdateStatus();
    }
    return 0;
}

void CMyPaintDlg::UpdateTitle()
{
    CString name = _T("제목 없음");
    if (!m_path.IsEmpty())
        name = m_path.Mid(m_path.ReverseFind(_T('\\')) + 1);

    CString title;
    title.Format(_T("%s%s - MyPaint"), m_canvas.IsModified() ? _T("*") : _T(""), static_cast<LPCTSTR>(name));
    SetWindowText(title);
}

void CMyPaintDlg::UpdateCommandState()
{
    m_btnUndo.EnableWindow(m_canvas.CanUndo());
    m_btnRedo.EnableWindow(m_canvas.CanRedo());
}

void CMyPaintDlg::UpdateStatus()
{
    if (!m_status.GetSafeHwnd())
        return;

    if (m_pickMode != PickMode::None)
    {
        m_status.SetWindowText(m_pickMode == PickMode::Click
            ? _T("스포이트: 색을 가져올 곳을 누르세요 (이 창 안 어디든)     |     다른 프로그램의 색은 스포이트 버튼을 누른 채 끌어다 놓으세요     |     Esc: 취소")
            : _T("스포이트: 원하는 곳에서 마우스를 놓으면 그 색을 가져옵니다 (다른 프로그램 창도 가능)     |     Esc: 취소"));
        return;
    }

    const CSize size = m_canvas.DocSize();
    CString text;
    text.Format(_T("캔버스 %d × %d px"), static_cast<int>(size.cx), static_cast<int>(size.cy));
    if (m_cursor.x >= 0 && m_cursor.y >= 0)
        text.AppendFormat(_T("     |     위치 %d, %d"), static_cast<int>(m_cursor.x), static_cast<int>(m_cursor.y));
    const CLayeredDoc& doc = m_canvas.Document();
    text.AppendFormat(_T("     |     레이어: %s"), static_cast<LPCTSTR>(doc.LayerName(doc.ActiveLayer())));
    const int mode = static_cast<int>(m_canvas.GetSymmetry());
    if (mode > 0 && mode < kSymmetryCount)
        text.AppendFormat(_T("     |     %s"), kSymmetry[mode].status);
    text += _T("     |     Shift: 정사각형·정원·수평/수직선     Ctrl+휠: 확대/축소     Esc: 도형 취소     Ctrl+Z / Ctrl+Y / Ctrl+S");
    m_status.SetWindowText(text);
}

// -----------------------------------------------------------------------------
// 스포이트 버튼 (색상환 옆)
//  - 누른 채 끌어서 놓기: 화면 어디든 (다른 프로그램 창 포함) — 버튼이 캡처를 잡고 위치를 알려 준다
//  - 한 번 누르기: 다음 클릭에서 색 가져오기 — 대화 상자가 캡처를 잡는다 (이 프로그램 창 안)
//  - 지금 쓰던 도구는 바뀌지 않는다
// -----------------------------------------------------------------------------

bool CMyPaintDlg::SampleColorAt(CPoint screen, COLORREF& color) const
{
    // 그림 위라면 화면 픽셀 대신 레이어 합성 색 (대칭 가이드 선 · 체크무늬가 섞이지 않게)
    if (m_canvas.ColorAtScreenPoint(screen, color))
        return true;

    HDC screenDC = ::GetDC(nullptr);
    if (!screenDC)
        return false;
    const COLORREF pixel = ::GetPixel(screenDC, screen.x, screen.y);
    ::ReleaseDC(nullptr, screenDC);
    if (pixel == CLR_INVALID)
        return false;
    color = pixel & 0x00FFFFFF;
    return true;
}

void CMyPaintDlg::StartClickPicking()
{
    m_colorBeforePick = m_canvas.GetColor();
    m_pickMode = PickMode::Click;
    m_btnPicker.SetChecked(true);
    SetCapture();
    ::SetCursor(::LoadCursor(nullptr, IDC_CROSS));
    UpdateStatus();
}

void CMyPaintDlg::EndClickPicking(bool cancel)
{
    if (m_pickMode != PickMode::Click)
        return;
    m_pickMode = PickMode::None;     // ReleaseCapture → OnCaptureChanged 에서 다시 취소하지 않도록 먼저 끈다
    if (GetCapture() == this)
        ReleaseCapture();
    m_btnPicker.SetChecked(false);
    if (cancel)
        SetCurrentColor(m_colorBeforePick);
    UpdateStatus();
}

LRESULT CMyPaintDlg::OnEyedropper(WPARAM wParam, LPARAM lParam)
{
    const CPoint screen(static_cast<int>(static_cast<short>(LOWORD(lParam))),
                        static_cast<int>(static_cast<short>(HIWORD(lParam))));
    COLORREF color = 0;
    switch (static_cast<EyedropperPhase>(wParam))
    {
    case EyedropperPhase::DragBegin:
        m_colorBeforePick = m_canvas.GetColor();
        m_pickMode = PickMode::Drag;
        UpdateStatus();
        break;
    case EyedropperPhase::DragMove:
        if (SampleColorAt(screen, color))
            SetCurrentColor(color);         // 끄는 동안 미리 보기
        break;
    case EyedropperPhase::DragEnd:
        if (SampleColorAt(screen, color))
            SetCurrentColor(color);
        m_pickMode = PickMode::None;
        UpdateStatus();
        m_canvas.SetFocus();
        break;
    case EyedropperPhase::Clicked:
        if (m_pickMode == PickMode::Click)
            EndClickPicking(true);
        else
            StartClickPicking();
        break;
    case EyedropperPhase::Cancel:
        if (m_pickMode == PickMode::Drag)
        {
            m_pickMode = PickMode::None;
            SetCurrentColor(m_colorBeforePick);
            UpdateStatus();
        }
        break;
    default:
        break;
    }
    return 0;
}

// -----------------------------------------------------------------------------
// 확대 / 축소
// -----------------------------------------------------------------------------

LRESULT CMyPaintDlg::OnCanvasZoomed(WPARAM, LPARAM)
{
    CString text;
    text.Format(_T("%d%%"), static_cast<int>(std::lround(m_canvas.GetZoom() * 100.0)));
    m_btnZoomReset.SetWindowText(text);
    m_btnZoomReset.Invalidate(FALSE);
    return 0;
}

void CMyPaintDlg::OnZoomOut()
{
    m_canvas.ZoomOut();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnZoomReset()
{
    m_canvas.SetZoom(1.0);
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnZoomIn()
{
    m_canvas.ZoomIn();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnZoomFit()
{
    m_canvas.ZoomToFit();
    m_canvas.SetFocus();
}

// -----------------------------------------------------------------------------
// 레이어 패널
// -----------------------------------------------------------------------------

void CMyPaintDlg::RefreshLayerPanel()
{
    if (!m_layerList.GetSafeHwnd())
        return;

    const CLayeredDoc& doc = m_canvas.Document();
    m_layerList.Refresh();

    const int opacity = doc.LayerOpacity(doc.ActiveLayer());
    if (m_sliderOpacity.GetPos() != opacity)
        m_sliderOpacity.SetPos(opacity);
    CString value;
    value.Format(_T("%d%%"), opacity);
    CString shown;
    m_lblOpacityValue.GetWindowText(shown);
    if (shown != value)
        m_lblOpacityValue.SetWindowText(value);

    m_btnLayerDelete.EnableWindow(doc.CanDeleteLayer());
    m_btnLayerMerge.EnableWindow(doc.CanMergeDown());
    m_btnLayerUp.EnableWindow(doc.CanMoveLayer(+1));
    m_btnLayerDown.EnableWindow(doc.CanMoveLayer(-1));
}

void CMyPaintDlg::OnLayerSelChange()
{
    const int item = m_layerList.GetCurSel();
    if (item != LB_ERR)
        m_canvas.SelectLayer(m_layerList.LayerFromItem(item));
    RefreshLayerPanel();
    UpdateStatus();
}

LRESULT CMyPaintDlg::OnLayerToggle(WPARAM wParam, LPARAM)
{
    const int layer = static_cast<int>(wParam);
    m_canvas.SetLayerVisible(layer, !m_canvas.Document().IsLayerVisible(layer));
    return 0;
}

void CMyPaintDlg::OnLayerAdd()
{
    m_canvas.AddLayer();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnLayerDelete()
{
    m_canvas.DeleteLayer();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnLayerUp()
{
    m_canvas.MoveLayer(+1);
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnLayerDown()
{
    m_canvas.MoveLayer(-1);
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnLayerMerge()
{
    m_canvas.MergeLayerDown();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    // 불투명도 슬라이더: 끄는 동안 바로 반영하고, 놓으면(TB_ENDTRACK) 실행 취소 묶기를 끝낸다
    if (pScrollBar && pScrollBar->GetSafeHwnd() == m_sliderOpacity.GetSafeHwnd())
    {
        const CLayeredDoc& doc = m_canvas.Document();
        m_canvas.SetLayerOpacity(doc.ActiveLayer(), m_sliderOpacity.GetPos());
        if (nSBCode == TB_ENDTRACK)
            m_canvas.EndLayerEdit();
        return;
    }
    CDialog::OnHScroll(nSBCode, nPos, pScrollBar);
}

// -----------------------------------------------------------------------------
// 파일
// -----------------------------------------------------------------------------

bool CMyPaintDlg::ConfirmDiscard()
{
    if (!m_canvas.IsModified())
        return true;
    const int answer = MessageBox(_T("변경 내용을 저장하시겠습니까?"), _T("MyPaint"),
                                  MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDCANCEL)
        return false;
    if (answer == IDYES)
        return SaveDocument(false);
    return true;    // IDNO: 저장하지 않고 계속
}

bool CMyPaintDlg::SaveDocument(bool saveAs)
{
    CString path = m_path;
    if (saveAs || path.IsEmpty())
    {
        LPCTSTR initialName = m_path.IsEmpty() ? _T("제목 없음.png") : static_cast<LPCTSTR>(m_path);
        CFileDialog dlg(FALSE, _T("png"), initialName,
                        OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST, kSaveFilter, this);
        if (dlg.DoModal() != IDOK)
            return false;

        path = dlg.GetPathName();
        CString ext = dlg.GetFileExt();
        ext.MakeLower();
        if (ext != _T("png") && ext != _T("bmp") && ext != _T("jpg") && ext != _T("jpeg"))
        {
            // 지원하지 않는 확장자면 선택한 형식의 확장자를 붙인다
            static const LPCTSTR kExts[] = { _T(".png"), _T(".bmp"), _T(".jpg") };
            DWORD filter = dlg.m_ofn.nFilterIndex;
            if (filter < 1 || filter > 3)
                filter = 1;
            path += kExts[filter - 1];
        }
    }

    if (FAILED(m_canvas.SaveImage(path)))
    {
        MessageBox(_T("파일을 저장하지 못했습니다."), _T("MyPaint"), MB_OK | MB_ICONERROR);
        return false;
    }

    m_path = path;
    m_canvas.SetModified(false);
    UpdateTitle();
    return true;
}

void CMyPaintDlg::OnFileNew()
{
    if (!ConfirmDiscard())
        return;
    m_canvas.NewDocument(kDefaultWidth, kDefaultHeight);
    m_path.Empty();
    UpdateTitle();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnFileOpen()
{
    if (!ConfirmDiscard())
        return;

    CFileDialog dlg(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY, kOpenFilter, this);
    if (dlg.DoModal() != IDOK)
        return;

    const CString path = dlg.GetPathName();
    if (!m_canvas.OpenImage(path))
    {
        MessageBox(_T("이미지를 열지 못했습니다."), _T("MyPaint"), MB_OK | MB_ICONERROR);
        return;
    }
    m_path = path;
    UpdateTitle();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnFileSave()
{
    SaveDocument(false);
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnFileSaveAs()
{
    SaveDocument(true);
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnUndo()
{
    m_canvas.Undo();
    m_canvas.SetFocus();
}

void CMyPaintDlg::OnRedo()
{
    m_canvas.Redo();
    m_canvas.SetFocus();
}

// -----------------------------------------------------------------------------
// 키보드 / 종료
// -----------------------------------------------------------------------------

BOOL CMyPaintDlg::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg->message == WM_KEYDOWN)
    {
        if (pMsg->wParam == VK_ESCAPE)
        {
            if (m_pickMode == PickMode::Click)
                EndClickPicking(true);      // 스포이트 취소, 원래 색으로
            else if (m_pickMode == PickMode::Drag)
                ::ReleaseCapture();         // 버튼이 캡처를 잃으면 취소 알림(Cancel)을 보낸다
            else
                m_canvas.CancelDrag();
            return TRUE;
        }
        if (pMsg->wParam == VK_RETURN)
            return TRUE;

        const bool ctrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (ctrl)
        {
            switch (pMsg->wParam)
            {
            case VK_OEM_PLUS:               // Ctrl + = / Ctrl + +  : 확대
            case VK_ADD:
                OnZoomIn();
                return TRUE;
            case VK_OEM_MINUS:              // Ctrl + -  : 축소
            case VK_SUBTRACT:
                OnZoomOut();
                return TRUE;
            case '0':                       // Ctrl + 0  : 100%
            case VK_NUMPAD0:
                OnZoomReset();
                return TRUE;
            case 'Z': OnUndo(); return TRUE;
            case 'Y': OnRedo(); return TRUE;
            case 'N':
                if (shift)
                    OnLayerAdd();       // Ctrl+Shift+N: 새 레이어
                else
                    OnFileNew();
                return TRUE;
            case 'O': OnFileOpen(); return TRUE;
            case 'S':
                if (shift)
                    OnFileSaveAs();
                else
                    OnFileSave();
                return TRUE;
            default:
                break;
            }
        }
    }
    return CDialog::PreTranslateMessage(pMsg);
}

void CMyPaintDlg::OnOK()
{
    // 의도적으로 비워 둠: 기본 동작은 대화 상자를 닫는다
}

void CMyPaintDlg::OnCancel()
{
    // 의도적으로 비워 둠: 닫기는 OnClose 에서 저장 확인 후 처리한다
}

void CMyPaintDlg::OnClose()
{
    // X 버튼, Alt+F4
    if (ConfirmDiscard())
        EndDialog(IDCANCEL);
}
