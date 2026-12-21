#!/bin/sh
# Recompila o Super Snake MC-1000 nas duas versoes de video:
# CG6 (128x192, 6 KB) e GR (128x64, 2 KB, -DSNAKE_GR), cada uma
# em TLOAD (modo de jogo) e BASIC LOAD+RUN.
# Usa o z88dk local do projeto do Freeway se existir, senao o do PATH.
set -e
cd "$(dirname "$0")"
for d in "$HOME/workspace/projects/freeway-mc1000/tools/z88dk" \
         ../../../../projects/freeway-mc1000/tools/z88dk; do
    if [ -x "$d/bin/zcc" ]; then
        Z88DK_HOME="$(cd "$d" && pwd)"
        PATH="$Z88DK_HOME/bin:$PATH"
        ZCCCFG="$Z88DK_HOME/lib/config"
        export Z88DK_HOME PATH ZCCCFG
        break
    fi
done
# CG6 (padrao)
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake src/snake.c
cp snake snake.bin
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-basic src/snake.c
cp snake-basic snake-basic.bin
# GR
zcc +mc1000 -subtype=gaming -create-app -m -O3 -DSNAKE_GR -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-gr src/snake.c
cp snake-gr snake-gr.bin
zcc +mc1000 -create-app -m -O3 -DSNAKE_GR -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-gr-basic src/snake.c
cp snake-gr-basic snake-gr-basic.bin
ls -lh snake.bin snake.cas snake.wav \
       snake-basic.bin snake-basic.cas snake-basic.wav \
       snake-gr.bin snake-gr.cas snake-gr.wav \
       snake-gr-basic.bin snake-gr-basic.cas snake-gr-basic.wav
