#!/bin/sh
# Recompila o Mousetrap MC-1000 nas duas versoes de video:
#   CG6 128x192 (mouse / mouse-basic)
#   GR  128x64  (mouse-gr / mouse-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o mouse src/mouse.c
cp mouse mouse.bin
zcc +mc1000 $FLAGS -o mouse-basic src/mouse.c
cp mouse-basic mouse-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o mouse-gr src/mouse.c
cp mouse-gr mouse-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o mouse-gr-basic src/mouse.c
cp mouse-gr-basic mouse-gr-basic.bin
ls -lh mouse.bin mouse.cas mouse.wav \
       mouse-basic.bin mouse-basic.cas mouse-basic.wav \
       mouse-gr.bin mouse-gr.cas mouse-gr.wav \
       mouse-gr-basic.bin mouse-gr-basic.cas mouse-gr-basic.wav
