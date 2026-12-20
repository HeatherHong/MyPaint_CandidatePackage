#pragma once

// =============================================================================
// 나만의 아이디어: 대칭 그리기 (Symmetry / Kaleidoscope drawing)
//
// 사용자가 한 번 그리면, 캔버스 중심을 기준으로 거울/회전 대칭인 위치에도
// 같은 획이 동시에 그려진다. 모든 도구(연필, 브러시, 지우개, 직선, 사각형,
// 원, 채우기)에 공통으로 적용된다.
//
// 구현 아이디어:
//   중심 C 에 대한 상대 좌표 (dx, dy) 에 8가지 변환 중 몇 개를 적용한다.
//     0: ( dx,  dy) 원본              1: (-dx,  dy) 좌우 반전
//     2: ( dx, -dy) 상하 반전          3: (-dx, -dy) 180° 회전
//     4: ( dy,  dx) 대각선 반전        5: (-dy,  dx) 90° 회전
//     6: ( dy, -dx) 270° 회전          7: (-dy, -dx) 반대 대각선 반전
//   모드별로 사용하는 변환:
//     좌우 = {0,1}, 상하 = {0,2}, 4방향 = {0,1,2,3}, 8방향(만화경) = {0..7}
//   이 변환들은 모두 축에 평행한 사각형을 다시 축에 평행한 사각형으로 보내므로,
//   사각형/원은 두 꼭짓점만 변환하면 된다.
// =============================================================================

enum class SymmetryMode
{
    None = 0,
    Vertical,      // 세로 축 기준 좌우 대칭
    Horizontal,    // 가로 축 기준 상하 대칭
    Quad,          // 4방향
    Kaleido8,      // 8방향 (만화경)
};

class CSymmetry
{
public:
    void SetMode(SymmetryMode mode) { m_mode = mode; }
    SymmetryMode Mode() const { return m_mode; }

    void SetCenter(CPoint center) { m_center = center; }
    CPoint Center() const { return m_center; }

    // 현재 모드에서 한 점이 몇 개의 점으로 복제되는지 (대칭 없음 = 1)
    int Count() const;

    // index 번째 대칭 변환을 점 p 에 적용한 결과
    CPoint Apply(int index, CPoint p) const;

private:
    SymmetryMode m_mode = SymmetryMode::None;
    CPoint m_center = CPoint(0, 0);
};
