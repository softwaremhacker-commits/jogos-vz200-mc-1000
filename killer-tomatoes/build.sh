#!/bin/sh
# Recompila o Attack of the Killer Tomatoes MC-1000 nas duas versoes de video:
#   CG6 128x192 (tomatoes / tomatoes-basic)
#   GR  128x64  (tomatoes-gr / tomatoes-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o tomatoes src/tomatoes.c
cp tomatoes tomatoes.bin
zcc +mc1000 $FLAGS -o tomatoes-basic src/tomatoes.c
cp tomatoes-basic tomatoes-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o tomatoes-gr src/tomatoes.c
cp tomatoes-gr tomatoes-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o tomatoes-gr-basic src/tomatoes.c
cp tomatoes-gr-basic tomatoes-gr-basic.bin
ls -lh tomatoes.bin tomatoes.cas tomatoes.wav \
       tomatoes-basic.bin tomatoes-basic.cas tomatoes-basic.wav \
       tomatoes-gr.bin tomatoes-gr.cas tomatoes-gr.wav \
       tomatoes-gr-basic.bin tomatoes-gr-basic.cas tomatoes-gr-basic.wav
