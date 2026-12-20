#include "pch.h"
#include "Document.h"

namespace
{
constexpr uint32_t kRgbMask = 0x00FFFFFF;
constexpr uint32_t kMaskOn = 0x00FFFFFF;          // 마스크 서피스의 "칠해짐" (흰색)
constexpr uint32_t kTransparentKey = 0xFF000000;  // 채우기에서 "투명"을 뜻하는 값 (실제 색 0x00RRGGBB 와 겹치지 않는다)

uint32_t ToPixel(COLORREF c)
{
    // COLORREF 는 0x00BBGGRR, DIB 픽셀은 0x00RRGGBB 이므로 R 과 B 위치를 바꾼다
    return (static_cast<uint32_t>(GetRValue(c)) << 16) |
           (static_cast<uint32_t>(GetGValue(c)) << 8) |
           static_cast<uint32_t>(GetBValue(c));
}

COLORREF ToColorRef(uint32_t p)
{
    return RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
}

bool IsMaskOn(uint32_t maskPixel)
{
    return (maskPixel & 0xFF) != 0;              // 마스크는 흰색/검정만 쓰므로 파란 채널만 보면 된다
}

int OpacityToAlpha(int opacity)
{
    return opacity * 255 / 100;                  // 0 ~ 100 % → 0 ~ 255
}

// src 를 alpha(0 ~ 255) 만큼 dst 위에 섞는다
uint32_t Blend(uint32_t dst, uint32_t src, int alpha)
{
    const uint32_t a = static_cast<uint32_t>(alpha);
    const uint32_t inv = 255u - a;
    const uint32_t r = (((src >> 16) & 0xFF) * a + ((dst >> 16) & 0xFF) * inv + 127u) / 255u;
    const uint32_t g = (((src >> 8) & 0xFF) * a + ((dst >> 8) & 0xFF) * inv + 127u) / 255u;
    const uint32_t b = ((src & 0xFF) * a + (dst & 0xFF) * inv + 127u) / 255u;
    return (r << 16) | (g << 8) | b;
}

// 투명한 곳을 나타내는 크림색 체크무늬 (cell 픽셀 단위, cell 은 2 의 거듭제곱 자릿수)
uint32_t CheckerPixel(int x, int y, int shift)
{
    return (((x >> shift) ^ (y >> shift)) & 1) ? 0x00EEE6DAu : 0x00FFFDF8u;
}
}

// -----------------------------------------------------------------------------
// 문서
// -----------------------------------------------------------------------------

std::unique_ptr<CLayeredDoc::Layer> CLayeredDoc::MakeLayer(int width, int height, const CString& name, bool background)
{
    std::unique_ptr<Layer> layer(new Layer());
    layer->name = name;
    layer->background = background;
    // 배경 레이어는 흰색으로 꽉 찬 상태(마스크 전부 흰색), 일반 레이어는 전부 투명(마스크 전부 검정)
    if (!layer->color.Create(width, height, RGB(255, 255, 255)) ||
        !layer->mask.Create(width, height, background ? RGB(255, 255, 255) : RGB(0, 0, 0)))
    {
        return nullptr;
    }
    return layer;
}

bool CLayeredDoc::Create(int width, int height)
{
    std::unique_ptr<Layer> background = MakeLayer(width, height, _T("배경"), true);
    if (!background)
        return false;

    m_layers.clear();
    m_layers.push_back(std::move(background));
    m_width = width;
    m_height = height;
    m_active = 0;
    m_nextNumber = 1;
    return true;
}

bool CLayeredDoc::OpenImage(LPCTSTR path)
{
    std::unique_ptr<Layer> background(new Layer());
    background->name = _T("배경");
    background->background = true;
    if (!background->color.LoadFromFile(path))
        return false;
    const int width = background->color.Width();
    const int height = background->color.Height();
    if (!background->mask.Create(width, height, RGB(255, 255, 255)))
        return false;

    m_layers.clear();
    m_layers.push_back(std::move(background));
    m_width = width;
    m_height = height;
    m_active = 0;
    m_nextNumber = 1;
    return true;
}

HRESULT CLayeredDoc::SaveImage(LPCTSTR path) const
{
    CSurface flat;
    if (!flat.Create(m_width, m_height))
        return E_FAIL;
    Composite(flat, CRect(0, 0, m_width, m_height), false);   // 투명한 곳은 흰색
    return flat.SaveToFile(path);
}

// -----------------------------------------------------------------------------
// 레이어 정보 / 편집
// -----------------------------------------------------------------------------

void CLayeredDoc::SetActiveLayer(int index)
{
    if (IsValidLayer(index))
        m_active = index;
}

CString CLayeredDoc::LayerName(int index) const
{
    return IsValidLayer(index) ? m_layers[index]->name : CString();
}

bool CLayeredDoc::IsLayerVisible(int index) const
{
    return IsValidLayer(index) && m_layers[index]->visible;
}

int CLayeredDoc::LayerOpacity(int index) const
{
    return IsValidLayer(index) ? m_layers[index]->opacity : 100;
}

bool CLayeredDoc::IsBackgroundLayer(int index) const
{
    return IsValidLayer(index) && m_layers[index]->background;
}

bool CLayeredDoc::CanMoveLayer(int delta) const
{
    return (delta == 1 || delta == -1) && IsValidLayer(m_active) && IsValidLayer(m_active + delta);
}

bool CLayeredDoc::CanMergeDown() const
{
    // 숨긴 레이어를 합치면 보이지 않던 그림이 갑자기 나타나므로 막는다
    return m_active > 0 && IsValidLayer(m_active) && m_layers[m_active]->visible;
}

bool CLayeredDoc::AddLayer()
{
    CString name;
    name.Format(_T("레이어 %d"), m_nextNumber);
    std::unique_ptr<Layer> layer = MakeLayer(m_width, m_height, name, false);
    if (!layer)
        return false;

    ++m_nextNumber;
    m_layers.insert(m_layers.begin() + (m_active + 1), std::move(layer));
    ++m_active;
    return true;
}

bool CLayeredDoc::DeleteLayer()
{
    if (!CanDeleteLayer() || !IsValidLayer(m_active))
        return false;
    m_layers.erase(m_layers.begin() + m_active);
    if (m_active > 0)
        --m_active;          // 지운 레이어 바로 아래 레이어를 선택한다
    return true;
}

bool CLayeredDoc::MoveLayer(int delta)
{
    if (!CanMoveLayer(delta))
        return false;
    std::swap(m_layers[m_active], m_layers[m_active + delta]);
    m_active += delta;
    return true;
}

bool CLayeredDoc::MergeDown()
{
    if (!CanMergeDown())
        return false;

    Layer& upper = *m_layers[m_active];
    Layer& lower = *m_layers[m_active - 1];
    const uint32_t* upperColor = upper.color.Bits();
    const uint32_t* upperMask = upper.mask.Bits();
    uint32_t* lowerColor = lower.color.Bits();
    uint32_t* lowerMask = lower.mask.Bits();
    const int alpha = OpacityToAlpha(upper.opacity);

    const size_t count = static_cast<size_t>(m_width) * static_cast<size_t>(m_height);
    for (size_t i = 0; i < count; ++i)
    {
        if (!IsMaskOn(upperMask[i]))
            continue;
        const uint32_t src = upperColor[i] & kRgbMask;
        if (IsMaskOn(lowerMask[i]))
        {
            lowerColor[i] = Blend(lowerColor[i] & kRgbMask, src, alpha);
        }
        else
        {
            // 아래가 비어 있으면 색을 그대로 옮긴다.
            // (마스크는 칠해짐/투명 두 가지뿐이라 반투명 상태로는 남길 수 없다)
            lowerColor[i] = src;
            lowerMask[i] = kMaskOn;
        }
    }
    ++lower.version;

    m_layers.erase(m_layers.begin() + m_active);
    --m_active;
    return true;
}

void CLayeredDoc::SetLayerVisible(int index, bool visible)
{
    if (IsValidLayer(index))
        m_layers[index]->visible = visible;
}

void CLayeredDoc::SetLayerOpacity(int index, int opacity)
{
    if (!IsValidLayer(index))
        return;
    m_layers[index]->opacity = opacity < 0 ? 0 : (opacity > 100 ? 100 : opacity);
}

// -----------------------------------------------------------------------------
// 현재 레이어에 그리기
// -----------------------------------------------------------------------------

HDC CLayeredDoc::ActiveColorHdc() const
{
    return IsValidLayer(m_active) ? m_layers[m_active]->color.Hdc() : nullptr;
}

HDC CLayeredDoc::ActiveMaskHdc() const
{
    return IsValidLayer(m_active) ? m_layers[m_active]->mask.Hdc() : nullptr;
}

void CLayeredDoc::MarkActiveChanged()
{
    if (IsValidLayer(m_active))
        ++m_layers[m_active]->version;
}

bool CLayeredDoc::FillActive(int x, int y, COLORREF color)
{
    if (!Contains(x, y) || !IsValidLayer(m_active))
        return false;

    Layer& layer = *m_layers[m_active];
    uint32_t* colors = layer.color.Bits();
    uint32_t* masks = layer.mask.Bits();
    const int width = m_width;

    // 픽셀의 "값": 칠해진 곳은 그 색, 투명한 곳은 kTransparentKey
    auto valueAt = [&](int px, int py) -> uint32_t {
        const size_t i = static_cast<size_t>(py) * width + px;
        return IsMaskOn(masks[i]) ? (colors[i] & kRgbMask) : kTransparentKey;
    };

    const uint32_t target = valueAt(x, y);       // 클릭한 곳의 원래 값
    const uint32_t replacement = ToPixel(color);
    if (target == replacement)
        return false;                             // 이미 같은 색이면 할 일 없음

    // 스캔라인 채우기 (재귀를 쓰지 않아 큰 영역에서도 스택 오버플로가 없다):
    //  1) 스택에서 시작점을 꺼내 같은 값이 이어지는 가로 구간 [left, right] 를 찾는다
    //  2) 그 구간을 새 색으로 칠한다 (마스크도 "칠해짐"으로)
    //  3) 바로 위/아래 줄에서 아직 target 값인 구간마다 시작점을 하나씩 스택에 넣는다
    std::vector<POINT> stack;
    stack.push_back(POINT{ x, y });

    while (!stack.empty())
    {
        const POINT p = stack.back();
        stack.pop_back();

        const int py = p.y;
        if (valueAt(p.x, py) != target)
            continue;

        int left = p.x;
        while (left > 0 && valueAt(left - 1, py) == target)
            --left;
        int right = p.x;
        while (right < m_width - 1 && valueAt(right + 1, py) == target)
            ++right;

        for (int i = left; i <= right; ++i)
        {
            const size_t index = static_cast<size_t>(py) * width + i;
            colors[index] = replacement;
            masks[index] = kMaskOn;
        }

        const int neighborRows[2] = { py - 1, py + 1 };
        for (int ny : neighborRows)
        {
            if (ny < 0 || ny >= m_height)
                continue;
            bool inSpan = false;
            for (int i = left; i <= right; ++i)
            {
                const bool match = valueAt(i, ny) == target;
                if (match && !inSpan)
                {
                    stack.push_back(POINT{ i, ny });
                    inSpan = true;
                }
                else if (!match)
                {
                    inSpan = false;
                }
            }
        }
    }

    ++layer.version;
    return true;
}

// -----------------------------------------------------------------------------
// 합성
// -----------------------------------------------------------------------------

void CLayeredDoc::Composite(CSurface& target, const CRect& area, bool checkerboard) const
{
    if (!target.IsValid() || target.Width() != m_width || target.Height() != m_height)
        return;

    CRect r;
    if (!r.IntersectRect(&area, CRect(0, 0, m_width, m_height)))
        return;     // 다시 그릴 곳이 없다

    struct Source
    {
        const uint32_t* color;
        const uint32_t* mask;
        int alpha;
    };
    std::vector<Source> sources;            // 아래 레이어부터
    for (const std::unique_ptr<Layer>& layer : m_layers)
    {
        if (layer->visible && layer->opacity > 0)
            sources.push_back(Source{ layer->color.Bits(), layer->mask.Bits(), OpacityToAlpha(layer->opacity) });
    }

    uint32_t* out = target.Bits();
    for (int y = r.top; y < r.bottom; ++y)
    {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(m_width);
        for (int x = r.left; x < r.right; ++x)
        {
            const size_t i = row + static_cast<size_t>(x);
            uint32_t pixel = checkerboard ? CheckerPixel(x, y, 3) : 0x00FFFFFFu;
            for (const Source& s : sources)
            {
                if (!IsMaskOn(s.mask[i]))
                    continue;
                const uint32_t c = s.color[i] & kRgbMask;
                pixel = s.alpha >= 255 ? c : Blend(pixel, c, s.alpha);
            }
            out[i] = pixel;
        }
    }
}

COLORREF CLayeredDoc::GetVisibleColor(int x, int y) const
{
    if (!Contains(x, y))
        return RGB(255, 255, 255);

    const size_t i = static_cast<size_t>(y) * static_cast<size_t>(m_width) + static_cast<size_t>(x);
    uint32_t pixel = 0x00FFFFFFu;           // 아무것도 없는 곳은 저장할 때처럼 흰색으로 본다
    for (const std::unique_ptr<Layer>& layer : m_layers)
    {
        if (!layer->visible || layer->opacity <= 0 || !IsMaskOn(layer->mask.Bits()[i]))
            continue;
        const uint32_t c = layer->color.Bits()[i] & kRgbMask;
        const int alpha = OpacityToAlpha(layer->opacity);
        pixel = alpha >= 255 ? c : Blend(pixel, c, alpha);
    }
    return ToColorRef(pixel);
}

void CLayeredDoc::LayerThumbnail(int index, int width, int height, std::vector<uint32_t>& out) const
{
    if (width <= 0 || height <= 0)
    {
        out.clear();
        return;
    }
    out.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0x00FFFDF8u);
    if (!IsValidLayer(index) || m_width <= 0 || m_height <= 0)
        return;

    const Layer& layer = *m_layers[index];
    const uint32_t* colors = layer.color.Bits();
    const uint32_t* masks = layer.mask.Bits();
    const int alpha = OpacityToAlpha(layer.opacity);

    // 가장 가까운 픽셀을 골라 축소한다 (작은 미리보기라 이 정도면 충분하다)
    for (int ty = 0; ty < height; ++ty)
    {
        const int sy = static_cast<int>(static_cast<long long>(ty) * m_height / height);
        for (int tx = 0; tx < width; ++tx)
        {
            const int sx = static_cast<int>(static_cast<long long>(tx) * m_width / width);
            const size_t si = static_cast<size_t>(sy) * static_cast<size_t>(m_width) + static_cast<size_t>(sx);
            uint32_t pixel = CheckerPixel(tx, ty, 2);
            if (IsMaskOn(masks[si]))
                pixel = Blend(pixel, colors[si] & kRgbMask, alpha);
            out[static_cast<size_t>(ty) * static_cast<size_t>(width) + static_cast<size_t>(tx)] = pixel;
        }
    }
}

// -----------------------------------------------------------------------------
// 실행 취소 상태
// -----------------------------------------------------------------------------

CLayeredDoc::State CLayeredDoc::CaptureState()
{
    State state;
    state.width = m_width;
    state.height = m_height;
    state.active = m_active;

    const size_t count = static_cast<size_t>(m_width) * static_cast<size_t>(m_height);
    for (const std::unique_ptr<Layer>& layerPtr : m_layers)
    {
        Layer& layer = *layerPtr;

        // 지난번 사본 이후 바뀐 레이어만 새로 복사한다. 바뀌지 않았으면 이전 사본을 그대로 공유한다.
        if (!layer.cache || layer.cacheVersion != layer.version)
        {
            std::shared_ptr<LayerPixels> pixels = std::make_shared<LayerPixels>();
            pixels->width = m_width;
            pixels->height = m_height;
            const uint32_t* colors = layer.color.Bits();
            const uint32_t* masks = layer.mask.Bits();
            pixels->color.assign(colors, colors + count);
            pixels->mask.resize(count);
            for (size_t i = 0; i < count; ++i)
                pixels->mask[i] = IsMaskOn(masks[i]) ? 1 : 0;

            layer.cache = pixels;
            layer.cacheVersion = layer.version;
        }

        LayerState ls;
        ls.name = layer.name;
        ls.visible = layer.visible;
        ls.opacity = layer.opacity;
        ls.background = layer.background;
        ls.pixels = layer.cache;
        state.layers.push_back(ls);
    }
    return state;
}

bool CLayeredDoc::RestoreState(const State& state)
{
    if (state.layers.empty() || state.width <= 0 || state.height <= 0)
        return false;

    // 새 레이어 목록을 모두 만든 뒤에 바꾼다 (중간에 실패해도 지금 문서는 그대로)
    const size_t count = static_cast<size_t>(state.width) * static_cast<size_t>(state.height);
    std::vector<std::unique_ptr<Layer>> layers;
    for (const LayerState& ls : state.layers)
    {
        if (!ls.pixels || ls.pixels->color.size() != count || ls.pixels->mask.size() != count)
            return false;

        std::unique_ptr<Layer> layer = MakeLayer(state.width, state.height, ls.name, ls.background);
        if (!layer)
            return false;
        layer->visible = ls.visible;
        layer->opacity = ls.opacity;

        uint32_t* colors = layer->color.Bits();
        uint32_t* masks = layer->mask.Bits();
        memcpy(colors, ls.pixels->color.data(), count * sizeof(uint32_t));
        for (size_t i = 0; i < count; ++i)
            masks[i] = ls.pixels->mask[i] ? kMaskOn : 0u;

        layer->cache = ls.pixels;             // 이 사본과 같은 상태이므로 다음 기록 때 그대로 공유된다
        layer->cacheVersion = layer->version;
        layers.push_back(std::move(layer));
    }

    m_layers.swap(layers);
    m_width = state.width;
    m_height = state.height;
    m_active = (state.active >= 0 && state.active < LayerCount()) ? state.active : LayerCount() - 1;
    return true;
}
