#include "geometry.h"
#include "layout.h"
#include "theme.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {

int gChecks = 0;
int gFailures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++gChecks;                                                              \
        if (!(condition)) {                                                     \
            ++gFailures;                                                        \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  "         \
                      << #condition << "\n";                                    \
        }                                                                       \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                   \
    do {                                                                        \
        ++gChecks;                                                              \
        const double va = static_cast<double>(a);                               \
        const double vb = static_cast<double>(b);                               \
        if (std::fabs(va - vb) > (eps)) {                                       \
            ++gFailures;                                                        \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  "         \
                      << #a << " ~= " << #b << " (" << va << " vs " << vb       \
                      << ")\n";                                                 \
        }                                                                       \
    } while (0)

using hc::Rect;
using hc::RectF;

std::vector<Rect> DualScreens() {
    return {Rect{0, 0, 2560, 1440}, Rect{2560, 0, 5120, 1440}};
}

void TestGeometry() {
    const std::vector<Rect> screens = DualScreens();

    CHECK(!hc::IsUsableRect(Rect{0, 0, 0, 100}));
    CHECK(hc::IsUsableRect(Rect{1, 1, 2, 2}));
    CHECK(hc::IntersectionArea(Rect{0, 0, 100, 100}, Rect{50, 50, 150, 150}) == 2500);

    // LM Studio : fenêtre entièrement à gauche, bord droit collé à l'écran.
    const Rect lm{-1280, 0, 0, 1392};
    CHECK_NEAR(hc::VisibleFraction(lm, screens), 0.0, 1e-12);
    CHECK(hc::IsOffscreen(lm, screens));
    const hc::GapInfo lmGap = hc::GapToClosestScreen(lm, screens);
    CHECK(lmGap.direction == hc::Direction::Left);
    CHECK(lmGap.distance == 1280);
    CHECK(hc::DescribeOffscreen(lm, screens) ==
          L"1\u202F280 px à gauche");

    // Fenêtre sur le second écran : rien à signaler.
    CHECK(!hc::IsOffscreen(Rect{2600, 100, 3200, 500}, screens));
    // À cheval sur la frontière des deux écrans : entièrement visible.
    CHECK_NEAR(hc::VisibleFraction(Rect{2400, 0, 2800, 1080}, screens), 1.0, 1e-12);
    CHECK(!hc::IsOffscreen(Rect{2400, 0, 2800, 1080}, screens));

    // Débordement de cadre d'une fenêtre maximisée (-8 px) : pas un égaré.
    CHECK(!hc::IsOffscreen(Rect{-8, -8, 2568, 1408}, screens));

    // 18,18 % visibles -> listée et affichée comme 82 % hors écran.
    const Rect sliver{-90, 0, 20, 100};
    CHECK(hc::IsOffscreen(sliver, screens));
    CHECK(hc::DescribeOffscreen(sliver, screens) == L"82 % hors écran");

    // Exactement 25 % visibles : seuil inclus, pas listée.
    const Rect threshold{-75, 0, 25, 100};
    CHECK_NEAR(hc::VisibleFraction(threshold, screens), 0.25, 1e-12);
    CHECK(!hc::IsOffscreen(threshold, screens));

    // À droite de l'écran unique : 880 px à droite.
    const std::vector<Rect> one{Rect{0, 0, 1920, 1080}};
    const Rect right{2000, 100, 2800, 500};
    CHECK(hc::IsOffscreen(right, one));
    const hc::GapInfo rightGap = hc::GapToClosestScreen(right, one);
    CHECK(rightGap.direction == hc::Direction::Right);
    CHECK(rightGap.distance == 880);
    CHECK(hc::DescribeOffscreen(right, one) == L"880 px à droite");

    // En dessous : translation verticale de toute la hauteur.
    const Rect below{100, 1200, 500, 1500};
    CHECK(hc::IsOffscreen(below, one));
    const hc::GapInfo belowGap = hc::GapToClosestScreen(below, one);
    CHECK(belowGap.direction == hc::Direction::Below);
    CHECK(belowGap.distance == 420);
    CHECK(hc::DescribeOffscreen(below, one) == L"420 px en dessous");

    // Espace entre deux écrans : l'écran le plus proche gagne.
    const std::vector<Rect> split{Rect{0, 0, 1920, 1080}, Rect{2560, 0, 4480, 1080}};
    const Rect inGap{1980, 100, 2300, 500};
    CHECK(hc::IsOffscreen(inGap, split));
    const hc::GapInfo gap = hc::GapToClosestScreen(inGap, split);
    CHECK(gap.direction == hc::Direction::Right);
    CHECK(gap.distance == 380); // 2300 - 1920
    CHECK(hc::DescribeOffscreen(inGap, split) == L"380 px à droite");

    // Écrans dupliqués : l'union ne doit pas compter deux fois.
    const std::vector<Rect> mirrored{Rect{0, 0, 1920, 1080}, Rect{0, 0, 1920, 1080}};
    CHECK_NEAR(hc::VisibleFraction(Rect{0, 0, 1920, 1080}, mirrored), 1.0, 1e-12);
    CHECK(hc::CoveredArea(Rect{0, 0, 100, 100}, mirrored) == 10000);
    CHECK_NEAR(hc::VisibleFraction(Rect{-50, 0, 50, 100}, mirrored), 0.5, 1e-12);

    // Recouvrement partiel de deux écrans.
    const std::vector<Rect> overlap{Rect{0, 0, 100, 100}, Rect{50, 0, 150, 100}};
    CHECK(hc::CoveredArea(Rect{0, 0, 100, 100}, overlap) == 10000);

    // Aucun écran : fraction nulle, aucune plantage.
    CHECK_NEAR(hc::VisibleFraction(Rect{0, 0, 100, 100}, {}), 0.0, 1e-12);
    CHECK(hc::DescribeOffscreen(Rect{0, 0, 100, 100}, {}).empty());

    // Bandeau 100 % visible : pas de description.
    CHECK(hc::DescribeOffscreen(Rect{10, 10, 100, 100}, one).empty());

    // Cible : centrée et réduite si nécessaire.
    const Rect work{0, 0, 1920, 1040};
    const Rect small{3000, 100, 3800, 700};
    const Rect target = hc::TargetOnPrimary(small, work);
    CHECK(target.left == 560);
    CHECK(target.top == 220);
    CHECK(target.right == 1360);
    CHECK(target.bottom == 820);
    const Rect huge{-500, -100, 3000, 2000};
    const Rect clamped = hc::TargetOnPrimary(huge, work);
    CHECK(clamped.left == 0 && clamped.top == 0);
    CHECK(clamped.right == 1920 && clamped.bottom == 1040);
    CHECK(hc::TargetOnPrimary(Rect{1, 2, 3, 4}, Rect{0, 0, 0, 0}).left == 1);

    // Groupes de milliers : espace fine insécable.
    CHECK(hc::FormatNumberFr(0) == L"0");
    CHECK(hc::FormatNumberFr(999) == L"999");
    CHECK(hc::FormatNumberFr(1280) == L"1\u202F280");
    CHECK(hc::FormatNumberFr(1234567) == L"1\u202F234\u202F567");
    CHECK(hc::FormatNumberFr(-1280) == L"-1\u202F280");
}

void TestTheme() {
    using namespace hc;
    CHECK(Contrast(FromHex(0x000000), FromHex(0xFFFFFF)) > 20.99);
    CHECK_NEAR(Contrast(FromHex(0x777777), FromHex(0x777777)), 1.0, 1e-12);
    CHECK(Mix(FromHex(0x000000), FromHex(0xFFFFFF), 0.5f).r > 0.49f);

    const std::uint32_t accents[] = {
        0x632D1D, // accent actuel du PC (rouille)
        0x0067C0, // bleu Windows par défaut
        0xFFD700, // jaune très clair
        0x00FF00, // vert vif
        0x000000, // noir
        0xFFFFFF, // blanc
        0x808080, // gris moyen
        0xFF00FF, // magenta
        0x3A6EA5, // bleu ardoise
        0xF2B45E, // ambre
    };

    for (const std::uint32_t hex : accents) {
        for (const bool dark : {false, true}) {
            const Palette p = MakePalette(dark, FromHex(hex));
            CHECK(Contrast(p.text, p.bg) >= 7.0);
            CHECK(Contrast(p.text, p.surface) >= 7.0);
            CHECK(Contrast(p.muted, p.bg) >= 4.5);
            CHECK(Contrast(p.muted, p.surface) >= 4.5);
            CHECK(Contrast(p.accentText, p.bg) >= 4.5);
            CHECK(Contrast(p.accentText, p.surface) >= 4.5);
            CHECK(Contrast(p.onAccent, p.buttonFill) >= 4.5);
            CHECK(Contrast(p.onAccent, p.buttonHover) >= 4.5);
            CHECK(Contrast(p.onAccent, p.buttonPressed) >= 4.5);
            const double hoverContrast = Contrast(p.onAccent, p.buttonHover);
            const double fillContrast = Contrast(p.onAccent, p.buttonFill);
            if (hoverContrast < fillContrast - 1e-6) {
                std::cerr << "theme hover: accent=0x" << std::hex << hex << std::dec
                          << " dark=" << dark << " fillContrast=" << fillContrast
                          << " hoverContrast=" << hoverContrast << "\n";
            }
            CHECK(hoverContrast >= fillContrast - 1e-6);
            CHECK(Contrast(p.focusRing, p.bg) >= 3.0);
            CHECK(Contrast(p.errorText, p.errorFill) >= 4.5);
            CHECK(Contrast(p.iconInk, p.iconBack) >= 4.5);
            CHECK(Contrast(p.onCloseHover, p.closeHover) >= 4.5);
            CHECK(Contrast(p.titlebarHoverGlyph, p.titlebarHoverFill) >= 4.5);
            CHECK(p.dark == dark);
            CHECK(!p.highContrast);
        }
    }

    // L'accent de l'utilisateur reste reconnaissable en thème clair.
    const Palette light = MakePalette(false, FromHex(0x632D1D));
    CHECK(light.buttonFill.r > light.buttonFill.b);
    const Palette dark = MakePalette(true, FromHex(0x632D1D));
    CHECK(dark.buttonFill.r > dark.buttonFill.b);

    const Palette hc = MakeHighContrastPalette(
        false, FromHex(0x000000), FromHex(0xFFFFFF), FromHex(0x1AEBFF), FromHex(0x000000));
    CHECK(hc.highContrast);
    CHECK(hc.bg.r == 0.0f && hc.text.r == 1.0f);
    CHECK(Contrast(hc.onAccent, hc.buttonFill) >= 4.5);
    CHECK(hc.focusRing.g > hc.focusRing.r);

    // EnsureContrast ne dégrade jamais un texte déjà conforme.
    const Color fg = FromHex(0x111111);
    const Color bg = FromHex(0xFFFFFF);
    const Color kept = EnsureContrast(fg, bg, 4.5, FromHex(0x000000));
    CHECK(kept.r == fg.r && kept.g == fg.g && kept.b == fg.b);
}

void TestLayout() {
    using namespace hc;

    for (const float width : {640.0f, 800.0f, 920.0f, 1400.0f}) {
        const ChromeLayout c = ComputeChrome(width);
        CHECK(c.titlebar.left == 0.0f && c.titlebar.right == width);
        CHECK(c.refresh.right <= c.minimize.left);
        CHECK(c.minimize.right <= c.maximize.left);
        CHECK(c.maximize.right <= c.close.left);
        CHECK(c.close.right <= width);
        CHECK(c.logo.right < c.refresh.left);
        CHECK(c.wordmark.right <= c.refresh.left);
        CHECK(c.refresh.left > 0.0f);

        for (const float height : {460.0f, 520.0f, 640.0f, 900.0f}) {
            const ContentLayout base = ComputeContent(width, height, false);
            const ContentLayout withError = ComputeContent(width, height, true);
            CHECK(base.heading.left == kPadX);
            CHECK(base.list.top == kListTop);
            CHECK(base.list.bottom > base.list.top + 100.0f);
            CHECK(base.subtitle.bottom < base.list.top);
            CHECK(base.footerLeft.top > base.list.bottom);
            CHECK(base.footerRight.right == width - kPadX);
            CHECK(withError.errorBanner.Height() == kErrorH);
            CHECK(withError.list.top == withError.errorBanner.bottom + kErrorGap);
            CHECK(withError.list.bottom == base.list.bottom);

            const RowLayout row = ComputeRowLayout(width, base.list.top);
            CHECK(row.row.left == kPadX);
            CHECK(row.row.right == width - kPadX - kScrollGutter);
            CHECK(row.button.top >= row.row.top && row.button.bottom <= row.row.bottom);
            CHECK(row.button.right < row.row.right);
            CHECK(row.icon.left > row.row.left && row.icon.right < row.name.left);
            CHECK(row.name.right <= row.title.right);
            CHECK(row.name.right < row.meta.left);
            CHECK(row.meta.right <= row.button.left);
            CHECK(row.name.left > row.icon.left);
            CHECK(row.name.left > row.row.left);

            const ScrollMetrics none = ComputeScroll(width, base.list, 0, 0.0f);
            CHECK(!none.visible);
            CHECK(none.maxScroll == 0.0f);
            CHECK(none.contentHeight == 0.0f);

            const ScrollMetrics two = ComputeScroll(width, base.list, 2, 0.0f);
            CHECK(!two.visible);

            const ScrollMetrics many = ComputeScroll(width, base.list, 12, 0.0f);
            CHECK(many.visible);
            CHECK(many.maxScroll > 0.0f);
            CHECK(many.thumb.top >= many.track.top - 1e-4f);
            CHECK(many.thumb.bottom <= many.track.bottom + 1e-4f);
            CHECK(many.thumb.Height() >= 34.0f);
            CHECK(many.track.left > base.list.right - 1.0f);

            const ScrollMetrics atEnd = ComputeScroll(width, base.list, 12, 1e9f);
            CHECK(atEnd.thumb.bottom <= atEnd.track.bottom + 1e-4f);
            CHECK(std::fabs((atEnd.thumb.top - atEnd.track.top) +
                            (many.thumb.top - many.track.top) -
                            ((atEnd.track.bottom - atEnd.track.top) -
                             atEnd.thumb.Height())) < 0.01f);
        }
    }
}

} // namespace

int main() {
    TestGeometry();
    TestTheme();
    TestLayout();

    std::cout << gChecks << " verifications, " << gFailures << " echec(s).\n";
    if (gFailures == 0) {
        std::cout << "OK\n";
    }
    return gFailures == 0 ? 0 : 1;
}
