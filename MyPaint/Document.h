#pragma once

#include "Surface.h"

// =============================================================================
// CLayeredDoc : 레이어로 이루어진 그림 문서
//
//  레이어 하나 = 색 서피스 + 마스크 서피스
//   - GDI 는 32bpp DIB 의 알파 바이트를 제대로 다루지 못한다 (그린 곳의 알파를 0 으로 덮어쓴다).
//     그래서 "어디에 칠해졌는지"를 마스크 서피스에 따로 그린다. 흰색 = 칠해짐, 검정 = 투명.
//   - 그리기 도구는 같은 도형을 색 서피스(실제 색)와 마스크 서피스(흰색 / 지우개는 검정)에 함께 그린다.
//   - 맨 아래 "배경" 레이어는 처음부터 흰색으로 꽉 차 있고, 지우개도 흰색으로 칠한다 (Windows 그림판과 같다).
//
//  합성 (Composite)
//   - 아래 레이어부터 차례로, 보이는 레이어의 칠해진 픽셀만 불투명도에 맞춰 섞는다.
//   - 화면에서는 아무것도 없는 곳을 체크무늬로, 저장할 때는 흰색으로 채운다.
//
//  실행 취소 상태 (State)
//   - 문서 전체(레이어 목록 + 각 레이어 속성 + 픽셀)를 State 하나로 저장한다.
//   - 픽셀 사본은 shared_ptr 로 공유한다. 각 레이어는 "바뀔 때마다 올라가는 번호(version)"를 갖고,
//     지난번 사본 이후 바뀌지 않은 레이어는 사본을 새로 만들지 않고 그대로 가리킨다.
//     → 한 레이어에 그림을 그려도 실행 취소 기록에는 그 레이어 하나만큼의 메모리만 늘어난다.
// =============================================================================
class CLayeredDoc
{
public:
    struct LayerPixels                       // 레이어 하나의 픽셀 사본 (바뀌지 않으므로 여러 State 가 공유)
    {
        int width = 0;
        int height = 0;
        std::vector<uint32_t> color;         // 0x00RRGGBB
        std::vector<uint8_t> mask;           // 0 = 투명, 그 외 = 칠해짐 (메모리를 줄이려고 1바이트로 저장)
    };

    struct LayerState
    {
        CString name;
        bool visible = true;
        int opacity = 100;
        bool background = false;
        std::shared_ptr<const LayerPixels> pixels;
    };

    struct State
    {
        int width = 0;
        int height = 0;
        int active = 0;
        std::vector<LayerState> layers;
    };

    CLayeredDoc() = default;
    CLayeredDoc(const CLayeredDoc&) = delete;
    CLayeredDoc& operator=(const CLayeredDoc&) = delete;

    // 문서 (실패하면 기존 문서를 그대로 둔다)
    bool Create(int width, int height);
    bool OpenImage(LPCTSTR path);             // 이미지 한 장을 "배경" 레이어로 연다
    HRESULT SaveImage(LPCTSTR path) const;    // 모든 레이어를 흰 바탕에 합쳐서 저장한다

    int Width() const { return m_width; }
    int Height() const { return m_height; }
    bool Contains(int x, int y) const { return x >= 0 && y >= 0 && x < m_width && y < m_height; }

    // 레이어 정보 (번호 0 = 맨 아래)
    int LayerCount() const { return static_cast<int>(m_layers.size()); }
    bool IsValidLayer(int index) const { return index >= 0 && index < LayerCount(); }
    int ActiveLayer() const { return m_active; }
    void SetActiveLayer(int index);
    CString LayerName(int index) const;
    bool IsLayerVisible(int index) const;
    int LayerOpacity(int index) const;
    bool IsBackgroundLayer(int index) const;

    bool CanDeleteLayer() const { return m_layers.size() > 1; }
    bool CanMoveLayer(int delta) const;       // +1 = 위로, -1 = 아래로
    bool CanMergeDown() const;

    // 레이어 편집 (실행 취소 기록은 호출하는 쪽, 즉 CCanvas 가 남긴다)
    bool AddLayer();                          // 현재 레이어 바로 위에 빈 레이어를 만들고 선택한다
    bool DeleteLayer();                       // 현재 레이어를 지운다 (마지막 한 장은 지울 수 없다)
    bool MoveLayer(int delta);
    bool MergeDown();                         // 현재 레이어를 바로 아래 레이어에 합친다
    void SetLayerVisible(int index, bool visible);
    void SetLayerOpacity(int index, int opacity);

    // 현재 레이어에 그리기
    HDC ActiveColorHdc() const;
    HDC ActiveMaskHdc() const;
    bool IsActiveVisible() const { return IsLayerVisible(m_active); }
    bool IsActiveBackground() const { return IsBackgroundLayer(m_active); }
    void MarkActiveChanged();                 // GDI 로 그린 뒤 반드시 호출 (실행 취소 사본을 새로 만들도록)
    bool FillActive(int x, int y, COLORREF color);   // 현재 레이어 안에서 영역 채우기

    // 합성
    void Composite(CSurface& target, const CRect& area, bool checkerboard) const;
    COLORREF GetVisibleColor(int x, int y) const;    // 화면에 보이는 색 (스포이트)
    void LayerThumbnail(int index, int width, int height, std::vector<uint32_t>& out) const;

    // 실행 취소 / 다시 실행
    State CaptureState();
    bool RestoreState(const State& state);

private:
    struct Layer
    {
        CString name;
        bool visible = true;
        int opacity = 100;                    // 0 ~ 100 (%)
        bool background = false;
        CSurface color;
        CSurface mask;
        unsigned version = 0;                 // 픽셀이 바뀔 때마다 1 씩 올라간다
        std::shared_ptr<const LayerPixels> cache;   // version == cacheVersion 일 때의 픽셀 사본
        unsigned cacheVersion = 0;
    };

    static std::unique_ptr<Layer> MakeLayer(int width, int height, const CString& name, bool background);

    std::vector<std::unique_ptr<Layer>> m_layers;   // CSurface 는 복사할 수 없으므로 포인터로 보관
    int m_active = 0;
    int m_width = 0;
    int m_height = 0;
    int m_nextNumber = 1;                     // 새 레이어 이름 "레이어 N" 의 N
};
