#!/bin/sh
# Recompila o Ghost Hunter MC-1000 nas duas versoes de video:
#   CG6 (128x192, 6 KiB de VRAM): ghost / ghost-basic
#   GR  (128x64,  2 KiB de VRAM): ghost-gr / ghost-gr-basic
# Cada uma em versao TLOAD (modo de jogo, -subtype=gaming) e
# versao BASIC (LOAD+RUN). Usa o z88dk local do projeto do
# Freeway se existir (layout de pastas do Marcelo), senao o
# zcc do PATH.
set -e
cd "$(dirname "$0")"
if [ -x ../../../../projects/freeway-mc1000/tools/z88dk/bin/zcc ]; then
    Z88DK_HOME="$PWD/../../../../projects/freeway-mc1000/tools/z88dk"
    PATH="$Z88DK_HOME/bin:$PATH"
    ZCCCFG="$Z88DK_HOME/lib/config"
    export Z88DK_HOME PATH ZCCCFG
fi
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost src/ghost.c
cp ghost ghost.bin
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-basic src/ghost.c
cp ghost-basic ghost-basic.bin
zcc +mc1000 -subtype=gaming -create-app -m -O3 -DGR_MODE -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-gr src/ghost.c
cp ghost-gr ghost-gr.bin
zcc +mc1000 -create-app -m -O3 -DGR_MODE -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-gr-basic src/ghost.c
cp ghost-gr-basic ghost-gr-basic.bin
ls -lh ghost.bin ghost.cas ghost.wav \
       ghost-basic.bin ghost-basic.cas ghost-basic.wav \
       ghost-gr.bin ghost-gr.cas ghost-gr.wav \
       ghost-gr-basic.bin ghost-gr-basic.cas ghost-gr-basic.wav
