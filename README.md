# Hors-champ

<img src="docs/captures/icone-hors-champ.png" width="88" align="right" alt="Icône de Hors-champ">

**Les fenêtres égarées reviennent à l’écran.**

Hors-champ est un utilitaire Windows natif : il repère les applications dont une fenêtre se retrouve hors de tous les écrans, puis les ramène sur l’écran principal en un clic. Son nom vient du cinéma : le hors-champ, c’est ce qui sort du cadre. Ici, ce sont vos fenêtres.

![Hors-champ en thème clair : une fenêtre LM Studio hors écran et le bouton Recentrer](docs/captures/apercu-clair.png)

## Télécharger

**[Télécharger HorsChamp.exe](https://github.com/atkati/hors-champ/releases/latest/download/HorsChamp.exe)** · [Empreinte SHA-256](https://github.com/atkati/hors-champ/releases/latest/download/HorsChamp.exe.sha256) · [Toutes les versions](https://github.com/atkati/hors-champ/releases)

- Windows 10 (version 1809 ou ultérieure) ou Windows 11, en 64 bits.
- Un seul fichier de moins de 400 Ko, sans installation : aucune dépendance à .NET, aucune DLL tierce, aucun runtime à installer.
- **Pas d’écran de chargement** : ni splash, ni spinner, ni attente artificielle. L’interface s’affiche directement avec sa liste déjà remplie.
- L’exécutable n’est pas signé numériquement : Windows peut afficher un avertissement SmartScreen. Choisissez « Informations complémentaires » puis « Exécuter quand même », ou compilez depuis les sources.

## Utilisation

1. Lancez `HorsChamp.exe`.
2. Si des fenêtres sont égarées, cliquez sur **Recentrer** face à celle que vous voulez retrouver. Elle est déplacée sur votre écran principal et redevient immédiatement utilisable ; Hors-champ reste ouvert derrière.

Rien d’autre : ni assistant, ni réglage, ni compte.

Hors-champ retient les fenêtres qui remplissent **toutes** ces conditions :

- elles sont visibles et ne sont pas réduites dans la barre des tâches ;
- elles ne sont ni cloisonnées (fenêtre d’un autre bureau virtuel, application UWP suspendue), ni une fenêtre d’outil ou un élément du shell Windows ;
- elles ont un titre et une taille comparables à une vraie fenêtre ;
- **moins d’un quart de leur surface reste visible** sur l’ensemble des écrans. Un simple débordement de cadre de quelques pixels n’est donc pas signalé.

Pour chaque fenêtre, la ligne indique son icône, son application, son titre et où elle se trouve : « 1 280 px à gauche » pour une fenêtre entièrement sortie du cadre, ou « 82 % hors écran » pour une fenêtre presque entièrement masquée.

**Recentrer** restaure d’abord une fenêtre agrandie, la centre dans la zone de travail de l’écran principal, la réduit si elle est plus grande que cet écran, puis la passe au premier plan. Si la fenêtre a disparu entre-temps, ou si Windows refuse le déplacement (application lancée en administrateur), l’interface affiche un message explicite.

La liste est actualisée à l’ouverture, quand Hors-champ reprend le focus, après chaque déplacement, avec **F5**, et lorsque la configuration d’affichage ou le thème change. Aucun minuteur ne tourne en arrière-plan : au repos, l’application reste silencieuse et ne fait aucun travail d’analyse.

### Clavier et souris

| Action | Touche |
|---|---|
| Passer d’un contrôle à l’autre | Tab / Maj+Tab |
| Activer le contrôle qui a le focus | Entrée ou Espace |
| Aller au bouton de la première / dernière ligne | Début / Fin |
| Changer de ligne | Flèches haut et bas |
| Faire défiler la liste | Molette, Page précédente / Page suivante |
| Actualiser la liste | F5 |
| Effacer un message d’erreur | Échap |
| Fermer la fenêtre | Alt+F4 |

Le focus clavier est toujours visible. La barre de défilement apparaît uniquement quand la liste dépasse de la fenêtre.

### Thème et affichage

- Suit le thème clair/sombre des applications Windows et la **couleur d’accent** choisie par l’utilisateur ; les changements de thème sont pris en compte à chaud.
- Le mode **contraste élevé** de Windows est respecté (couleurs système).
- Prise en charge fine des DPI par écran (PerMonitorV2) : le rendu reste net de 100 % à 200 % et plus, y compris après déplacement entre des écrans de densités différentes.
- Fenêtre redimensionnable et agrandissable, coins arrondis natifs sous Windows 11.
- Aucune animation : pas de mouvement décoratif, de scintillement ni de transition imposée.

| Thème sombre | Aucune fenêtre hors écran |
|---|---|
| ![Hors-champ en thème sombre](docs/captures/apercu-sombre.png) | ![État vide de Hors-champ](docs/captures/apercu-vide.png) |

## Ce que Hors-champ ne fait pas

- Il ne surveille pas le bureau en continu, ne se lance pas au démarrage et n’ajoute pas d’icône dans la zone de notification. C’est un lanceur volontairement minimal, pas un service.
- Il ignore les fenêtres réduites dans la barre des tâches et les fenêtres cloisonnées : ce ne sont pas des fenêtres perdues, et les déplacer serait intrusif.
- Il ne s’élève pas automatiquement en administrateur. Windows interdit à un processus non élevé de déplacer les fenêtres d’une application élevée. Dans ce cas : fermez Hors-champ, puis relancez-le avec « Exécuter en tant qu’administrateur » et cliquez de nouveau sur Recentrer.
- Les applications UWP peuvent afficher l’icône générique de leur hébergeur plutôt que leur icône spécifique.

## Confidentialité

Hors-champ est entièrement local : **aucun appel réseau, aucune télémétrie, aucun historique, aucune écriture dans le registre**. Il lit uniquement le thème et la couleur d’accent dans le registre de l’utilisateur courant, et n’écrit rien sur le disque. Son code tient en quelques fichiers lisibles, sans bibliothèque tierce.

## Développement

Application **C++17 Win32** native, dessinée avec **Direct2D / DirectWrite / WIC** et intégrée à DWM. Le runtime C++ est lié statiquement : ni .NET, ni Visual C++ Redistributable, ni Electron. Voir [l’architecture](docs/ARCHITECTURE.md) pour le détail des modules et des règles de détection.

Prérequis : Visual Studio 2022 ou 2026 (Build Tools avec la charge de travail « Développement Desktop en C++ » et un SDK Windows 10/11), CMake 3.20 ou plus récent.

```powershell
# Compiler (Release, tests compris)
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1

# Tout tester : unitaires, intégration Win32, interface de bout en bout
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\test.ps1
```

L’exécutable est produit dans `build\Release\HorsChamp.exe`. La suite couvre la géométrie multi-écrans (union, seuils, cibles), les contrastes des palettes pour des accents extrêmes, la mise en page, l’énumération et le déplacement de vraies fenêtres Win32, puis un parcours complet de l’interface : clic sur Recentrer, défilement d’une liste de dix fenêtres, clavier et fermeture.

Pour les captures et tests visuels, deux variables d’environnement sont lues par l’application : `HORSCHAMP_THEME=light|dark` et `HORSCHAMP_ACCENT=RRGGBB`. `HORSCHAMP_ONLY_PID` limite l’analyse à un seul processus. Ces options ne sont jamais nécessaires à l’usage normal. Voir [CONTRIBUTING.md](CONTRIBUTING.md).

## Licence

[MIT](LICENSE) — © 2026 Pascal PORTIER (Atkati).
