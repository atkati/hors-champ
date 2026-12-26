#pragma once

#include "theme.h"

namespace hc {

// Lit le thème applicatif Windows, la couleur d'accent du système et le mode
// contraste élevé. Deux variables d'environnement facultatives facilitent les
// captures et les tests visuels : HORSCHAMP_THEME=light|dark et
// HORSCHAMP_ACCENT=RRGGBB. Aucune écriture n'est effectuée dans le registre.
ThemeState ReadSystemTheme();
Palette BuildSystemPalette(const ThemeState& state);

} // namespace hc
