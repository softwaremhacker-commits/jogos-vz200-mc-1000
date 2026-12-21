#!/bin/sh
# Recompila o VZ Invaders MC-1000 nas duas versoes de video:
#   CG6 128x192 (invaders / invaders-basic)
#   GR  128x64  (invaders-gr / invaders-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o invaders src/invaders.c
cp invaders invaders.bin
zcc +mc1000 $FLAGS -o invaders-basic src/invaders.c
cp invaders-basic invaders-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o invaders-gr src/invaders.c
cp invaders-gr invaders-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o invaders-gr-basic src/invaders.c
cp invaders-gr-basic invaders-gr-basic.bin
ls -lh invaders.bin invaders.cas invaders.wav \
       invaders-basic.bin invaders-basic.cas invaders-basic.wav \
       invaders-gr.bin invaders-gr.cas invaders-gr.wav \
       invaders-gr-basic.bin invaders-gr-basic.cas invaders-gr-basic.wav
