#!/bin/sh
# Build the native preview and render out/sheet.png (all expressions) and out/anim.gif
set -e
cd "$(dirname "$0")"
P=../..; D=$P/.pio/libdeps/esp32c3
# The firmware's copy: PlatformIO puts the 1.x that platformio.ini asks for in "...@1.x" when another
# library pulled the newest (2.x, sources in src/) into the plain folder
G=$(ls -d "$D"/Adafruit\ GFX\ Library@1* 2>/dev/null | tail -1); [ -n "$G" ] || G="$D/Adafruit GFX Library"
[ -d "$G/src" ] && G="$G/src"
J=$D/ArduinoJson/src
mkdir -p out/sheet out/anim && rm -f out/sheet/* out/anim/*
c++ -std=c++17 -O1 -w -DARDUINO=100 -Ishim -I$P/include -I"$G" -o out/preview preview.cpp \
    $P/src/face_renderer.cpp $P/src/display_manager.cpp "$G/Adafruit_GFX.cpp"
c++ -std=c++17 -w -DARDUINO=100 -Ishim -I$P/include -o out/touch_test touch_test.cpp $P/src/touch_input.cpp && out/touch_test
out/preview sheet out/sheet && out/preview anim out/anim
cd out
for f in sheet/*.pbm; do magick "$f" -negate -scale 300% -bordercolor '#333' -border 2 \
    -gravity south -background black -fill white -splice 0x16 -font /System/Library/Fonts/Helvetica.ttc -pointsize 13 -annotate +0+1 "$(basename "$f" .pbm | cut -d_ -f2)" "${f%.pbm}.png"; done
magick montage sheet/*.png -tile 5x -geometry +6+6 -background black sheet.png
# other eye styles: Neutral, Happy, Angry, Sad, Love for each
for st in 1 2 3; do mkdir -p style$st && rm -f style$st/*; ./preview sheet style$st $st; done
magick montage $(for st in 1 2 3; do for e in 00 01 06 07 02; do echo style$st/${e}_*.pbm; done; done) \
    -tile 5x -geometry 256x128+4+4 -filter point -background '#444' styles.png && magick styles.png -negate styles.png
magick -delay 3.33 anim/*.pbm -negate -scale 300% -layers Optimize anim.gif
echo "out/sheet.png out/anim.gif"
cd ..
# Menu, boot logo, hold icons, transitions
c++ -std=c++17 -O1 -w -DARDUINO=100 -Ishim -I$P/include -I"$G" -o out/menu_preview menu_preview.cpp \
    $P/src/menu_system.cpp $P/src/display_manager.cpp "$G/Adafruit_GFX.cpp"
rm -rf out/ui && mkdir -p out/ui && out/menu_preview out/ui
for s in boot menu hold trans; do
  magick montage out/ui/$s/*.pbm -tile 4x -geometry 256x128+4+4 -filter point -background '#444' out/$s.png && magick out/$s.png -negate out/$s.png
done
magick -delay 3.33 out/ui/anim/*.pbm -negate -scale 300% -layers Optimize out/ui.gif
echo "out/boot.png out/menu.png out/hold.png out/trans.png out/ui.gif"
# India Info pages, rendered from a saved feed (fetch one with: curl http://<pi>:8450/feed > out/feed.json)
if [ -f out/feed.json ]; then
  c++ -std=c++17 -O1 -w -DARDUINO=100 -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 \
      -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_STD_STREAM=1 \
      -Ishim -I$P/include -I"$G" -I$J -o out/info_preview info_preview.cpp net_fetch_shim.cpp \
      $P/src/app_world_info.cpp $P/src/ui_kit.cpp $P/src/display_manager.cpp "$G/Adafruit_GFX.cpp"
  mkdir -p out/info && rm -f out/info/*.pbm && out/info_preview out/feed.json out/info
  magick montage out/info/*.pbm -tile 4x -geometry 256x128+4+4 -filter point -background '#444' out/info.png && magick out/info.png -negate out/info.png
  echo "out/info.png"
fi
# Settings list (no data needed)
c++ -std=c++17 -O1 -w -DARDUINO=100 -Ishim -I$P/include -I"$G" -o out/settings_preview settings_preview.cpp \
    $P/src/app_settings.cpp $P/src/ui_kit.cpp $P/src/face_renderer.cpp $P/src/display_manager.cpp "$G/Adafruit_GFX.cpp"
mkdir -p out/settings && rm -f out/settings/*.pbm && out/settings_preview out/settings
magick montage out/settings/*.pbm -tile 3x -geometry 256x128+4+4 -filter point -background '#444' out/settings.png && magick out/settings.png -negate out/settings.png
echo "out/settings.png"
# Weather / Server / Clock screens, from saved Pi responses:
#   curl "http://<pi>:8450/weather?lat=28.61&lon=77.21" > out/weather.json; curl http://<pi>:8450/server > out/server.json
if [ -f out/weather.json ] && [ -f out/server.json ]; then
  c++ -std=c++17 -O1 -w -DARDUINO=100 -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 \
      -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_STD_STREAM=1 \
      -Ishim -I$P/include -I"$G" -I$J -o out/screens_preview screens_preview.cpp net_fetch_shim.cpp \
      $P/src/app_weather.cpp $P/src/app_server.cpp $P/src/app_clock.cpp $P/src/ui_kit.cpp $P/src/face_renderer.cpp $P/src/display_manager.cpp \
      "$G/Adafruit_GFX.cpp"
  mkdir -p out/screens && rm -f out/screens/*.pbm && out/screens_preview out/weather.json out/server.json out/screens
  for t in w:weather s:server c:clock; do   # one sheet per app, 2x so single pixels stay visible
    magick montage out/screens/${t%%:*}*.pbm -tile 4x -geometry 256x128+4+4 -filter point -background '#444' out/${t#*:}.png && magick out/${t#*:}.png -negate out/${t#*:}.png
  done
  echo "out/weather.png out/server.png out/clock.png"
fi
# Games list + all four games, driven by scripted touches (out/games_<name>.png)
c++ -std=c++17 -O1 -w -DARDUINO=100 -Ishim -I$P/include -I"$G" -o out/games_preview games_preview.cpp \
    $P/src/app_games.cpp $P/src/game_*.cpp $P/src/face_renderer.cpp $P/src/display_manager.cpp "$G/Adafruit_GFX.cpp"
rm -rf out/games && mkdir -p out/games && out/games_preview out/games
for g in out/games/*/; do
  for f in $g*.pbm; do magick "$f" -negate -filter point -resize 300% -bordercolor '#333' -border 2 -gravity south -background black \
      -fill white -splice 0x16 -font /System/Library/Fonts/Helvetica.ttc -pointsize 13 -annotate +0+1 "$(basename "$f" .pbm)" "${f%.pbm}.png"; done
  magick montage $g*.png -tile 3x -geometry +6+6 -background black out/games_$(basename $g).png
  echo out/games_$(basename $g).png
done
