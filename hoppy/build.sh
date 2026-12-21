#!/bin/sh
# Recompila o Hoppy MC-1000 nas duas versoes de video:
#   CG6 (128x192): hoppy (TLOAD) e hoppy-basic (LOAD+RUN)
#   GR  (64x64)  : hoppy-gr (TLOAD) e hoppy-gr-basic (LOAD+RUN)
# Usa o z88dk local do projeto do Freeway se existir, senao o do PATH.
set -e
cd "$(dirname "$0")"
for cand in \
    ../../../../projects/freeway-mc1000/tools/z88dk \
    ../freeway-mc1000/tools/z88dk \
    "$HOME/workspace/projects/freeway-mc1000/tools/z88dk"
do
    if [ -x "$cand/bin/zcc" ]; then
        Z88DK_HOME="$(cd "$cand" && pwd)"
        PATH="$Z88DK_HOME/bin:$PATH"
        ZCCCFG="$Z88DK_HOME/lib/config"
        export Z88DK_HOME PATH ZCCCFG
        break
    fi
done
COMMON="-create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast"
zcc +mc1000 -subtype=gaming $COMMON -o hoppy src/hoppy.c
cp hoppy hoppy.bin
zcc +mc1000 $COMMON -o hoppy-basic src/hoppy.c
cp hoppy-basic hoppy-basic.bin
zcc +mc1000 -subtype=gaming -DGR_MODE $COMMON -o hoppy-gr src/hoppy.c
cp hoppy-gr hoppy-gr.bin
zcc +mc1000 -DGR_MODE $COMMON -o hoppy-gr-basic src/hoppy.c
cp hoppy-gr-basic hoppy-gr-basic.bin
ls -lh hoppy.bin hoppy.cas hoppy.wav \
       hoppy-basic.bin hoppy-basic.cas hoppy-basic.wav \
       hoppy-gr.bin hoppy-gr.cas hoppy-gr.wav \
       hoppy-gr-basic.bin hoppy-gr-basic.cas hoppy-gr-basic.wav
