#include "layout.h"

#include <algorithm>

namespace hc {

ChromeLayout ComputeChrome(float width) {
    ChromeLayout c;
    c.titlebar = RectF{0.0f, 0.0f, width, kTitlebarH};
    c.logo = RectF{22.0f, 12.0f, 50.0f, 40.0f};
    c.wordmark = RectF{58.0f, 0.0f, std::max(58.0f, width - 184.0f), kTitlebarH};

    const float buttonTop = 10.0f;
    const float buttonBottom = buttonTop + 32.0f;
    c.close = RectF{width - 54.0f, buttonTop, width - 12.0f, buttonBottom};
    c.maximize = RectF{c.close.left - 42.0f, buttonTop, c.close.left, buttonBottom};
    c.minimize = RectF{c.maximize.left - 42.0f, buttonTop, c.maximize.left, buttonBottom};
    c.refresh = RectF{c.minimize.left - 8.0f - 38.0f, buttonTop, c.minimize.left - 8.0f, buttonBottom};
    return c;
}

RowLayout ComputeRowLayout(float width, float rowTop) {
    RowLayout r;
    r.row = RectF{kPadX, rowTop, width - kPadX - kScrollGutter, rowTop + kRowH};
    const float rowBottom = r.row.bottom;
    const float centerY = (r.row.top + rowBottom) * 0.5f;

    r.icon = RectF{r.row.left + 18.0f, centerY - kIconSize * 0.5f,
                   r.row.left + 18.0f + kIconSize, centerY + kIconSize * 0.5f};

    r.button = RectF{r.row.right - kButtonInset - kButtonW, centerY - kButtonH * 0.5f,
                     r.row.right - kButtonInset, centerY + kButtonH * 0.5f};

    r.meta = RectF{r.button.left - 14.0f - 124.0f, centerY - 12.0f,
                   r.button.left - 14.0f, centerY + 12.0f};

    const float textLeft = r.icon.right + 12.0f;
    const float textRight = r.meta.left - 14.0f;
    r.name = RectF{textLeft, centerY - 23.0f, std::max(textLeft, textRight), centerY + 1.0f};
    r.title = RectF{textLeft, centerY + 3.0f, std::max(textLeft, textRight), centerY + 25.0f};
    return r;
}

ContentLayout ComputeContent(float width, float height, bool hasError) {
    ContentLayout c;
    c.heading = RectF{kPadX, kHeadingTop, width - kPadX, kHeadingTop + 36.0f};
    c.subtitle = RectF{kPadX, kSubtitleTop, width - kPadX, kSubtitleTop + 22.0f};

    c.list = RectF{kPadX, kListTop, width - kPadX - kScrollGutter, height - 52.0f};
    c.errorBanner = RectF{0.0f, 0.0f, 0.0f, 0.0f};
    if (hasError) {
        c.errorBanner = RectF{kPadX, kListTop, width - kPadX - kScrollGutter, kListTop + kErrorH};
        c.list.top = c.errorBanner.bottom + kErrorGap;
    }

    const float footerTop = height - kFooterBottom - kFooterH;
    c.footerLeft = RectF{kPadX, footerTop, width * 0.55f, footerTop + kFooterH};
    c.footerRight = RectF{width * 0.45f, footerTop, width - kPadX, footerTop + kFooterH};
    return c;
}

ScrollMetrics ComputeScroll(float width, const RectF& list, int rowCount, float scrollOffset) {
    ScrollMetrics s;
    s.contentHeight = rowCount > 0
        ? static_cast<float>(rowCount) * kRowH + static_cast<float>(rowCount - 1) * kRowGap
        : 0.0f;
    const float viewHeight = std::max(0.0f, list.Height());
    s.maxScroll = std::max(0.0f, s.contentHeight - viewHeight);
    s.visible = s.maxScroll > 0.5f;

    const float trackTop = list.top + 2.0f;
    const float trackBottom = list.bottom - 2.0f;
    const float trackHeight = std::max(0.0f, trackBottom - trackTop);
    s.track = RectF{width - 19.0f, trackTop, width - 15.0f, trackBottom};
    s.hitArea = RectF{width - 26.0f, list.top, width - 8.0f, list.bottom};
    if (s.visible && trackHeight > 0.0f) {
        const float ratio = std::min(1.0f, viewHeight / s.contentHeight);
        const float thumbHeight = std::min(trackHeight, std::max(34.0f, trackHeight * ratio));
        const float clampedOffset = std::max(0.0f, std::min(s.maxScroll, scrollOffset));
        const float thumbTop = trackTop + (trackHeight - thumbHeight) *
            (s.maxScroll > 0.0f ? clampedOffset / s.maxScroll : 0.0f);
        s.thumb = RectF{s.track.left, thumbTop, s.track.right, thumbTop + thumbHeight};
    }
    return s;
}

} // namespace hc
