#!/bin/sh
# Recompila o Caverns of Venus MC-1000 nas duas versoes de video:
#   CG6 128x192 (caverns / caverns-basic)
#   GR  128x64  (caverns-gr / caverns-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o caverns src/caverns.c
cp caverns caverns.bin
zcc +mc1000 $FLAGS -o caverns-basic src/caverns.c
cp caverns-basic caverns-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o caverns-gr src/caverns.c
cp caverns-gr caverns-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o caverns-gr-basic src/caverns.c
cp caverns-gr-basic caverns-gr-basic.bin
ls -lh caverns.bin caverns.cas caverns.wav \
       caverns-basic.bin caverns-basic.cas caverns-basic.wav \
       caverns-gr.bin caverns-gr.cas caverns-gr.wav \
       caverns-gr-basic.bin caverns-gr-basic.cas caverns-gr-basic.wav
