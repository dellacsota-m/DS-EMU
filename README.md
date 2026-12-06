# GlassDS

Interface moderne en verre dépoli pour jouer aux jeux Nintendo DS sur Windows.
GlassDS ne contient **aucun émulateur** : il charge un *core libretro* (par défaut **melonDS**)
et construit toute l'interface autour (écrans libres, thèmes glass, barre d'outils).

## Obtenir l'application (sans rien installer sur ton PC de développement)

1. Envoie tout le contenu de ce dossier sur ton dépôt GitHub (y compris le dossier caché `.github`).
2. Onglet **Actions** → le workflow *Build Windows* se lance tout seul (ou bouton *Run workflow*). Compte ~10 min.
3. Quand il est vert, ouvre l'exécution → **Artifacts** → télécharge `GlassDS-windows` : il contient
   * `GlassDS-Setup.exe` : l'**installeur** (sans droits administrateur, raccourcis Bureau / menu Démarrer, association facultative des `.nds`) ;
   * `GlassDS-windows.zip` : la **version portable** (dézippe où tu veux, pas dans « Program Files »).

Le workflow télécharge aussi le core melonDS et le range dans `cores/`. Si ce téléchargement échoue (avertissement jaune
dans Actions), récupère `melondsds_libretro.dll` (ou `melonds_libretro.dll`) sur https://buildbot.libretro.com/nightly/windows/x86_64/latest/
et place-le dans le dossier `cores`.

Les sauvegardes, BIOS et cores sont dans les dossiers `saves`, `system` et `cores` **à côté de l'appli**. Si l'appli est dans un
dossier protégé (ex. « Program Files »), ils sont créés dans `%APPDATA%\GlassDS\GlassDS` à la place. Désinstaller ne supprime pas tes sauvegardes.

## Publier une version et mises à jour

* Le numéro de version est dans `CMakeLists.txt` (ligne `project(GlassDS VERSION 0.2.0 ...)`). Augmente-le avant de publier.
* Pour publier : sur GitHub → **Releases → Draft a new release** → crée l'étiquette `v0.2.0` (la même que dans `CMakeLists.txt`) → **Publish**.
  Le workflow compile et attache automatiquement `GlassDS-Setup.exe` et `GlassDS-windows.zip` à cette Release.
* L'appli vérifie au démarrage s'il existe une version plus récente (Réglages → *Mises à jour*, désactivable) et te prévient.
  Pour l'installer : télécharge `GlassDS-Setup.exe` depuis la page de la Release et lance-le par-dessus l'ancienne version (tes réglages et sauvegardes sont conservés).
  La vérification automatique ne fonctionne que si le dépôt est **public** ; sinon le bouton « Page des versions » reste utilisable.

## Utilisation

* **Ouvrir un jeu** : glisse la ROM `.nds` dans la fenêtre, ou `Ctrl+O`, ou `GlassDS.exe MonJeu.nds`.
* **BIOS / firmware** : le core peut en avoir besoin (`bios7.bin`, `bios9.bin`, `firmware.bin`).
  Mets-les dans le dossier `system` ou dans `system/melonDS DS` (bouton « Dossier des BIOS » dans les réglages). Si le jeu refuse de démarrer, c'est la première chose à vérifier.
* **Sauvegardes** : dans `saves/` (`MonJeu.sav` = sauvegarde du jeu, `MonJeu.state` = sauvegarde rapide).
  Tes anciens `.dsv` de DeSmuME se convertissent avec `python dsv_vers_sav.py MonJeu.dsv`.

### Écrans libres
* **Modification des écrans** (crayon, `F6`) : glisse un écran pour le déplacer, utilise les 8 poignées pour le redimensionner.
  Désactive le mode pour jouer (la souris redevient le stylet sur l'écran du bas).
* **Remplir** (`F4`) agrandit l'ensemble au maximum sans espace vide ; **Disposition** (`F3`) passe en revue 5 préréglages
  (Classique, Côte à côte, Haut dominant, Hybride, Bas incrusté) ; **Échanger** (`F2`) inverse les deux écrans.
* Réglages : ajustement automatique à la taille de la fenêtre, ratio 4:3 verrouillable, aimantation aux bords.
* **Ambiance** : un fond flou aux couleurs du jeu remplit les zones autour des écrans, pour qu'il n'y ait jamais de grand vide noir.

### Qualité d'image
Netteté **Nette** (par défaut, « sharp bilinear »), **Lissée**, **Pixels** ou **HD (4K)**, dans les réglages.
**HD (4K)** : rééchantillonnage bicubique avec accentuation locale, calculé par la carte graphique à la taille réelle de l'écran
(très utile en 4K ou avec un écran presque plein). Plus net qu'un simple lissage et sans halos ; ce n'est pas un agrandissement par IA.
Si le shader ne peut pas se charger, l'appli retombe sur « Lissée ». Il se combine avec la résolution de la 3D.
**Résolution de la 3D** (Réglages → Native / x2 / x3 / x4) : le core dessine les décors et personnages 3D à une résolution
plus élevée via OpenGL, ce qui rend le plein écran bien plus net. Les décors 2D, sprites et textes restent en basse résolution
(c'est la limite de l'émulation). Le jeu redémarre à chaque changement (les sauvegardes du jeu sont conservées).
Si OpenGL n'est pas disponible, l'appli revient toute seule au rendu logiciel et te le signale.

### Confort
Réglages → *Confort* : pause automatique quand la fenêtre n'est plus active, curseur masqué après quelques secondes en jeu.
La taille et la position de la fenêtre sont mémorisées d'une session à l'autre.

### Mode cinéma
Bouton « pellicule » (`F7`) : l'écran du haut passe en grand et celui du bas est masqué. Ça se fait aussi **tout seul pendant les
cinématiques** : l'appli repère que l'écran du bas reste noir (plus d'une seconde) alors que celui du haut affiche une image, puis
revient à ta disposition quand l'écran du bas se rallume. Désactivable dans les réglages (« Mode cinéma automatique »).
La ligne de diagnostic des réglages indique « cinématique détectée » quand la détection est active.

### Touches et manette
Par défaut (clavier AZERTY, positions identiques en QWERTY) :

| DS | Clavier | | DS | Clavier |
|---|---|---|---|---|
| Croix | Flèches | | L / R | A / Z |
| A / B | X / W | | Start | Entrée |
| X / Y | S / Q | | Select | Retour arrière |

* **Reconfigurer** : Réglages (`F9`) → section *Touches* → clique sur un bouton, puis appuie sur la touche voulue
  (`Échap` annule). Une touche ne sert qu'à un seul bouton. « Touches par défaut » remet tout à zéro.
* **Manette Xbox / compatible XInput** : détectée toute seule, même branchée en cours de jeu. Croix ou stick gauche,
  boutons en disposition Nintendo (B Xbox = A DS, A Xbox = B DS, Y = X, X = Y), `LB`/`RB` ou gâchettes = L/R,
  `Start` / `Back` = Start / Select.

Raccourcis : `F5` / `F8` sauvegarde / chargement rapides · `P` pause · `Tab` vitesse (x1, x1,5, x2, x4) · `M` muet ·
`F9` réglages · `F10` masquer la barre · `F11` plein écran (la barre réapparaît au bord gauche).

## Pour les développeurs
* Qt 6.5+ (6.7 utilisé par le workflow) : `cmake -S . -B build && cmake --build build`
* Faux core de test (sans émulateur) : `-DGLASSDS_TESTCORE=ON`, puis `GLASSDS_CORE=chemin/testcore_libretro.so`
* Options de test : `--selftest`, `--screenshot fichier.png`, `--dev-actions layout,edit`, `--dev-theme 2`
* Structure : `src/libretro_host.*` (chargement du core), `src/emulator.*` (thread, son, entrées, sauvegardes),
  `src/gamepad.*` (manette), `src/updater.*` (mises à jour), `installer/` (script Inno Setup), `resources/` (icône), `src/screen_item.*` (affichage d'un écran), `qml/` (interface).

## Licences
Code de GlassDS : à toi de choisir. `third_party/libretro/libretro.h` : MIT. Qt : LGPLv3. Le core melonDS : GPLv3 (programme séparé chargé à l'exécution).
Aucune ROM ni BIOS n'est fournie.
