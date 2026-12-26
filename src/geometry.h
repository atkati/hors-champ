#pragma once

#include <string>
#include <vector>

namespace hc {

// Coordonnées en pixels physiques, origine virtuelle du bureau Windows.
struct Rect {
    long long left = 0;
    long long top = 0;
    long long right = 0;
    long long bottom = 0;
};

bool IsUsableRect(const Rect& rect);
long long IntersectionArea(const Rect& a, const Rect& b);
long long CoveredArea(const Rect& window, const std::vector<Rect>& screens);
double VisibleFraction(const Rect& window, const std::vector<Rect>& screens);

// Une fenêtre est considérée hors écran si moins d'un quart de sa surface
// reste visible sur l'ensemble des écrans (union, sans double comptage).
constexpr double kMinVisibleFraction = 0.25;
bool IsOffscreen(const Rect& window, const std::vector<Rect>& screens);

enum class Direction {
    None,
    Left,
    Right,
    Above,
    Below,
};

struct GapInfo {
    long long dx = 0;
    long long dy = 0;
    long long distance = 0;
    Direction direction = Direction::None;
};

// Écran le plus proche (au sens de l'écart entre rectangles). `distance`
// est la translation, sur l'axe de `direction`, nécessaire pour que toute
// la fenêtre tienne dans cet écran. Exemple : [-1280, 0] sur un écran qui
// commence à 0 -> 1280 px à gauche, même si le bord droit touche l'écran.
GapInfo GapToClosestScreen(const Rect& window, const std::vector<Rect>& screens);

// Centre la fenêtre dans la zone de travail, en la réduisant si elle dépasse.
Rect TargetOnPrimary(const Rect& window, const Rect& workArea);

std::wstring FormatNumberFr(long long value);
std::wstring DescribeOffscreen(const Rect& window, const std::vector<Rect>& screens);

} // namespace hc
