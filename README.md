# Splatfest Installer (Wii U)

Homebrew Aroma qui prépare la console pour le Splatfest : il installe le mod et les plugins nécessaires sur la carte SD.

Interface en français si la console est en français, en anglais sinon.

1. Choix de l'environnement Aroma (automatique s'il n'y en a qu'un)
2. Choix de la version de Splatoon : Europe, USA ou Japon
3. Installation de ce qui manque : ContentRedirectionModule, SDCafiine (GitHub wiiu-env), NoHash (GameBanana)
4. Installation du mod dans `sd:/wiiu/sdcafiine/<title id>/ProtariumSplatfest/`

**Mod provisoire :** « White & Soft Pink Color Lock » d'Accumala. Pour mettre le vrai : `MOD_URL`, `MOD_NAME` et `PART[MOD]` dans `src/core.h` (zip contenant un dossier `content/`).

**État :** testé sur PC et dans Cemu, pas encore sur une vraie Wii U.

## Installer
Copier `SplatfestInstaller.wuhb` dans `sd:/wiiu/apps/`.

## Compiler
- Wii U (devkitPPC, wut, SDL2, SDL2_ttf, curl et mbedtls de msys64) : `make`
- Aperçus PC avec une fausse carte SD : `sh tools/shots.sh`
- Icônes et écrans de démarrage : `python tools/make_art.py`

## Crédits
NoHash : vyrval (CC BY-NC-ND 4.0). Mod : Accumala. SDCafiine et ContentRedirectionModule : wiiu-env.
Aucun n'est redistribué ici, ils sont téléchargés depuis leur page d'origine.
Police Splatoon : dépôt de frozenpandaman.
