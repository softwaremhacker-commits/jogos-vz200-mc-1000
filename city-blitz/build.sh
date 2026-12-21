#!/bin/sh
# Recompila o City Blitz MC-1000 nas duas versoes de video:
#   CG6 128x192 (city / city-basic)
#   GR  128x64  (city-gr / city-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o city src/city.c
cp city city.bin
zcc +mc1000 $FLAGS -o city-basic src/city.c
cp city-basic city-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o city-gr src/city.c
cp city-gr city-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o city-gr-basic src/city.c
cp city-gr-basic city-gr-basic.bin
ls -lh city.bin city.cas city.wav \
       city-basic.bin city-basic.cas city-basic.wav \
       city-gr.bin city-gr.cas city-gr.wav \
       city-gr-basic.bin city-gr-basic.cas city-gr-basic.wav
