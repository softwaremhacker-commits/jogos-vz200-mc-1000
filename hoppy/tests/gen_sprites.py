#!/usr/bin/env python3
"""Gera os sprites 2bpp (pares mascara,dados) do Hoppy MC-1000
a partir dos mapas de caracteres originais abaixo.

Cores CG6 CSS=0: G=verde(0) Y=amarelo(1) B=azul(2) R=vermelho(3),
'.' = transparente. Desenhos proprios, feitos para este porte.
"""
MAPS = {
    "spr_frog": [
        ".R....R.",
        ".GG..GG.",
        "..GGGG..",
        ".GGGGGG.",
        "GGYGGYGG",
        "GGGGGGGG",
        ".GG..GG.",
        "GG....GG",
    ],
    "spr_frog_hop": [
        ".R....R.",
        ".GG..GG.",
        "..GGGG..",
        "..GGGG..",
        "..GYYG..",
        "..GGGG..",
        ".G....G.",
        "G......G",
    ],
}
COL = {"G": 0, "Y": 1, "B": 2, "R": 3}

for name, rows in MAPS.items():
    out = []
    for row in rows:
        for bx in range(2):
            mask = data = 0
            for px in range(4):
                ch = row[bx * 4 + px]
                if ch != ".":
                    mask |= 3 << (6 - px * 2)
                    data |= COL[ch] << (6 - px * 2)
            out += [mask, data]
    print("static const unsigned char %s[] = {" % name)
    for i in range(0, len(out), 8):
        print("    " + ",".join("0x%02X" % b for b in out[i:i + 8]) + ",")
    print("};")
