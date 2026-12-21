#!/bin/sh
# Recompila o Asteroid Field MC-1000 nas duas versoes de video:
#   CG6 128x192 (field / field-basic)
#   GR  128x64  (field-gr / field-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o field src/field.c
cp field field.bin
zcc +mc1000 $FLAGS -o field-basic src/field.c
cp field-basic field-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o field-gr src/field.c
cp field-gr field-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o field-gr-basic src/field.c
cp field-gr-basic field-gr-basic.bin
ls -lh field.bin field.cas field.wav \
       field-basic.bin field-basic.cas field-basic.wav \
       field-gr.bin field-gr.cas field-gr.wav \
       field-gr-basic.bin field-gr-basic.cas field-gr-basic.wav
