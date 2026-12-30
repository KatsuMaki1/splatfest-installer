#!/bin/sh
# PC build + screenshots of every screen in build-pc/shots (msys64 mingw64). Uses a fake SD card.
cd "$(dirname "$0")/.." || exit 1
S=build-pc/shots; F=build-pc/sd; rm -rf $S $F; mkdir -p $S "$F/wiiu/environments/aroma/plugins"
P="$F/wiiu/environments/Protarium Aroma"; mkdir -p "$P/plugins" "$P/modules"
touch "$P/plugins/sdcafiine.wps" "$P/modules/ContentRedirectionModule.wms"
(PATH=/c/msys64/mingw64/bin:$PATH
 g++ -std=c++17 -O1 -Wall -Wno-misleading-indentation src/main.cpp -o build-pc/spl.exe $(sdl2-config --cflags) -DSDL_MAIN_HANDLED -Umain -lSDL2_ttf -lSDL2 -lcurl -lz &&
 SPL_SD=$F build-pc/spl.exe $S/1.bmp a $S/2.bmp d a $S/3.bmp a $S/4.bmp working $S/5.bmp &&
 SPL_SD=$F build-pc/spl.exe a d a a a $S/6.bmp &&          # real downloads into the fake card
 SPL_SD=$F/none build-pc/spl.exe $S/7.bmp) || exit 1
python -c "
from PIL import Image
for i in range(1,8): Image.open(f'$S/{i}.bmp').convert('RGB').save(f'$S/{i}.png')
"
find $F -type f -printf '%s %P\n'
