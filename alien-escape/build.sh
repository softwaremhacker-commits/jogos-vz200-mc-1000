#!/bin/sh
# Recompila o Alien Escape MC-1000 nas duas versoes de video:
#   CG6 128x192 (alien / alien-basic)
#   GR  128x64  (alien-gr / alien-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o alien src/alien.c
cp alien alien.bin
zcc +mc1000 $FLAGS -o alien-basic src/alien.c
cp alien-basic alien-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o alien-gr src/alien.c
cp alien-gr alien-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o alien-gr-basic src/alien.c
cp alien-gr-basic alien-gr-basic.bin
ls -lh alien.bin alien.cas alien.wav \
       alien-basic.bin alien-basic.cas alien-basic.wav \
       alien-gr.bin alien-gr.cas alien-gr.wav \
       alien-gr-basic.bin alien-gr-basic.cas alien-gr-basic.wav
