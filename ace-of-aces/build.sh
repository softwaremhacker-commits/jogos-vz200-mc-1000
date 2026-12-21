#!/bin/sh
# Recompila o Ace of Aces MC-1000 nas duas versoes de video:
#   CG6 128x192 (ace / ace-basic)
#   GR  128x64  (ace-gr / ace-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o ace src/ace.c
cp ace ace.bin
zcc +mc1000 $FLAGS -o ace-basic src/ace.c
cp ace-basic ace-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o ace-gr src/ace.c
cp ace-gr ace-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o ace-gr-basic src/ace.c
cp ace-gr-basic ace-gr-basic.bin
ls -lh ace.bin ace.cas ace.wav \
       ace-basic.bin ace-basic.cas ace-basic.wav \
       ace-gr.bin ace-gr.cas ace-gr.wav \
       ace-gr-basic.bin ace-gr-basic.cas ace-gr-basic.wav
