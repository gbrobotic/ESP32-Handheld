#!/usr/bin/env bash
# Desktop simulator for the handheld UI (Linux, macOS or Windows/WSL; needs git, g++ and gcc).
# Runs the real screen and model code, clicks through every screen, checks the
# logic and writes PNG screenshots to ./shots
set -e
cd "$(dirname "$0")"
SK=../..
DEPS=.deps
L=$DEPS/LovyanGFX/src

if [ ! -d "$DEPS/LovyanGFX" ]; then
  git clone --depth 1 https://github.com/lovyan03/LovyanGFX.git "$DEPS/LovyanGFX"
fi
if [ ! -f "$DEPS/liblgfx.a" ]; then
  echo "Building LovyanGFX for the desktop (one time)..."
  mkdir -p "$DEPS/obj"
  for f in $L/lgfx/v1/*.cpp; do g++ -std=c++17 -O1 -DLGFX_LINUX_FB -I$L -c "$f" -o "$DEPS/obj/$(basename "$f").o"; done
  for f in $L/lgfx/utility/*.c $L/lgfx/Fonts/efont/*.c $L/lgfx/Fonts/IPA/*.c; do
    gcc -O1 -DLGFX_LINUX_FB -I$L -c "$f" -o "$DEPS/obj/$(basename "$f").o"
  done
  ar rcs "$DEPS/liblgfx.a" $DEPS/obj/*.o
fi

MODULES="events timekeeper settings theme stats tasks habits food focus timers alarms storage buzzer input power system
         textutil mic recorder transcribe notes plan framebuf widgets ui ui_home ui_lists ui_notes ui_timers ui_alarms ui_system ui_food"
SRCS=""
for m in $MODULES; do SRCS="$SRCS $SK/$m.cpp"; done
g++ -std=c++17 -O1 -g -DHH_SIM -DLGFX_LINUX_FB -Wall -Wno-unused-function -Ishim -I$SK -I$L $SRCS sim_platform.cpp sim_main.cpp \
    "$DEPS/liblgfx.a" -lpthread -o sim
# every screen in both finishes
mkdir -p shots/paper shots/graphite
./sim shots/paper paper
./sim shots/graphite graphite
