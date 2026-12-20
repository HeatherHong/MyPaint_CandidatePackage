#pragma once

#include "Canvas.h"
#include "CreamButton.h"
#include "LayerList.h"
#include "ColorWheel.h"
#include "EyedropperButton.h"

// =============================================================================
// CMyPaintDlg : 메인 대화 상자 (크림 테마)
//  - 위쪽: 도구 모음 2줄  → 모두 코드로 생성
//      1행: 파일 | 실행 취소 · 다시 실행 | 도구 8개
//      2행: 현재 색 · 색 편집 · 팔레트 | 두께 6단계 | 대칭 5가지
//  - 가운데: CCanvas
//  - 오른쪽: 색상환(HSV) + 레이어 패널 (목록 · 추가/삭제/병합/순서 버튼 · 불투명도 슬라이더)
//  - 아래쪽: 상태 표시줄 (캔버스 크기, 마우스 위치, 대칭 모드, 단축키 안내)
//  - 버튼은 CCreamButton(캡슐 모양 Owner Draw), 팔레트는 대화 상자에 GDI+ 로 직접 그린 원
// =============================================================================
class CMyPaintDlg : public CDialog
{
public:
    explicit CMyPaintDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_MYPAINT_DIALOG };
#endif

    static constexpr int kWidthCount = 6;       // 두께 단계 수
    static constexpr int kSymmetryCount = 5;    // SymmetryMode 개수

protected:
    void DoDataExchange(CDataExchange* pDX) override;
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* pMsg) override;
    void OnOK() override;        // Enter 로 프로그램이 닫히지 않도록 비워 둔다
    void OnCancel() override;    // Esc 로 프로그램이 닫히지 않도록 비워 둔다

    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    afx_msg void OnClose();

    afx_msg void OnFileNew();
    afx_msg void OnFileOpen();
    afx_msg void OnFileSave();
    afx_msg void OnFileSaveAs();
    afx_msg void OnUndo();
    afx_msg void OnRedo();
    afx_msg void OnEditColor();
    afx_msg void OnToolClicked(UINT id);
    afx_msg void OnWidthClicked(UINT id);
    afx_msg void OnSymmetryClicked(UINT id);
    afx_msg void OnLayerSelChange();
    afx_msg void OnLayerAdd();
    afx_msg void OnLayerDelete();
    afx_msg void OnLayerUp();
    afx_msg void OnLayerDown();
    afx_msg void OnLayerMerge();
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg LRESULT OnLayerToggle(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnColorWheelChanged(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnEyedropper(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnCanvasZoomed(WPARAM wParam, LPARAM lParam);
    afx_msg void OnZoomOut();
    afx_msg void OnZoomReset();
    afx_msg void OnZoomIn();
    afx_msg void OnZoomFit();

    afx_msg LRESULT OnCanvasChanged(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnCanvasColorPicked(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnCanvasCursor(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnDpiChanged(WPARAM wParam, LPARAM lParam);

    DECLARE_MESSAGE_MAP()

private:
    // 96 DPI 기준 픽셀 값을 현재 DPI 에 맞게 바꾼다 (고해상도 모니터 대응)
    int S(int value) const { return MulDiv(value, m_dpi, 96); }

    void CreateUiFont(CFont& font) const;
    void CreateControls();
    void Layout();
    void LayoutPanel();                // 오른쪽 패널만 다시 배치 (경계선을 끌 때도 사용)
    bool HitTestSplitter(CPoint point) const;   // 색상환 | 레이어 경계선 위인지

    // 스포이트 버튼 (색상환 옆)
    enum class PickMode { None, Click, Drag };
    bool SampleColorAt(CPoint screen, COLORREF& color) const;   // 화면 어디든 그 자리의 색
    void StartClickPicking();
    void EndClickPicking(bool cancel);
    void SelectTool(Tool tool);
    void SelectWidth(int index);
    void SelectSymmetry(SymmetryMode mode);
    void SetCurrentColor(COLORREF color);
    void InvalidateToolbar();
    int HitTestPalette(CPoint point) const;     // 팔레트 색 칸 번호, 없으면 -1

    void UpdateTitle();
    void UpdateCommandState();
    void UpdateStatus();
    void RefreshLayerPanel();          // 레이어 목록 · 버튼 활성화 · 불투명도 슬라이더를 문서에 맞춘다

    bool ConfirmDiscard();             // 저장 안 한 변경이 있으면 물어본다. 계속해도 되면 true
    bool SaveDocument(bool saveAs);

    HICON m_hIcon = nullptr;
    HICON m_hIconSmall = nullptr;
    int m_dpi = 96;
    CFont m_font;
    CBrush m_bgBrush;                  // 크림 배경 (대화 상자, 글자 라벨)
    CBrush m_statusBrush;              // 상태 표시줄 배경

    CCanvas m_canvas;
    CCreamButton m_btnNew;
    CCreamButton m_btnOpen;
    CCreamButton m_btnSave;
    CCreamButton m_btnSaveAs;
    CCreamButton m_btnUndo;
    CCreamButton m_btnRedo;
    CCreamButton m_btnColor;
    CCreamButton m_toolButtons[kToolCount];
    CCreamButton m_widthButtons[kWidthCount];
    CCreamButton m_symmetryButtons[kSymmetryCount];
    CStatic m_lblWidth;
    CStatic m_lblSymmetry;
    CStatic m_status;

    // 색상환
    CStatic m_lblColor;
    CColorWheel m_colorWheel;
    CEyedropperButton m_btnPicker;
    PickMode m_pickMode = PickMode::None;
    COLORREF m_colorBeforePick = RGB(0, 0, 0);     // 취소하면 돌아갈 색

    // 확대/축소 (상태 표시줄 오른쪽)
    CCreamButton m_btnZoomOut;
    CCreamButton m_btnZoomReset;       // 지금 비율 표시, 누르면 100%
    CCreamButton m_btnZoomIn;
    CCreamButton m_btnZoomFit;

    // 레이어 패널
    CStatic m_lblLayers;
    CLayerList m_layerList;
    CCreamButton m_btnLayerAdd;
    CCreamButton m_btnLayerDelete;
    CCreamButton m_btnLayerMerge;
    CCreamButton m_btnLayerUp;
    CCreamButton m_btnLayerDown;
    CStatic m_lblOpacity;
    CSliderCtrl m_sliderOpacity;
    CStatic m_lblOpacityValue;
    std::vector<CWnd*> m_fontTargets;  // DPI 가 바뀌면 글꼴을 다시 적용할 컨트롤

    int m_toolbarHeight = 0;
    int m_statusHeight = 0;
    int m_panelLeft = 0;               // 오른쪽 패널의 왼쪽 x (캔버스 오른쪽 끝)
    int m_panelDividerY = 0;           // 패널 안 색상환 | 레이어 경계선의 y
    int m_colorTop = 0;                // 색상환 컨트롤의 위쪽 y
    int m_wheelDiameter = 0;           // 지금 색상환 지름 (px)
    int m_wheelSize96 = 0;             // 사용자가 경계선을 끌어 정한 지름 (96 DPI 기준, 0 = 자동)
    bool m_splitterDragging = false;   // 경계선을 끄는 중
    int m_splitterOffset = 0;          // 누른 곳과 경계선 사이 간격
    CRect m_colorRect;                 // 현재 색 표시 원
    std::vector<CRect> m_paletteRects; // 팔레트 색 칸 (원)
    std::vector<CRect> m_separators;   // 도구 모음 그룹 사이 세로 구분선
    int m_widthIndex = 0;

    CString m_path;                    // 현재 파일 경로 (비어 있으면 "제목 없음")
    CPoint m_cursor = CPoint(-1, -1);  // 상태 표시줄용 마우스 위치 (문서 좌표)
};
