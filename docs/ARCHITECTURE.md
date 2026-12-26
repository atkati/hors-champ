# Architecture de Hors-champ

Hors-champ est une application Win32 native, sans framework d’interface. Le choix de Direct2D/DirectWrite plutôt que des contrôles Win32 standard permet un rendu cohérent avec le thème, une mise en page dense et un coût de démarrage minimal. Le runtime C++ est lié statiquement (`/MT`) : l’exécutable final ne dépend que des DLL système de Windows 10/11.

## Modules

| Fichier | Rôle |
|---|---|
| `src/geometry.*` | Logique pure et testable : union de rectangles (sans double comptage des écrans dupliqués), fraction visible, seuil des 25 %, direction et distance de récupération, cible centrée dans la zone de travail. |
| `src/layout.*` | Constantes DIP et calculs de rectangles : barre de titre, en-tête, bandeau d’erreur, lignes, boutons, pied de fenêtre, barre de défilement. Aucun appel Win32. |
| `src/theme.*` | Couleurs, mélange sRGB, luminance relative, contraste WCAG et construction des palettes. Les contrastes sont garantis par calcul pour toute couleur d’accent, y compris jaune vif ou noir. |
| `src/theme_win.*` | Lecture du thème applicatif, de l’accent (registre DWM) et du mode contraste élevé. Surcharges d’environnement pour les tests visuels. |
| `src/scanner.*` | Énumération des fenêtres, filtrage, nom lisible et icône de l’application, déplacement et vérification du résultat. |
| `src/app.*` | Fenêtre, boucle de messages, rendu Direct2D, icônes vectorielles, clavier, souris, focus, thème et DWM. |
| `src/main.cpp` | Instance unique par session, initialisation COM, lancement de la boucle de messages. |
| `res/` | Manifeste PerMonitorV2, icône multi-tailles, ressources de version. |

## Cycle de vie

1. `wWinMain` crée un mutex de session. Si une instance existe déjà, elle est ramenée au premier plan et le nouveau processus sort immédiatement.
2. `App::Initialize` charge le thème, crée les ressources Direct2D/DirectWrite/WIC, enregistre la classe de fenêtre et la crée sur l’écran principal (taille 920 × 640 DIP, bornée à la zone de travail).
3. `Rescan(true)` énumère les écrans et les fenêtres **avant** le premier affichage. Quand `ShowWindow` a lieu, la première image contient déjà la liste : aucun état de chargement n’est nécessaire.
4. La boucle de messages ne contient aucun minuteur. Les invalidations viennent des interactions, des changements de taille/DPI/thème et de `WM_ACTIVATE`. Le coût au repos se limite à la composition gérée par Windows.

## Détection d’une fenêtre hors écran

`EnumWindows` parcourt les fenêtres de premier niveau. Une fenêtre est retenue si :

- `IsWindowVisible` est vrai et `IsIconic` est faux ;
- son titre, après normalisation des espaces, n’est pas vide et mesure moins de 2 048 caractères ;
- elle n’a pas le style `WS_EX_TOOLWINDOW` sans `WS_EX_APPWINDOW` ;
- sa classe n’appartient pas à la liste des fenêtres du shell (bureau, barres des tâches, hôtes de bureau virtuel, clavier tactile, etc.) ;
- `DwmGetWindowAttribute(DWMWA_CLOAKED)` vaut zéro : cela exclut les fenêtres des autres bureaux virtuels et les applications UWP suspendues ;
- son processus n’est pas celui de Hors-champ et, si `HORSCHAMP_ONLY_PID` est défini, c’est le processus demandé ;
- son rectangle est utilisable et mesure au moins 32 × 32 pixels physiques ;
- la fraction de sa surface couverte par **l’union** des rectangles d’écran est strictement inférieure à 0,25.

L’union est calculée en découpant la fenêtre en bandes verticales aux frontières des écrans et en fusionnant les intervalles verticaux : deux écrans en mode clone ne comptent donc pas double. Les coordonnées sont des pixels physiques ; l’application étant PerMonitorV2, celles de nos fenêtres ne sont pas virtualisées.

Un débordement de cadre de 8 px sur une fenêtre de 2 576 px de large laisse plus de 99 % de surface visible : il n’est pas listé. À l’inverse, une fenêtre entièrement à gauche (par exemple `[-1280, 0]` sur un écran commençant à 0) a une fraction visible nulle et est retenue. Le seuil de 25 % est un compromis : il attrape les fenêtres perdues ou réduites à une bandelette sans signaler les fenêtres simplement posées à cheval sur un bord.

`GapToClosestScreen` choisit l’écran dont l’écart euclidien avec le rectangle est le plus petit, puis calcule la translation nécessaire pour que **toute** la fenêtre tienne sur son axe dominant. Pour `[-1280, 0]` sur `[0, 2560]`, cela donne « 1 280 px à gauche » et non « 0 px », car le bord droit touche déjà l’écran. Les nombres sont formatés avec des espaces fines insécables (U+202F).

Les fenêtres partielles (moins de 25 % visibles sans être totalement absentes) affichent le pourcentage masqué arrondi.

## Nom, icône et métadonnées

Le chemin du processus est obtenu par `QueryFullProcessImageNameW` (`PROCESS_QUERY_LIMITED_INFORMATION`), ce qui fonctionne pour la plupart des applications non protégées. Le nom affiché vient de `FileDescription` dans les ressources de version, avec repli sur `ProductName`, le nom du fichier sans extension, puis « Processus n°… ».

L’icône est d’abord demandée à la fenêtre (`WM_GETICON`) avec `SendMessageTimeout` pour ne jamais bloquer sur une application figée, puis à la classe de fenêtre, puis au fichier exécutable (`SHGetFileInfo`). Le `HICON` est copié dans notre processus, converti par WIC en BGRA prémultiplié, puis en bitmap Direct2D. En cas d’échec, une pastille avec l’initiale de l’application est dessinée.

## Déplacement

`MoveWindowToPrimary` :

1. vérifie que la fenêtre existe toujours et que son PID est le même qu’au moment de l’analyse (un HWND recyclé ne peut pas être déplacé par erreur) ;
2. appelle `ShowWindow(SW_RESTORE)` si la fenêtre est agrandie ou réduite, puis relit son rectangle ;
3. calcule la cible : taille d’origine, réduite si elle dépasse la zone de travail ; centrage dans la zone de travail de l’écran principal ;
4. appelle `SetWindowPos(..., SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER)` ;
5. relit le rectangle et vérifie que la fenêtre n’est plus hors écran.

Les erreurs sont classées : fenêtre disparue (`WindowGone`), accès refusé par UIPI (`AccessDenied`), autre échec avec le code Win32. L’interface traduit chaque cas en message actionnable. En cas de succès, Hors-champ rend le focus à la fenêtre récupérée ; il reste ouvert derrière elle et se rafraîchit à son prochain retour au premier plan.

## Rendu et thème

- Le cadre est dessiné par Direct2D. `WM_NCCALCSIZE` supprime le non-client natif ; `WM_NCHITTEST` rétablit les zones de redimensionnement sur 7 DIP. Sous Windows 11, DWM applique les coins arrondis et l’ombre ; sous Windows 10, une région arrondie est créée à la place.
- Les tailles et positions sont en DIP ; la cible Direct2D est créée avec le DPI de la fenêtre. `EnsureRenderTarget` compare la taille de la surface à la zone cliente réelle et la recrée si nécessaire, car la zone cliente peut changer sans `WM_SIZE` lorsqu’on remplace le cadre natif par le cadre personnalisé. C’est aussi pour cette raison que chaque changement de taille recrée la cible plutôt que de la redimensionner.
- Toutes les chaînes passent par DirectWrite et Segoe UI Variable (repli Segoe UI), avec troncature par ellipse. Les icônes de la barre de titre, le retour, l’avertissement et l’illustration sont des primitives vectorielles Direct2D : aucun fichier d’image externe au moment de l’exécution.
- La palette claire/sombre est dérivée de l’accent Windows. Les textes et les fonds de boutons sont ajustés par `EnsureContrast` jusqu’à respecter 4,5:1 (7:1 pour le corps de texte quand l’accent est extrême). Les tests parcourent dix accents dont noir, blanc, jaune et magenta.
- En contraste élevé, les couleurs proviennent de `GetSysColor` (`COLOR_WINDOW`, `COLOR_WINDOWTEXT`, `COLOR_HIGHLIGHT`, `COLOR_HIGHLIGHTTEXT`) et le thème d’accent est ignoré.
- Le fond, les libellés et les contrôles sont redessinés intégralement à chaque peinture ; la liste est limitée à la zone visible par un clip Direct2D. Les icônes d’application sont converties à la première peinture puis mises en cache jusqu’au prochain scan ou changement de cible.

## Interaction

Un seul HWND gère les contrôles, avec une table de zones cliquables recalculée à partir des mêmes fonctions de mise en page que le rendu. Le focus est un entier : 0 = Actualiser, 1..n = boutons de ligne, puis Réduire, Agrandir, Fermer. Entrée/Espace n’activent un contrôle que si le focus a été obtenu ou déplacé au clavier (`showFocus_`), afin qu’un clic suivi d’une frappe accidentelle ne déplace pas une autre fenêtre. Après un déplacement réussi, le focus revient sur Actualiser.

La molette, Page précédente/suivante, Début/Fin et les flèches font défiler la liste ; le focus clavier appelle `EnsureFocusVisible`. Le glissement du pouce de la barre de défilement utilise une capture souris et un décalage calculé proportionnellement à la piste.

## Tests

- **Unitaires** (`tests/test_core.cpp`) : aucune dépendance Win32 hors types ; ils testent les cas limites de géométrie, les contrastes de toutes les palettes, et les invariants de mise en page de 640 à 1400 DIP de large.
- **Intégration** (`tests/test_integration.cpp`) : crée de vraies fenêtres de test à gauche de tous les écrans, vérifie qu’elles sont détectées, que les fenêtres d’outil et réduites sont exclues, que `MoveWindowToPrimary` réussit, conserve la taille ou borne, restaure une fenêtre agrandie et renvoie `WindowGone` pour un HWND invalidé.
- **Bout en bout** (`tests/test_e2e.cpp`) : lance l’exécutable, crée dix fenêtres hors écran, vérifie le clic sur Recentrer, puis exerce la touche Fin (défilement), Tab/Entrée (déplacement des lignes restantes) et la fermeture propre. Le test pompe la file de messages pendant les attentes, car l’application interroge les fenêtres cibles par message fenêtré.

Les variables d’environnement de test sont décrites dans [CONTRIBUTING.md](../CONTRIBUTING.md). Elles ne modifient aucun réglage système.
