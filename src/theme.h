#pragma once

#include <cstdint>

namespace hc {

struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct ThemeState {
    bool dark = false;
    Color accent{0.39f, 0.18f, 0.11f};
    bool highContrast = false;
};

struct Palette {
    bool dark = false;
    bool highContrast = false;

    Color bg;
    Color surface;
    Color border;
    Color text;
    Color muted;

    Color accentText;
    Color focusRing;

    Color titlebarGlyph;
    Color titlebarHoverFill;
    Color titlebarHoverGlyph;
    Color closeHover;
    Color onCloseHover;

    Color buttonFill;
    Color buttonHover;
    Color buttonPressed;
    Color onAccent;

    Color iconBack;
    Color iconInk;

    Color errorFill;
    Color errorBorder;
    Color errorText;

    Color keycapFill;
    Color keycapBorder;

    Color emptyFill;
    Color emptyLine;

    Color scrollbarThumb;
    Color scrollbarThumbHover;
};

Color FromHex(std::uint32_t rgb);
Color Mix(Color a, Color b, float t);
double RelativeLuminance(Color color);
double Contrast(Color a, Color b);
Color EnsureContrast(Color fg, Color bg, double minRatio, Color toward);
Color OnColor(Color bg);

Palette MakePalette(bool dark, Color accent);
Palette MakeHighContrastPalette(bool dark, Color window, Color windowText,
                                Color highlight, Color highlightText);

} // namespace hc
