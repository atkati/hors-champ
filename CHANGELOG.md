# Journal des versions

Toutes les dates sont au format AAAA-MM-JJ. Le projet suit une numérotation sémantique simple : majeur pour un changement de comportement visible, mineur pour une fonctionnalité, correctif pour une correction.

## 1.0.0 — 2026-12-26

Première version publique.

- Détection immédiate, au premier affichage, des fenêtres visibles dont moins d’un quart de la surface reste sur l’union des écrans.
- Exclusion des fenêtres réduites, cloisonnées (autres bureaux virtuels, UWP suspendues), des fenêtres d’outil et des éléments du shell.
- Liste triée avec icône réelle de l’application, nom lisible, titre de fenêtre et position (« 1 280 px à gauche », « 82 % hors écran »).
- Bouton **Recentrer** : centrage dans la zone de travail de l’écran principal, réduction si la fenêtre dépasse, restauration préalable d’une fenêtre agrandie, vérification du résultat et retour au premier plan de la fenêtre récupérée.
- Messages d’erreur explicites : fenêtre disparue entre-temps, déplacement refusé par Windows pour une application élevée, autre erreur Win32.
- Actualisation à l’ouverture, à la reprise du focus, après déplacement, avec F5, et sur changement d’affichage ou de thème. Aucun minuteur en arrière-plan.
- Interface Direct2D/DirectWrite soignée : coins arrondis natifs, thème clair/sombre de Windows, palette dérivée de la couleur d’accent, contraste élevé, DPI par écran.
- Navigation complète au clavier (Tab, Entrée/Espace, flèches, Début/Fin, Page précédente/suivante, F5, Échap), anneau de focus visible, barre de défilement personnalisée.
- Aucun écran de chargement, aucune animation, aucun appel réseau, aucune télémétrie, aucune écriture sur disque.
- Exécutable unique de moins de 400 Ko, runtime C++ statique, aucune dépendance tierce.
- Documentation française, licence MIT, intégration continue Windows et publication automatique des versions étiquetées.
