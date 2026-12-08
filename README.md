# MINEBOY

Sandbox vue de dessus pour Game Boy Color : creuser, crafter, survivre à la nuit. Monde de 128×128 blocs, sauvegarde sur SRAM à pile (cartouche MBC5 + RAM + BATTERY). Tourne aussi sur Game Boy classique, en niveaux de gris.

## Contrôles

| Touche | En jeu | Dans le menu |
| --- | --- | --- |
| Croix | Se déplacer | Changer de ligne |
| A | Creuser / frapper | Fabriquer, ou prendre l'objet en main |
| B | Poser ou utiliser l'objet en main | Fermer |
| Select | Objet suivant | Nouveau monde (écran titre, si une sauvegarde existe) |
| Start | Menu craft / inventaire | Continuer (écran titre) ou fermer le menu |
| Gauche / Droite | — | Basculer entre craft et inventaire |

Tenir A creuse le bloc devant le personnage. Un pioche trop faible affiche le palier requis. B pose un bloc sur une case praticable, ou une planche sur l'eau (pont). Une pomme rend de la vie.

## Boucle de jeu

- Le cycle jour / crépuscule / nuit change les palettes (ou la palette DMG).
- La nuit, des créatures apparaissent hors de l'écran et poursuivent le joueur. Elles brûlent au soleil. Une torche dans les parages empêche un spawn.
- Cinq cœurs (10 PV). La vie remonte lentement hors de la nuit. À 0, retour au point d'apparition.
- L'état du joueur est écrit en SRAM régulièrement, à la mort, et à l'ouverture du menu. Le monde vit dans les banques SRAM 0 et 1, le joueur dans la banque 2 (magic `MB01`).

Minerai et outils suivent un palier : main, pioche en bois, en pierre, en fer. Le diamant ne sert qu'à l'épée.

### Recettes

À la main : planches (bois), bâtons (planches), établi (planches), torches (charbon + bâton).

À côté d'un établi : pioches et épées en bois, pierre ou fer, fourneau (pierre), épée en diamant.

À côté d'un fourneau : lingot de fer (minerai + charbon).

Les arbres donnent parfois une pomme.

## Compilation

Il faut [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020/releases) et Python 3.

```sh
export GBDK_HOME=/chemin/vers/gbdk
./build.sh
```

`build.sh` lance `gen_gfx.py` (génère `gfx.c` et `gfx.h` à partir de l'art ASCII), puis `lcc`. Le résultat est `mineboy.gbc`. Sans `GBDK_HOME`, le script utilise `./tools/gbdk` s'il est déjà là, sinon il télécharge GBDK 4.6.0 pour la plateforme courante (macOS arm64/x64, Linux arm64/x64).

Ouvrir la ROM dans un émulateur Game Boy Color (SameBoy, mGBA, BGB) avec la sauvegarde batterie activée. `mineboy.sav` est le fichier de sauvegarde de l'émulateur, pas une source.

## Fichiers

| Fichier | Rôle |
| --- | --- |
| `main.c` | Monde, joueur, craft, monstres, HUD, sauvegarde |
| `gen_gfx.py` | Générateur de tuiles, palettes et tables |
| `gfx.c`, `gfx.h` | Sortie du générateur, à ne pas éditer à la main |
| `build.sh` | Build |

Les drapeaux cartouche passés à `lcc` : compatible CGB (`-Wm-yc`), MBC5+RAM+BATTERY (`-Wm-yt0x1B`), nom `MINEBOY`.
