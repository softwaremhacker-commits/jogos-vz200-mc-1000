#!/bin/sh
# Recompila o Cosmic Rescue MC-1000 nas duas versoes de video:
#   CG6 128x192 (cosmic / cosmic-basic)
#   GR  128x64  (cosmic-gr / cosmic-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o cosmic src/cosmic.c
cp cosmic cosmic.bin
zcc +mc1000 $FLAGS -o cosmic-basic src/cosmic.c
cp cosmic-basic cosmic-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o cosmic-gr src/cosmic.c
cp cosmic-gr cosmic-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o cosmic-gr-basic src/cosmic.c
cp cosmic-gr-basic cosmic-gr-basic.bin
ls -lh cosmic.bin cosmic.cas cosmic.wav \
       cosmic-basic.bin cosmic-basic.cas cosmic-basic.wav \
       cosmic-gr.bin cosmic-gr.cas cosmic-gr.wav \
       cosmic-gr-basic.bin cosmic-gr-basic.cas cosmic-gr-basic.wav
