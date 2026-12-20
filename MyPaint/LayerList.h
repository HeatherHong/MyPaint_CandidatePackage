#pragma once

#include "Document.h"

// 레이어 목록 → 부모 창 알림: 눈 아이콘을 눌렀다 (wParam = 레이어 번호)
#define WM_LAYERLIST_TOGGLE (WM_APP + 10)

// =============================================================================
// CLayerList : 레이어 패널의 목록 (Owner Draw 리스트 박스, 크림 테마)
//
//  - 한 줄 = [눈 아이콘] [미리보기] 이름 ........ 불투명도%
//  - 위에 있는 레이어가 목록에서도 위에 온다 (목록 줄 번호 0 = 맨 위 레이어).
//  - 줄을 누르면 LBN_SELCHANGE 로 현재 레이어를 바꾸고,
//    눈 아이콘을 누르면 WM_LAYERLIST_TOGGLE 로 보이기/숨기기를 부모에게 알린다.
//  - 그림 데이터는 CLayeredDoc 에서 직접 읽는다 (목록은 보여 주기만 한다).
// =============================================================================
class CLayerList : public CListBox
{
public:
    BOOL CreateList(CWnd* parent, UINT id);
    void SetDocument(const CLayeredDoc* doc) { m_doc = doc; }
    void SetMetrics(int rowHeight, int eyeWidth, int thumbWidth, int thumbHeight);

    // 문서와 목록을 맞춘다 (레이어 수 · 순서 · 이름이 바뀌었으면 다시 만들고, 아니면 다시 그리기만)
    void Refresh();

    int LayerFromItem(int item) const;
    int ItemFromLayer(int layer) const;

protected:
    void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct) override;
    void MeasureItem(LPMEASUREITEMSTRUCT lpMeasureItemStruct) override;

    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    DECLARE_MESSAGE_MAP()

private:
    bool HandleEyeClick(CPoint point);      // 눈 아이콘 위를 눌렀으면 처리하고 true

    const CLayeredDoc* m_doc = nullptr;
    int m_rowHeight = 44;
    int m_eyeWidth = 32;
    int m_thumbWidth = 44;
    int m_thumbHeight = 30;
};
