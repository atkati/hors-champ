#pragma once

namespace hc {

// Toutes les dimensions de mise en page sont en DIP (1/96 de pouce).
// Direct2D applique le facteur DPI de la fenêtre ; les tests de collision
// convertissent les coordonnées souris en DIP avant d'appeler ces fonctions.
struct RectF {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    float Width() const { return right - left; }
    float Height() const { return bottom - top; }
    float CenterX() const { return (left + right) * 0.5f; }
    float CenterY() const { return (top + bottom) * 0.5f; }
    bool Contains(float x, float y) const {
        return x >= left && x < right && y >= top && y < bottom;
    }
};

constexpr float kTitlebarH = 52.0f;
constexpr float kPadX = 26.0f;
constexpr float kScrollGutter = 10.0f;
constexpr float kRowH = 82.0f;
constexpr float kRowGap = 10.0f;
constexpr float kHeadingTop = 66.0f;
constexpr float kSubtitleTop = 103.0f;
constexpr float kListTop = 140.0f;
constexpr float kFooterH = 18.0f;
constexpr float kFooterBottom = 18.0f;
constexpr float kButtonW = 130.0f;
constexpr float kButtonH = 38.0f;
constexpr float kButtonInset = 16.0f;
constexpr float kIconSize = 40.0f;
constexpr float kErrorH = 46.0f;
constexpr float kErrorGap = 12.0f;
constexpr float kMinWindowW = 640.0f;
constexpr float kMinWindowH = 460.0f;
constexpr float kInitialW = 920.0f;
constexpr float kInitialH = 640.0f;

struct ChromeLayout {
    RectF titlebar;
    RectF logo;
    RectF wordmark;
    RectF refresh;
    RectF minimize;
    RectF maximize;
    RectF close;
};

struct RowLayout {
    RectF row;
    RectF icon;
    RectF name;
    RectF title;
    RectF meta;
    RectF button;
};

struct ContentLayout {
    RectF heading;
    RectF subtitle;
    RectF errorBanner;
    RectF list;
    RectF footerLeft;
    RectF footerRight;
};

struct ScrollMetrics {
    bool visible = false;
    float contentHeight = 0.0f;
    float maxScroll = 0.0f;
    RectF track;
    RectF thumb;
    RectF hitArea;
};

ChromeLayout ComputeChrome(float width);
RowLayout ComputeRowLayout(float width, float rowTop);
ContentLayout ComputeContent(float width, float height, bool hasError);
ScrollMetrics ComputeScroll(float width, const RectF& list, int rowCount, float scrollOffset);

} // namespace hc
