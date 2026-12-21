#!/bin/sh
# Recompila o Dawn Patrol MC-1000 nas duas versoes de video:
#   CG6 128x192 (dawn / dawn-basic)
#   GR  128x64  (dawn-gr / dawn-gr-basic, -DGR_MODE)
# cada uma em versao TLOAD (modo de jogo) e BASIC LOAD+RUN.
# Usa o z88dk local do projeto do Freeway se existir, senao o
# do PATH.
set -e
cd "$(dirname "$0")"
for cand in \
    "$HOME/workspace/projects/freeway-mc1000/tools/z88dk" \
    "../../../../projects/freeway-mc1000/tools/z88dk" \
    "../freeway-mc1000/tools/z88dk"; do
    if [ -x "$cand/bin/zcc" ]; then
        Z88DK_HOME=$(cd "$cand" && pwd)
        PATH="$Z88DK_HOME/bin:$PATH"
        ZCCCFG="$Z88DK_HOME/lib/config"
        export Z88DK_HOME PATH ZCCCFG
        break
    fi
done
FLAGS="-create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast"
zcc +mc1000 -subtype=gaming $FLAGS -o dawn src/dawn.c
cp dawn dawn.bin
zcc +mc1000 $FLAGS -o dawn-basic src/dawn.c
cp dawn-basic dawn-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o dawn-gr src/dawn.c
cp dawn-gr dawn-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o dawn-gr-basic src/dawn.c
cp dawn-gr-basic dawn-gr-basic.bin
ls -lh dawn.bin dawn.cas dawn.wav \
       dawn-basic.bin dawn-basic.cas dawn-basic.wav \
       dawn-gr.bin dawn-gr.cas dawn-gr.wav \
       dawn-gr-basic.bin dawn-gr-basic.cas dawn-gr-basic.wav
