#pragma once

// =============================================================================
// 크림(Cream) 테마
//
//  - 순수한 검정 / 흰색 대신 따뜻하고 채도가 낮은 크림 · 밀크티 · 캐러멜 · 코코아 색을 쓴다.
//  - 둥근 도형(버튼, 색 칸, 캔버스 카드)은 GDI+ 로 안티앨리어싱해서 부드럽게 그리고,
//    글자는 ClearType 이 적용되는 GDI(DrawText)로 그린다.
//  - 색 값을 이 파일 한 곳에 모아 두어, 테마를 바꿀 때 여기만 고치면 된다.
//
//  주의: 그림 문서(Surface)의 배경과 지우개 색은 테마와 상관없이 흰색이다.
//        저장한 이미지가 테마 색에 물들지 않게 하기 위해서다.
// =============================================================================
namespace Theme
{
// 배경
constexpr COLORREF Window         = RGB(250, 243, 232);   // 창 · 도구 모음 배경 (크림)
constexpr COLORREF Workspace      = RGB(242, 232, 217);   // 캔버스 뒤 작업 영역 (조금 진한 크림)
constexpr COLORREF Paper          = RGB(255, 253, 248);   // 캔버스를 감싸는 종이 카드 (따뜻한 흰색)
constexpr COLORREF StatusBar      = RGB(245, 236, 223);   // 상태 표시줄
constexpr COLORREF Border         = RGB(232, 220, 203);   // 구분선 · 테두리 (연한 살구색)
constexpr COLORREF Shadow         = RGB(150, 120, 90);    // 그림자 (알파와 함께 사용)

// 버튼
constexpr COLORREF Button         = RGB(239, 226, 208);   // 밀크티
constexpr COLORREF ButtonHover    = RGB(233, 215, 192);
constexpr COLORREF ButtonPressed  = RGB(224, 203, 177);
constexpr COLORREF ButtonBorder   = RGB(226, 209, 186);
constexpr COLORREF ButtonDisabled = RGB(245, 238, 228);
constexpr COLORREF Accent         = RGB(200, 162, 124);   // 선택 · 강조 (캐러멜)
constexpr COLORREF AccentHover    = RGB(188, 148, 108);

// 글자
constexpr COLORREF Text           = RGB(110, 90, 75);     // 코코아
constexpr COLORREF TextStrong     = RGB(80, 60, 48);      // 진한 코코아 (선택된 버튼 위 글자)
constexpr COLORREF TextDisabled   = RGB(190, 176, 160);

// 캔버스 위 대칭 축 가이드 (흰 종이와 파스텔 색 위에서도 잘 보이는 테라코타)
constexpr COLORREF Guide          = RGB(214, 128, 104);

Gdiplus::Color ToColor(COLORREF color, BYTE alpha = 255);

// 둥근 사각형. radius 는 너비/높이의 절반을 넘지 않도록 자동으로 줄어든다 (높이의 절반이면 캡슐 모양)
void FillRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, Gdiplus::REAL radius, const Gdiplus::Color& color);
void DrawRoundRect(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, Gdiplus::REAL radius, const Gdiplus::Color& color, Gdiplus::REAL width);

// 원 (중심 cx, cy / 반지름 r)
void FillCircle(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL r, const Gdiplus::Color& color);
void DrawCircle(Gdiplus::Graphics& g, Gdiplus::REAL cx, Gdiplus::REAL cy, Gdiplus::REAL r, const Gdiplus::Color& color, Gdiplus::REAL width);
}
