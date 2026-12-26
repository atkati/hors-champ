#include "geometry.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace hc {

bool IsUsableRect(const Rect& rect) {
    return rect.right > rect.left && rect.bottom > rect.top;
}

long long IntersectionArea(const Rect& a, const Rect& b) {
    if (!IsUsableRect(a) || !IsUsableRect(b)) {
        return 0;
    }
    const long long width = std::min(a.right, b.right) - std::max(a.left, b.left);
    const long long height = std::min(a.bottom, b.bottom) - std::max(a.top, b.top);
    if (width <= 0 || height <= 0) {
        return 0;
    }
    return width * height;
}

long long CoveredArea(const Rect& window, const std::vector<Rect>& screens) {
    if (!IsUsableRect(window) || screens.empty()) {
        return 0;
    }

    // Découpage en bandes verticales aux frontières des écrans. Dans chaque
    // bande, on fusionne les intervalles verticaux : les écrans qui se
    // chevauchent (clone, duplication) ne sont ainsi comptés qu'une fois.
    std::vector<long long> xs;
    xs.reserve(2 + screens.size() * 2);
    xs.push_back(window.left);
    xs.push_back(window.right);
    for (const Rect& screen : screens) {
        if (!IsUsableRect(screen)) {
            continue;
        }
        const long long left = std::max(window.left, screen.left);
        const long long right = std::min(window.right, screen.right);
        if (left < right) {
            xs.push_back(left);
            xs.push_back(right);
        }
    }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());

    long long total = 0;
    for (size_t i = 0; i + 1 < xs.size(); ++i) {
        const long long x1 = xs[i];
        const long long x2 = xs[i + 1];
        if (x2 <= x1) {
            continue;
        }

        std::vector<std::pair<long long, long long>> spans;
        spans.reserve(screens.size());
        for (const Rect& screen : screens) {
            if (!IsUsableRect(screen) || screen.right <= x1 || screen.left >= x2) {
                continue;
            }
            const long long top = std::max(window.top, screen.top);
            const long long bottom = std::min(window.bottom, screen.bottom);
            if (top < bottom) {
                spans.emplace_back(top, bottom);
            }
        }
        if (spans.empty()) {
            continue;
        }
        std::sort(spans.begin(), spans.end());

        long long coveredY = 0;
        long long curTop = spans[0].first;
        long long curBottom = spans[0].second;
        for (size_t j = 1; j < spans.size(); ++j) {
            if (spans[j].first <= curBottom) {
                curBottom = std::max(curBottom, spans[j].second);
            } else {
                coveredY += curBottom - curTop;
                curTop = spans[j].first;
                curBottom = spans[j].second;
            }
        }
        coveredY += curBottom - curTop;
        total += coveredY * (x2 - x1);
    }
    return total;
}

double VisibleFraction(const Rect& window, const std::vector<Rect>& screens) {
    if (!IsUsableRect(window) || screens.empty()) {
        return 0.0;
    }
    const long long area = (window.right - window.left) * (window.bottom - window.top);
    if (area <= 0) {
        return 0.0;
    }
    const long long covered = CoveredArea(window, screens);
    const double fraction = static_cast<double>(covered) / static_cast<double>(area);
    return std::max(0.0, std::min(1.0, fraction));
}

bool IsOffscreen(const Rect& window, const std::vector<Rect>& screens) {
    return IsUsableRect(window) && VisibleFraction(window, screens) < kMinVisibleFraction;
}

GapInfo GapToClosestScreen(const Rect& window, const std::vector<Rect>& screens) {
    GapInfo result;
    long long bestSquared = LLONG_MAX;

    for (const Rect& screen : screens) {
        if (!IsUsableRect(screen)) {
            continue;
        }
        long long dx = 0;
        if (window.right <= screen.left) {
            dx = screen.left - window.right;
        } else if (screen.right <= window.left) {
            dx = window.left - screen.right;
        }

        long long dy = 0;
        if (window.bottom <= screen.top) {
            dy = screen.top - window.bottom;
        } else if (screen.bottom <= window.top) {
            dy = window.top - screen.bottom;
        }

        const long long squared = dx * dx + dy * dy;
        if (squared < bestSquared) {
            bestSquared = squared;
            result.dx = dx;
            result.dy = dy;

            // « distance » = translation, le long de l'axe dominant, qu'il
            // faudrait appliquer pour faire tenir toute la fenêtre dans
            // l'écran choisi. Pour LM Studio à [-1280, 0], cela donne 1280 px
            // à gauche, et non 0, alors que son bord droit touche l'écran.
            result.direction = Direction::None;
            result.distance = 0;
            if (window.right <= screen.left) {
                result.direction = Direction::Left;
                result.distance = screen.left - window.left;
            } else if (window.left >= screen.right) {
                result.direction = Direction::Right;
                result.distance = window.right - screen.right;
            } else if (window.bottom <= screen.top) {
                result.direction = Direction::Above;
                result.distance = screen.top - window.top;
            } else if (window.top >= screen.bottom) {
                result.direction = Direction::Below;
                result.distance = window.bottom - screen.bottom;
            }
        }
    }
    return result;
}

Rect TargetOnPrimary(const Rect& window, const Rect& workArea) {
    if (!IsUsableRect(workArea)) {
        return window;
    }
    if (!IsUsableRect(window)) {
        return workArea;
    }
    const long long workWidth = workArea.right - workArea.left;
    const long long workHeight = workArea.bottom - workArea.top;
    const long long width = std::min(window.right - window.left, workWidth);
    const long long height = std::min(window.bottom - window.top, workHeight);
    const long long left = workArea.left + (workWidth - width) / 2;
    const long long top = workArea.top + (workHeight - height) / 2;
    return Rect{left, top, left + width, top + height};
}

std::wstring FormatNumberFr(long long value) {
    const bool negative = value < 0;
    unsigned long long magnitude = negative
        ? static_cast<unsigned long long>(-(value + 1)) + 1ULL
        : static_cast<unsigned long long>(value);

    std::wstring digits = std::to_wstring(magnitude);
    std::wstring grouped;
    grouped.reserve(digits.size() + digits.size() / 3 + 1);
    const size_t firstGroup = digits.size() % 3 == 0 ? 3 : digits.size() % 3;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i >= firstGroup && i > 0 && (i - firstGroup) % 3 == 0) {
            grouped.push_back(L'\u202F'); // espace fine insécable
        }
        grouped.push_back(digits[i]);
    }
    return negative ? L"-" + grouped : grouped;
}

std::wstring DescribeOffscreen(const Rect& window, const std::vector<Rect>& screens) {
    if (!IsUsableRect(window) || screens.empty()) {
        return L"";
    }
    const double visible = VisibleFraction(window, screens);
    if (visible >= kMinVisibleFraction) {
        return L"";
    }

    if (visible <= 1e-9) {
        const GapInfo gap = GapToClosestScreen(window, screens);
        if (gap.distance == 0) {
            return L"hors écran";
        }
        std::wstring label = FormatNumberFr(gap.distance) + L" px";
        switch (gap.direction) {
        case Direction::Left:
            label += L" à gauche";
            break;
        case Direction::Right:
            label += L" à droite";
            break;
        case Direction::Above:
            label += L" au-dessus";
            break;
        case Direction::Below:
            label += L" en dessous";
            break;
        case Direction::None:
            break;
        }
        return label;
    }

    int hidden = static_cast<int>(std::lround((1.0 - visible) * 100.0));
    hidden = std::max(1, std::min(99, hidden));
    return std::to_wstring(hidden) + L" % hors écran";
}

} // namespace hc
