#pragma once

#include "Document.h"
#include "Symmetry.h"

// =============================================================================
// CCanvas : 그림을 그리는 자식 창
//
//  - 문서(그림) = CLayeredDoc m_doc  (레이어 목록, 각 레이어는 색 + 마스크 픽셀)
//  - 그리기 도구는 "현재 레이어"에 그린다. 숨긴 레이어에는 그리지 않는다 (경고음).
//  - 화면 표시 = 레이어를 합성한 결과를 m_view 에 보관하고, 바뀐 영역(m_dirty)만 다시 합성한다.
//               OnPaint 에서는 메모리 DC(더블 버퍼)에 종이 카드 + m_view + 도형 미리보기 + 대칭 가이드를
//               그린 뒤 한 번에 화면으로 복사 → 깜빡임 없음
//  - 자유 그리기(연필/브러시/지우개)는 마우스가 움직일 때마다 레이어에 바로 그린다.
//  - 도형(직선/사각형/원)은 드래그 중에는 미리보기만 그리고, 마우스를 놓을 때 레이어에 확정한다.
//  - 실행 취소: 문서를 바꾸기 직전 상태(CLayeredDoc::State)를 m_undo 에 쌓는다 (최대 30단계).
//    레이어 추가 · 삭제 · 순서 · 합치기 · 보이기 · 불투명도 변경도 모두 되돌릴 수 있다.
//  - 확대/축소: 문서 좌표는 그대로 두고 화면에 그릴 때와 마우스 좌표를 바꿀 때만 비율을 적용한다.
//  - 부모 창(대화 상자)에는 WM_APP 메시지로 상태 변화를 알린다.
// =============================================================================

enum class Tool
{
    Pencil = 0,
    Brush,
    Eraser,
    Line,
    Rect,
    Ellipse,
    Fill,
    Picker,
    Count
};
constexpr int kToolCount = static_cast<int>(Tool::Count);

// 캔버스 → 부모 창 알림 메시지
#define WM_CANVAS_CHANGED     (WM_APP + 1)   // 그림 · 레이어 · 실행 취소 상태가 바뀜
#define WM_CANVAS_COLORPICKED (WM_APP + 2)   // 스포이트로 색을 고름 (wParam = COLORREF)
#define WM_CANVAS_CURSOR      (WM_APP + 3)   // 마우스 위치 (wParam = x, lParam = y, 캔버스 밖이면 -1)
#define WM_CANVAS_ZOOMED      (WM_APP + 4)   // 확대 비율이 바뀜

class CCanvas : public CWnd
{
public:
    CCanvas() = default;

    BOOL CreateCanvas(CWnd* parent, UINT id);

    // 문서
    bool NewDocument(int width, int height);
    bool OpenImage(LPCTSTR path);
    HRESULT SaveImage(LPCTSTR path) const;
    CSize DocSize() const { return CSize(m_doc.Width(), m_doc.Height()); }
    bool IsModified() const { return m_modified; }
    void SetModified(bool modified) { m_modified = modified; }
    const CLayeredDoc& Document() const { return m_doc; }

    // 레이어 (선택을 뺀 모든 변경은 실행 취소할 수 있다)
    void SelectLayer(int index);
    void AddLayer();
    void DeleteLayer();
    void MoveLayer(int delta);                  // +1 = 위로, -1 = 아래로
    void MergeLayerDown();
    void SetLayerVisible(int index, bool visible);
    void SetLayerOpacity(int index, int opacity);   // 같은 레이어를 연달아 바꾸면 실행 취소 한 단계로 묶는다
    void EndLayerEdit();                        // 묶기를 끝낸다 (불투명도 슬라이더를 놓았을 때)

    // 실행 취소 / 다시 실행
    bool CanUndo() const { return !m_undo.empty(); }
    bool CanRedo() const { return !m_redo.empty(); }
    void Undo();
    void Redo();

    // 도구 설정
    void SetTool(Tool tool);
    Tool GetTool() const { return m_tool; }
    void SetColor(COLORREF color) { m_color = color; }
    COLORREF GetColor() const { return m_color; }
    void SetPenWidth(int width) { m_penWidth = width < 1 ? 1 : width; }
    int GetPenWidth() const { return m_penWidth; }
    void SetSymmetry(SymmetryMode mode);
    SymmetryMode GetSymmetry() const { return m_symmetry.Mode(); }

    // Esc: 그리던 도형 취소
    void CancelDrag();

    // 화면 좌표 위치에 보이는 그림 색 (그림 밖이면 false) — 스포이트 버튼용
    bool ColorAtScreenPoint(CPoint screen, COLORREF& color) const;

    // 확대 / 축소 (12.5% ~ 1600%). 그림 데이터는 그대로이고 보여 주는 크기만 바뀐다.
    double GetZoom() const { return m_zoom; }
    void SetZoom(double zoom);                  // 창 가운데를 기준으로
    void ZoomIn();
    void ZoomOut();
    void ZoomToFit();                           // 그림 전체가 창에 들어오게

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
    afx_msg void OnCaptureChanged(CWnd* pWnd);
    afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg void OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
    afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
    DECLARE_MESSAGE_MAP()

private:
    // 좌표 변환: 화면(클라이언트) ↔ 문서 (확대 비율 반영)
    CPoint DocOrigin() const;
    CPoint ClientToDoc(CPoint client) const;
    int ZoomedWidth() const;                        // 화면에 보이는 그림 크기 (px)
    int ZoomedHeight() const;
    void ZoomAround(double zoom, CPoint anchor);    // anchor(클라이언트 좌표) 아래의 그림 위치를 고정한 채 확대/축소

    // 스크롤
    int ExtentWidth() const;
    int ExtentHeight() const;
    void UpdateScrollBars();
    void ScrollTo(int x, int y);
    int GetTrackPos(int bar);

    // 그리기
    int ToolWidth() const;
    COLORREF ToolColor() const;                     // 색 서피스에 칠할 색
    COLORREF MaskColor() const;                     // 마스크 서피스에 칠할 색 (흰색 = 칠함, 검정 = 지움)
    bool CanDrawOnActiveLayer() const;              // 숨긴 레이어면 false (경고음)
    void DrawStroke(CPoint from, CPoint to);        // 대칭을 적용해 현재 레이어에 선분을 그린다
    void DrawShapeWithSymmetry(HDC hdc, CPoint a, CPoint b, COLORREF color) const;
    void DrawGuides(HDC hdc) const;
    void FinishDrag();

    // 화면용 합성
    void MarkDirty(const CRect& rect);
    void MarkAllDirty();
    void UpdateView();                              // m_dirty 영역만 m_view 에 다시 합성

    // 상태 관리
    void PushUndo();                                // 지금 상태를 실행 취소 기록에 넣는다
    void PushUndoState(CLayeredDoc::State&& state); // 미리 저장해 둔 상태를 넣는다
    void OnLayersChanged();                         // 레이어 편집 뒤 공통 처리
    void OnDocumentChanged();                       // 크기 변경 반영 + 다시 그리기
    void NotifyParent(UINT message, WPARAM wParam = 0, LPARAM lParam = 0, bool post = false);

    CLayeredDoc m_doc;
    CSurface m_view;                                // 레이어 합성 결과 (투명한 곳은 체크무늬)
    CRect m_dirty = CRect(0, 0, 0, 0);              // m_view 에서 다시 합성해야 할 영역 (문서 좌표)
    CSymmetry m_symmetry;
    std::deque<CLayeredDoc::State> m_undo;
    std::deque<CLayeredDoc::State> m_redo;
    bool m_modified = false;
    int m_coalesceOpacityLayer = -1;                // 불투명도 변경을 묶고 있는 레이어 (-1 = 없음)

    Tool m_tool = Tool::Brush;
    COLORREF m_color = RGB(0, 0, 0);
    int m_penWidth = 4;

    bool m_dragging = false;
    CPoint m_start = CPoint(0, 0);     // 드래그 시작점 (문서 좌표)
    CPoint m_last = CPoint(0, 0);      // 자유 그리기의 직전 점
    CPoint m_current = CPoint(0, 0);   // 도형 미리보기의 끝점
    bool m_trackingLeave = false;      // WM_MOUSELEAVE 등록 여부

    int m_scrollX = 0;
    int m_scrollY = 0;
    double m_zoom = 1.0;               // 1.0 = 100%
};
