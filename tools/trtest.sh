#!/bin/sh
# Offline check of the Spanish phrase table: tools/trtest.sh < english_lines.txt
cd "$(dirname "$0")/.."
W64DEVKIT="${W64DEVKIT:-$HOME/tools/w64x64/w64devkit}"
export PATH="$W64DEVKIT/bin:$PATH"
gcc -O1 -Wall -Wextra -Isrc -include windows.h -o out/trtest.exe tools/trtest.c src/tr.c 2>&1 | grep -v "^$" >&2
./out/trtest.exe 'data\'
