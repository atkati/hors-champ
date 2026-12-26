# Sécurité

Hors-champ s’exécute avec les privilèges normaux de l’utilisateur (`asInvoker`), n’ouvre aucune connexion réseau, n’écrit ni dans le registre ni sur le disque et ne charge aucun module tiers. Il lit le thème de l’utilisateur courant et demande aux fenêtres cibles leur icône via un message fenêtré borné dans le temps.

## Signaler une vulnérabilité

Merci de ne pas ouvrir d’issue publique pour une faille exploitable. Utilisez l’onglet **Security → Report a vulnerability** du dépôt GitHub (GitHub Security Advisories). Indiquez la version de Windows, les étapes de reproduction et l’impact estimé. Une réponse est habituellement apportée sous quelques jours ; une correction est publiée dès que possible, avec crédit si vous le souhaitez.

## Périmètre

Sont notamment pertinents : un déplacement de fenêtre non voulu (PID/HWND recyclé, confusion de processus), un déni de service par une fenêtre malveillante (blocage de l’interface, boucle de messages), un débordement lors du traitement des noms, icônes ou rectangles, ou une lecture hors du périmètre annoncé. Les limites connues et assumées (fenêtres élevées non déplaçables, pas de surveillance continue) ne sont pas des vulnérabilités.
