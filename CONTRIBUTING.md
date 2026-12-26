# Contribuer à Hors-champ

Merci de l’intérêt porté au projet. Les issues et pull requests sont bienvenues, en français ou en anglais. Pour un changement de comportement, ouvrez d’abord une issue pour en discuter ; pour une correction de bug, une pull request directe est parfaite.

## Mettre en place l’environnement

1. Installez Visual Studio 2022 ou 2026 (Build Tools acceptés) avec la charge de travail **Développement Desktop en C++**, la cible Windows 11/10 SDK et CMake 3.20+.
2. Clonez le dépôt, puis :

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\test.ps1
```

Le script de test relance la compilation puis exécute CTest. Pour aller plus vite après une compilation :

```powershell
ctest --test-dir build -C Release --output-on-failure
```

## Ce que la suite vérifie

- `horschamp_unit_tests` : géométrie des rectangles et de l’union des écrans, seuil des 25 %, calcul de la cible, formatage français ; contrastes WCAG des palettes pour dix accents et les deux thèmes ; mise en page des contrôles, du bandeau d’erreur et de la barre de défilement.
- `horschamp_integration_tests` : création de vraies fenêtres Win32 hors écran, filtrage des fenêtres d’outil, des fenêtres réduites et des fenêtres disparues, déplacement effectif, restauration d’une fenêtre agrandie, taille conservée ou bornée.
- `horschamp_e2e` : lance l’exécutable, crée dix fenêtres hors écran, clique sur **Recentrer**, vérifie le déplacement, puis parcourt le reste de la liste au clavier (Fin, Tab, Entrée) pour exercer le défilement et le focus avant de fermer l’application.

## Revue visuelle

L’outil de capture lance l’exécutable, attend son premier rendu, photographie sa fenêtre puis le referme :

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\capture.ps1 `
    -Output .\docs\captures\apercu-clair.png -Theme light
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\capture.ps1 `
    -Output .\docs\captures\apercu-sombre.png -Theme dark
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\capture.ps1 `
    -Output .\docs\captures\apercu-vide.png -Empty
```

`-Tabs 1` photographie l’anneau de focus sur le premier bouton de ligne. `-Accent 0078D4` remplace la couleur d’accent, `-ProcessId` limite la liste à un processus.

Pour une liste longue, `horschamp_fixture_host.exe` (construit avec les tests) crée des fenêtres de démonstration hors écran :

```powershell
.\build\Release\horschamp_fixture_host.exe 10 "Atelier de démonstration"
```

Lancez ensuite Hors-champ normalement : les fenêtres de l’hôte de démonstration apparaissent dans la liste. Arrêtez l’hôte avec `Stop-Process -Name horschamp_fixture_host` (ou le gestionnaire des tâches).

## Variables d’environnement de test

| Variable | Effet |
|---|---|
| `HORSCHAMP_THEME=light|dark` | Force le thème applicatif. |
| `HORSCHAMP_ACCENT=RRGGBB` | Remplace la couleur d’accent lue dans Windows. |
| `HORSCHAMP_ONLY_PID=n` | Ne scanne que les fenêtres de ce processus. |

Ces variables ne sont pas des réglages utilisateur : elles servent aux captures, aux tests et au débogage. L’application n’écrit jamais dans le registre.

## Conventions de code

- C++17, API Win32/Direct2D, aucune bibliothèque tierce à l’exécution. Le code de logique pure (`geometry`, `theme`, `layout`) ne dépend pas de Win32 et reste testable seul.
- Les scripts PowerShell du dépôt sont en **ASCII pur** (les accents y sont interdits, même dans les commentaires) et les fichiers texte en UTF-8 avec fins de ligne LF.
- Pas de code mort, de fonction vide, de placeholder. Toute correction de bug arrive avec un test qui échouait avant et passe après.
- Les textes visibles sont en français, avec apostrophes typographiques et espaces insécables fines pour les milliers.
- Commits descriptifs en français, par exemple : `Corrige le recentrage des fenêtres agrandies sur un écran secondaire`.
- Pas de secret, d’identifiant ou de donnée personnelle dans le dépôt, les captures ou les journaux.

## Signaler un problème

Indiquez la version de Windows, l’échelle d’affichage, le nombre et la disposition des écrans, l’application concernée et ce que vous avez observé. Une capture de la liste Hors-champ suffit souvent ; masquez les titres de fenêtres sensibles. Pour une faille de sécurité, suivez [SECURITY.md](SECURITY.md) plutôt que d’ouvrir une issue publique.
