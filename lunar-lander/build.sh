#!/bin/sh
# Recompila o Lunar Lander MC-1000 nas duas versoes de video:
#   CG6 128x192 (lunar / lunar-basic)
#   GR  128x64  (lunar-gr / lunar-gr-basic, -DGR_MODE)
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
zcc +mc1000 -subtype=gaming $FLAGS -o lunar src/lunar.c
cp lunar lunar.bin
zcc +mc1000 $FLAGS -o lunar-basic src/lunar.c
cp lunar-basic lunar-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $FLAGS -o lunar-gr src/lunar.c
cp lunar-gr lunar-gr.bin
zcc +mc1000 -DGR_MODE $FLAGS -o lunar-gr-basic src/lunar.c
cp lunar-gr-basic lunar-gr-basic.bin
ls -lh lunar.bin lunar.cas lunar.wav \
       lunar-basic.bin lunar-basic.cas lunar-basic.wav \
       lunar-gr.bin lunar-gr.cas lunar-gr.wav \
       lunar-gr-basic.bin lunar-gr-basic.cas lunar-gr-basic.wav
