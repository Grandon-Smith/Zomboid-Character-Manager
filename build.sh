#!/bin/sh
set -eu
mkdir -p dist
winegcc -b x86_64-w64-mingw32 -DUNICODE -D_UNICODE -Wall -O2 -mwindows src/main.c -o dist/ZomboidManager.exe -lgdi32 -luser32 -lshell32 -lbcrypt -lcomctl32
