#!/bin/sh
# Recompila o Asteroids MC-1000 nas duas versoes de video:
#   CG6 128x192 (asteroids / asteroids-basic)
#   GR  128x64  (asteroids-gr / asteroids-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o asteroids src/asteroids.c
cp asteroids asteroids.bin
zcc +mc1000 $FLAGS -o asteroids-basic src/asteroids.c
cp asteroids-basic asteroids-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o asteroids-gr src/asteroids.c
cp asteroids-gr asteroids-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o asteroids-gr-basic src/asteroids.c
cp asteroids-gr-basic asteroids-gr-basic.bin
ls -lh asteroids.bin asteroids.cas asteroids.wav \
       asteroids-basic.bin asteroids-basic.cas asteroids-basic.wav \
       asteroids-gr.bin asteroids-gr.cas asteroids-gr.wav \
       asteroids-gr-basic.bin asteroids-gr-basic.cas asteroids-gr-basic.wav
