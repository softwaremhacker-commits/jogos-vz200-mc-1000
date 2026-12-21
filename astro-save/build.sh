#!/bin/sh
# Recompila o Astro Save MC-1000 nas duas versoes de video:
#   CG6 128x192 (astro / astro-basic)
#   GR  128x64  (astro-gr / astro-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o astro src/astro.c
cp astro astro.bin
zcc +mc1000 $FLAGS -o astro-basic src/astro.c
cp astro-basic astro-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o astro-gr src/astro.c
cp astro-gr astro-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o astro-gr-basic src/astro.c
cp astro-gr-basic astro-gr-basic.bin
ls -lh astro.bin astro.cas astro.wav \
       astro-basic.bin astro-basic.cas astro-basic.wav \
       astro-gr.bin astro-gr.cas astro-gr.wav \
       astro-gr-basic.bin astro-gr-basic.cas astro-gr-basic.wav
