#include "theme.h"

#include <algorithm>
#include <cmath>

namespace hc {

namespace {

const Color kNearWhite = FromHex(0xFFFCF8);
const Color kNearBlack = FromHex(0x1B1613);

double LinearChannel(float channel) {
    const double c = std::max(0.0, std::min(1.0, static_cast<double>(channel)));
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

Color ContrastCompanion(Color foreground) {
    // Couleur extrême vers laquelle éloigner un fond pour augmenter le
    // contraste : noir pur pour un texte clair, blanc pur pour un texte sombre.
    // Les extrêmes importants (accent noir ou blanc) restent ainsi monotones.
    return RelativeLuminance(foreground) > 0.5 ? FromHex(0x000000) : FromHex(0xFFFFFF);
}

} // namespace

Color FromHex(std::uint32_t rgb) {
    return Color{
        static_cast<float>((rgb >> 16) & 0xFFu) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFFu) / 255.0f,
        static_cast<float>(rgb & 0xFFu) / 255.0f,
    };
}

Color Mix(Color a, Color b, float t) {
    const float clamped = std::max(0.0f, std::min(1.0f, t));
    return Color{
        a.r + (b.r - a.r) * clamped,
        a.g + (b.g - a.g) * clamped,
        a.b + (b.b - a.b) * clamped,
    };
}

double RelativeLuminance(Color color) {
    return 0.2126 * LinearChannel(color.r) + 0.7152 * LinearChannel(color.g) +
           0.0722 * LinearChannel(color.b);
}

double Contrast(Color a, Color b) {
    const double la = RelativeLuminance(a);
    const double lb = RelativeLuminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

Color EnsureContrast(Color fg, Color bg, double minRatio, Color toward) {
    if (Contrast(fg, bg) >= minRatio) {
        return fg;
    }
    for (int step = 1; step <= 100; ++step) {
        const Color candidate = Mix(fg, toward, static_cast<float>(step) / 100.0f);
        if (Contrast(candidate, bg) >= minRatio) {
            return candidate;
        }
    }
    return toward;
}

Color OnColor(Color bg) {
    return Contrast(kNearWhite, bg) >= Contrast(kNearBlack, bg) ? kNearWhite : kNearBlack;
}

Palette MakePalette(bool dark, Color accent) {
    Palette p;
    p.dark = dark;
    p.highContrast = false;

    if (dark) {
        p.bg = Mix(FromHex(0x131416), accent, 0.035f);
        p.surface = Mix(FromHex(0x1B1D21), accent, 0.045f);
        p.text = FromHex(0xF4F2EF);
        p.border = Mix(p.surface, FromHex(0xFFFFFF), 0.11f);
        p.muted = FromHex(0xA9A9AD);
        p.muted = EnsureContrast(p.muted, p.bg, 4.5, kNearWhite);
        p.muted = EnsureContrast(p.muted, p.surface, 4.5, kNearWhite);
        p.accentText = EnsureContrast(accent, p.bg, 4.5, kNearWhite);
        p.accentText = EnsureContrast(p.accentText, p.surface, 4.5, kNearWhite);
        p.focusRing = EnsureContrast(accent, p.bg, 3.0, kNearWhite);
        p.titlebarGlyph = p.muted;
        p.titlebarHoverFill = Mix(p.bg, p.text, 0.10f);
        p.titlebarHoverGlyph = p.text;
    } else {
        p.bg = Mix(FromHex(0xF2F3F5), accent, 0.022f);
        p.surface = Mix(FromHex(0xFFFFFF), accent, 0.010f);
        p.text = FromHex(0x1B1D21);
        p.border = Mix(p.surface, FromHex(0x1B1D21), 0.10f);
        p.muted = FromHex(0x646B76);
        p.muted = EnsureContrast(p.muted, p.bg, 4.5, kNearBlack);
        p.muted = EnsureContrast(p.muted, p.surface, 4.5, kNearBlack);
        p.accentText = EnsureContrast(accent, p.bg, 4.5, kNearBlack);
        p.accentText = EnsureContrast(p.accentText, p.surface, 4.5, kNearBlack);
        p.focusRing = EnsureContrast(accent, p.bg, 3.0, kNearBlack);
        p.titlebarGlyph = p.muted;
        p.titlebarHoverFill = Mix(p.bg, p.text, 0.07f);
        p.titlebarHoverGlyph = p.text;
    }

    // Bouton d'action : accent lisible, choisi selon le thème puis contrôlé
    // par calcul de contraste (les accents Windows vont du jaune pâle au noir).
    Color fill = dark ? Mix(accent, kNearWhite, 0.45f) : accent;
    for (int pass = 0; pass < 2; ++pass) {
        p.onAccent = OnColor(fill);
        fill = EnsureContrast(fill, p.onAccent, 4.5, ContrastCompanion(p.onAccent));
    }
    p.onAccent = OnColor(fill);
    const Color away = ContrastCompanion(p.onAccent);
    p.buttonFill = fill;
    p.buttonHover = EnsureContrast(Mix(fill, away, 0.08f), p.onAccent, 4.5, away);
    p.buttonPressed = EnsureContrast(Mix(fill, away, 0.16f), p.onAccent, 4.5, away);

    p.closeHover = FromHex(0xC42B1C);
    p.onCloseHover = kNearWhite;

    p.iconBack = Mix(p.surface, accent, dark ? 0.20f : 0.16f);
    p.iconInk = EnsureContrast(accent, p.iconBack, 4.5, dark ? kNearWhite : kNearBlack);

    const Color errorBase = dark ? FromHex(0xFFB4AB) : FromHex(0xB42318);
    p.errorFill = Mix(p.surface, errorBase, dark ? 0.16f : 0.08f);
    p.errorBorder = Mix(p.surface, errorBase, dark ? 0.50f : 0.45f);
    p.errorText = EnsureContrast(errorBase, p.errorFill, 4.5, dark ? kNearWhite : kNearBlack);

    p.keycapFill = Mix(p.surface, p.text, dark ? 0.08f : 0.035f);
    p.keycapBorder = p.border;

    p.emptyFill = Mix(p.surface, accent, dark ? 0.06f : 0.04f);
    p.emptyLine = Mix(p.surface, p.text, dark ? 0.32f : 0.30f);

    p.scrollbarThumb = Mix(p.bg, p.text, dark ? 0.32f : 0.28f);
    p.scrollbarThumbHover = Mix(p.bg, p.text, dark ? 0.46f : 0.42f);

    return p;
}

Palette MakeHighContrastPalette(bool dark, Color window, Color windowText,
                                Color highlight, Color highlightText) {
    Palette p;
    p.dark = dark;
    p.highContrast = true;

    p.bg = window;
    p.surface = window;
    p.border = windowText;
    p.text = windowText;
    p.muted = windowText;

    p.accentText = highlight;
    p.focusRing = highlight;

    p.titlebarGlyph = windowText;
    p.titlebarHoverFill = highlight;
    p.titlebarHoverGlyph = highlightText;
    p.closeHover = highlight;
    p.onCloseHover = highlightText;

    p.buttonFill = highlight;
    p.buttonHover = highlight;
    p.buttonPressed = highlight;
    p.onAccent = highlightText;

    p.iconBack = window;
    p.iconInk = windowText;

    p.errorFill = window;
    p.errorBorder = windowText;
    p.errorText = windowText;

    p.keycapFill = window;
    p.keycapBorder = windowText;

    p.emptyFill = window;
    p.emptyLine = windowText;

    p.scrollbarThumb = windowText;
    p.scrollbarThumbHover = windowText;
    return p;
}

} // namespace hc
