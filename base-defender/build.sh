#!/bin/sh
# Recompila o Base Defender MC-1000 nas duas versoes de video:
#   CG6 128x192 (base / base-basic)
#   GR  128x64  (base-gr / base-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o base src/base.c
cp base base.bin
zcc +mc1000 $FLAGS -o base-basic src/base.c
cp base-basic base-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o base-gr src/base.c
cp base-gr base-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o base-gr-basic src/base.c
cp base-gr-basic base-gr-basic.bin
ls -lh base.bin base.cas base.wav \
       base-basic.bin base-basic.cas base-basic.wav \
       base-gr.bin base-gr.cas base-gr.wav \
       base-gr-basic.bin base-gr-basic.cas base-gr-basic.wav
