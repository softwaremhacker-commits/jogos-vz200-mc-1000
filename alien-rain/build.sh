#!/bin/sh
# Recompila o Alien Rain MC-1000 nas duas versoes de video:
#   CG6 128x192 (rain / rain-basic)
#   GR  128x64  (rain-gr / rain-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o rain src/rain.c
cp rain rain.bin
zcc +mc1000 $FLAGS -o rain-basic src/rain.c
cp rain-basic rain-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o rain-gr src/rain.c
cp rain-gr rain-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o rain-gr-basic src/rain.c
cp rain-gr-basic rain-gr-basic.bin
ls -lh rain.bin rain.cas rain.wav \
       rain-basic.bin rain-basic.cas rain-basic.wav \
       rain-gr.bin rain-gr.cas rain-gr.wav \
       rain-gr-basic.bin rain-gr-basic.cas rain-gr-basic.wav
