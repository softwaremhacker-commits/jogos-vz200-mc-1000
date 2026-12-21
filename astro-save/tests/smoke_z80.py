#!/usr/bin/env python3
"""Smoke test do binario do Astro Save num emulador Z80
generico (sem BIOS): carrega em 0x0100, entra em 0x0200
(modo gaming/TLOAD do z88dk), simula AY-3-8910 e porta 0x80,
dispara a IRQ de 368 Hz e confere a VRAM CG6 128x192 ou
GR 128x64. Variaveis lidas pelos enderecos do .map (-m).

A simulacao do AY impoe a direcao do reg7, comecando com
reg7=0xFF (errada de proposito): o latch de linha (reg14) so
vale com IOA saida e a matriz (reg15) so le com IOB entrada.

Matriz (bits ativos em 0):
  Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
             1/joy-dir=10 9/fogo=20
  Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
  Y4 (0xEF): espaco=08

Cenarios, cada um numa maquina fresca:
  1. titulo -> M comeca (teclado): combustivel cai,
     Q/A/O/P voam, tiro destroi asteroides grande e
     pequeno plantados mas nao a capsula, galao enche,
     astronauta e capsula pontuam, cota cumprida avanca
     o nivel com bonus.
  2. asteroide plantado na nave: batida, perde nave e
     renasce.
  3. combustivel zerado: perde nave.
  4. fogo do joystick comeca (modo joystick): direita,
     cima, baixo e fogo.
  5. ultima nave perdida: fim de jogo e volta ao titulo.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [astro|astro-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "astro"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
SHIP_Y0 = 26 if GR else 84

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_ship_x", "_ship_y", "_ship_x16", "_ship_y16",
             "_score", "_lives", "_level", "_level_dist",
             "_fuel", "_crashed", "_big_shot", "_rocks_shot",
             "_fuel_taken", "_rescues", "_capsules",
             "_rescues_level", "_quota", "_shots_fired",
             "_spawn_in", "_ent_type", "_ent_x", "_ent_y",
             "_ent_x16", "_ent_base_y", "_ent_vx", "_ent_fired",
             "_bul_active", "_ebul_active", "_ebul_cool",
             "_invuln_frames", "_game_state",
             "_control_joystick_mode", "_ticks"):
    if name not in symbols:
        print("SMOKE TEST: FALHOU (sem simbolo", name,
              "no .map; rode ./build.sh)")
        sys.exit(1)


class Sim:
    def __init__(self):
        self.m = z80.Z80Machine()
        self.m.set_memory_block(0x0100, open(BIN, "rb").read())
        self.m.set_memory_block(0x0038,
                                bytes([0xC3, 0x3B, 0x00, 0xED, 0x4D]))
        self.m.pc = 0x0200
        self.m.sp = 0x3FFF
        self.ay_reg = 0
        self.ay_regs = [0] * 16
        self.ay_regs[7] = 0xFF      # direcao errada de proposito
        self.keylatch = 0xFF
        self.video_mode = None
        self.pressed = {line: 0 for line in range(8)}
        self.reg7_writes = 0
        self.latches_seen = set()
        self.direction_violations = 0
        self.m.set_output_callback(self.on_output)
        self.m.set_input_callback(self.on_input)

    def on_output(self, port, value):
        port &= 0xFF
        if port == 0x80:
            self.video_mode = value
        elif port == 0x20:
            self.ay_reg = value & 0x0F
        elif port == 0x60:
            reg = self.ay_reg
            if reg == 7:
                self.reg7_writes += 1
            if reg == 14:
                if self.ay_regs[7] & 0x40:
                    self.keylatch = value
                    self.latches_seen.add(value)
                else:
                    self.direction_violations += 1
            self.ay_regs[reg] = value

    def on_input(self, port):
        port &= 0xFF
        if port == 0x40:
            if self.ay_reg == 15:
                if self.ay_regs[7] & 0x80:
                    self.direction_violations += 1
                    return self.ay_regs[15]
                data = 0xFF
                for line, mask in self.pressed.items():
                    if not (self.keylatch >> line) & 1:
                        data &= ~mask
                return data & 0xFF
            return self.ay_regs[self.ay_reg]
        return 0xFF

    def run(self, sec):
        for _ in range(int(sec * 368)):
            self.m.ticks_to_stop = 3579545 // 368
            self.m.run()
            self.m.on_handle_active_int()

    def press(self, line, mask, sec=0.3):
        self.pressed[line] = mask
        self.run(sec)
        self.pressed[line] = 0
        self.run(0.3)

    def hold(self, line, mask, sec):
        self.pressed[line] = mask
        self.run(sec)
        self.pressed[line] = 0

    def var(self, name, idx=0):
        addr = symbols[name] + idx * 2
        value = self.m.memory[addr] | (self.m.memory[addr + 1] << 8)
        return value - 0x10000 if value & 0x8000 else value

    def poke(self, name, value, idx=0):
        addr = symbols[name] + idx * 2
        self.m.memory[addr] = value & 0xFF
        self.m.memory[addr + 1] = (value >> 8) & 0xFF

    def colors(self):
        counts = [0, 0, 0, 0]
        for i in range(0x8000, 0x8000 + SCREEN_H * 32):
            b = self.m.memory[i]
            for shift in (6, 4, 2, 0):
                counts[(b >> shift) & 3] += 1
        return counts

    def pixel(self, x, y):
        b = self.m.memory[0x8000 + y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


def save_png_best(sim, png, sec=0.4):
    # captura o quadro com mais vermelho (objetos desenhados,
    # nao o meio do apagar/redesenhar)
    best = None
    best_red = -1
    for _ in range(int(sec / 0.003)):
        sim.run(0.003)
        red = sim.colors()[3]
        if red > best_red:
            best_red = red
            best = bytes(sim.m.memory[0x8000:
                                      0x8000 + SCREEN_H * 32])
    sim.m.memory[0x8000:0x8000 + SCREEN_H * 32] = best
    save_png(sim, png)


def save_png(sim, png):
    palette = [(0, 200, 0), (240, 220, 0), (0, 60, 220),
               (220, 30, 30)]
    from PIL import Image
    img = Image.new("RGB", (128, SCREEN_H))
    img.putdata([palette[sim.pixel(x, y)]
                 for y in range(SCREEN_H) for x in range(128)])
    # 512x768 nos dois modos: no GR os pixels ficam altos,
    # como na tela de verdade (64 linhas esticadas)
    img = img.resize((512, 768), Image.NEAREST)
    img.save(png)


checks = []


def check(name, ok, detail=""):
    checks.append(ok)
    print(("OK  " if ok else "FALHA"), name, detail)


def clear_world(sim):
    """sem entidades/plasma e sem spawn por um tempo"""
    for i in range(8):
        sim.poke("_ent_type", 0, i)
    for i in range(4):
        sim.poke("_ebul_active", 0, i)
        sim.poke("_bul_active", 0, i)
    sim.poke("_spawn_in", 9000)


def plant(sim, idx, typ, x, y, vx=-16):
    sim.poke("_ent_type", typ, idx)
    sim.poke("_ent_x", x, idx)
    sim.poke("_ent_x16", x << 4, idx)
    sim.poke("_ent_y", y, idx)
    sim.poke("_ent_base_y", y, idx)
    sim.poke("_ent_vx", vx, idx)
    sim.poke("_ent_fired", 0, idx)


def center_ship(sim):
    sim.poke("_ship_x16", 20 << 4)
    sim.poke("_ship_y16", SHIP_Y0 << 4)
    sim.poke("_invuln_frames", 0)


# ---------- cenario 1: titulo, M comeca, voo, tiros, coletas
sim = Sim()
sim.run(1.2)
check("video %s (porta 0x80=0x%02x)" % (MODE.upper(), VIDEO_VAL),
      sim.video_mode == VIDEO_VAL,
      hex(sim.video_mode or 0))
check("reg7 configurado no titulo (IOA saida, IOB entrada)",
      (sim.ay_regs[7] & 0xC0) == 0x40, hex(sim.ay_regs[7]))
check("sem violacao de direcao do AY",
      sim.direction_violations == 0, str(sim.direction_violations))
check("linhas varridas Y0/Y1/Y4/Y5/Y7",
      {0xFE, 0xFD, 0xEF, 0xDF, 0x7F} <= sim.latches_seen,
      str(sorted(hex(x) for x in sim.latches_seen)))
mem = sim.m.memory
check("modo de jogo: variaveis 0x0100 inicializadas",
      mem[0x103] == 0xFF and mem[0x104] == 0x01 and mem[0x106] == 0x00
      and mem[0x11B] == 0xFF and mem[0x120] == 0xC9
      and mem[0x125] == 0xFF and mem[0x130] == 0xC9
      and mem[0x163] == 0x00 and mem[0x164] == 0x80
      and mem[0x165] == 0x00 and mem[0x166] == 0x82)
check("vetor IM1 aponta para a IRQ propria",
      mem[0x38] == 0xC3 and (mem[0x39] | (mem[0x3A] << 8)) != 0x003B,
      hex(mem[0x39] | (mem[0x3A] << 8)))
check("titulo desenhado (espaco azul + verde + vermelho)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > 200
      and sim.colors()[3] > 50, str(sim.colors()))
check("estado titulo", sim.var("_game_state") == 0,
      str(sim.var("_game_state")))
save_png_best(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_game_state") == 1
      and sim.var("_lives") == 3 and sim.var("_level") == 1
      and sim.var("_fuel") > 90,
      "vidas=%d nivel=%d comb=%d" % (sim.var("_lives"),
      sim.var("_level"), sim.var("_fuel")))
clear_world(sim)
center_ship(sim)
s0 = sim.var("_score")
f0 = sim.var("_fuel")
sim.run(1.5)
check("combustivel cai sem parar",
      sim.var("_fuel") < f0,
      "pontos %d -> %d comb %d -> %d" % (s0, sim.var("_score"),
      f0, sim.var("_fuel")))
clear_world(sim)
center_ship(sim)
sim.run(0.2)
y0 = sim.var("_ship_y")
sim.hold(1, 0x04, 0.4)              # Q sobe
check("Q sobe", sim.var("_ship_y") < y0 - 5,
      "y %d -> %d" % (y0, sim.var("_ship_y")))
y0 = sim.var("_ship_y")
sim.hold(1, 0x01, 0.4)              # A desce
check("A desce", sim.var("_ship_y") > y0 + 5,
      "y %d -> %d" % (y0, sim.var("_ship_y")))
clear_world(sim)
center_ship(sim)
sim.run(0.2)
x0 = sim.var("_ship_x")
sim.hold(0, 0x04, 0.4)              # P direita
check("P vai para a direita", sim.var("_ship_x") > x0 + 5,
      "x %d -> %d" % (x0, sim.var("_ship_x")))
x0 = sim.var("_ship_x")
sim.hold(7, 0x02, 0.4)              # O esquerda
check("O vai para a esquerda", sim.var("_ship_x") < x0 - 5,
      "x %d -> %d" % (x0, sim.var("_ship_x")))
# tiro destroi asteroide grande plantado a frente
clear_world(sim)
center_ship(sim)
sim.run(0.2)
plant(sim, 0, 1, 72, sim.var("_ship_y"))
s0 = sim.var("_score")
sim.hold(5, 0x02, 0.7)              # M atira
sim.run(0.3)
check("tiro destroi o asteroide grande (+100)",
      sim.var("_big_shot") >= 1 and sim.var("_score") >= s0 + 100
      and sim.var("_shots_fired") >= 1,
      "grandes=%d pontos %d -> %d tiros=%d" % (
      sim.var("_big_shot"), s0, sim.var("_score"),
      sim.var("_shots_fired")))
# tiro destroi asteroide plantado
clear_world(sim)
center_ship(sim)
sim.run(0.2)
plant(sim, 0, 2, 72, sim.var("_ship_y"))
s0 = sim.var("_score")
sim.hold(5, 0x02, 0.7)
sim.run(0.3)
check("tiro destroi o asteroide (+50)",
      sim.var("_rocks_shot") >= 1 and sim.var("_score") >= s0 + 50,
      "asteroides=%d pontos %d -> %d" % (
      sim.var("_rocks_shot"), s0, sim.var("_score")))
# pegar combustivel
clear_world(sim)
center_ship(sim)
sim.poke("_fuel", 50)
sim.run(0.2)
plant(sim, 0, 3, sim.var("_ship_x") + 2, sim.var("_ship_y"))
sim.run(0.4)
check("pegar o galao enche o combustivel (+30)",
      sim.var("_fuel_taken") >= 1 and sim.var("_fuel") >= 78,
      "galoes=%d comb=%d" % (sim.var("_fuel_taken"),
      sim.var("_fuel")))
# resgatar astronauta
clear_world(sim)
center_ship(sim)
sim.run(0.2)
plant(sim, 0, 4, sim.var("_ship_x") + 2, sim.var("_ship_y"))
s0 = sim.var("_score")
sim.run(0.4)
check("resgatar o astronauta (+200)",
      sim.var("_rescues") >= 1 and sim.var("_score") >= s0 + 200,
      "resgates=%d pontos %d -> %d" % (sim.var("_rescues"),
      s0, sim.var("_score")))
# capsula recolhida pontua +150 e conta na cota
clear_world(sim)
center_ship(sim)
sim.run(0.2)
plant(sim, 0, 5, sim.var("_ship_x") + 2, sim.var("_ship_y"))
s0 = sim.var("_score")
rl0 = sim.var("_rescues_level")
sim.run(0.4)
check("recolher a capsula (+150, conta na cota)",
      sim.var("_capsules") >= 1 and sim.var("_score") >= s0 + 150
      and sim.var("_rescues_level") == rl0 + 1,
      "capsulas=%d pontos %d -> %d cota %d/%d" % (
      sim.var("_capsules"), s0, sim.var("_score"),
      sim.var("_rescues_level"), sim.var("_quota")))
# tiro nao atinge a capsula
clear_world(sim)
center_ship(sim)
sim.run(0.2)
plant(sim, 0, 5, 100, sim.var("_ship_y"), vx=0)
c0 = sim.var("_capsules")
sim.hold(5, 0x02, 0.7)              # M atira atraves dela
sim.run(0.2)
check("tiro nao destroi a capsula",
      sim.var("_ent_type", 0) == 5 and sim.var("_capsules") == c0,
      "tipo=%d capsulas=%d" % (sim.var("_ent_type", 0),
      sim.var("_capsules")))
# cumprir a cota avanca o nivel com bonus
clear_world(sim)
center_ship(sim)
sim.poke("_level", 1)
sim.poke("_quota", 3)
sim.poke("_rescues_level", 2)
sim.run(0.2)
plant(sim, 0, 4, sim.var("_ship_x") + 2, sim.var("_ship_y"))
s0 = sim.var("_score")
sim.run(0.5)
check("cumprir a cota avanca o nivel com bonus",
      sim.var("_level") == 2 and sim.var("_quota") == 4
      and sim.var("_rescues_level") == 0
      and sim.var("_score") >= s0 + 200 + 300,
      "nivel=%d cota=%d pontos %d -> %d" % (sim.var("_level"),
      sim.var("_quota"), s0, sim.var("_score")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
# cena do preview: resgate com asteroides, galao, astronauta e capsula
clear_world(sim)
center_ship(sim)
sim.poke("_fuel", 72)
sim.run(0.2)
plant(sim, 0, 1, 82, SHIP_Y0 - (10 if GR else 34), vx=-6)
plant(sim, 1, 2, 104, SHIP_Y0 + (8 if GR else 30), vx=-6)
plant(sim, 2, 3, 58, SHIP_Y0 + (9 if GR else 42), vx=-6)
plant(sim, 3, 4, 44, SHIP_Y0 - (12 if GR else 48), vx=-6)
plant(sim, 4, 5, 66, SHIP_Y0 - (13 if GR else 58), vx=-6)
sim.hold(5, 0x02, 0.15)             # um tiro na cena
save_png_best(sim, "preview-%s.png" % MODE, sec=0.25)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: bater no asteroide perde nave e renasce
sim2 = Sim()
sim2.run(1.2)
sim2.press(5, 0x02)
sim2.run(0.4)
clear_world(sim2)
center_ship(sim2)
sim2.run(0.2)
plant(sim2, 0, 1, sim2.var("_ship_x") + 2, sim2.var("_ship_y"))
sim2.run(3.2)
check("bater no asteroide perde nave e renasce invulneravel",
      sim2.var("_crashed") >= 1 and sim2.var("_lives") == 2
      and sim2.var("_game_state") == 1,
      "batidas=%d vidas=%d estado=%d" % (sim2.var("_crashed"),
      sim2.var("_lives"), sim2.var("_game_state")))

# ---------- cenario 3: sem combustivel perde nave
sim3 = Sim()
sim3.run(1.2)
sim3.press(5, 0x02)
sim3.run(0.4)
clear_world(sim3)
center_ship(sim3)
sim3.poke("_fuel", 1)
sim3.run(2.0)
check("ficar sem combustivel perde nave",
      sim3.var("_crashed") >= 1 and sim3.var("_lives") == 2,
      "batidas=%d vidas=%d comb=%d" % (sim3.var("_crashed"),
      sim3.var("_lives"), sim3.var("_fuel")))

# ---------- cenario 4: joystick
sim4 = Sim()
sim4.run(1.2)
sim4.press(1, 0x20)                 # fogo / tecla 9
sim4.run(0.4)
check("fogo comeca no modo joystick",
      sim4.var("_control_joystick_mode") == 1
      and sim4.var("_game_state") == 1
      and sim4.var("_lives") == 3)
clear_world(sim4)
center_ship(sim4)
sim4.run(0.2)
x0 = sim4.var("_ship_x")
sim4.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita move a nave",
      sim4.var("_ship_x") > x0 + 5,
      "x %d -> %d" % (x0, sim4.var("_ship_x")))
y0 = sim4.var("_ship_y")
sim4.hold(1, 0x02, 0.4)             # joystick cima
check("joystick cima sobe", sim4.var("_ship_y") < y0 - 5,
      "y %d -> %d" % (y0, sim4.var("_ship_y")))
y0 = sim4.var("_ship_y")
sim4.hold(1, 0x04, 0.4)             # joystick baixo
check("joystick baixo desce", sim4.var("_ship_y") > y0 + 5,
      "y %d -> %d" % (y0, sim4.var("_ship_y")))
clear_world(sim4)
t0 = sim4.var("_shots_fired")
sim4.hold(1, 0x20, 0.5)             # fogo atira
check("fogo do joystick atira",
      sim4.var("_shots_fired") > t0,
      "tiros %d -> %d" % (t0, sim4.var("_shots_fired")))
check("nao travou no joystick (halted=False)", not sim4.m.halted)

# ---------- cenario 5: fim de jogo volta ao titulo
sim5 = Sim()
sim5.run(1.2)
sim5.press(5, 0x02)
sim5.run(0.4)
clear_world(sim5)
center_ship(sim5)
sim5.poke("_lives", 1)
sim5.run(0.2)
plant(sim5, 0, 2, sim5.var("_ship_x") + 2, sim5.var("_ship_y"))
sim5.run(3.4)
check("perder a ultima nave e fim de jogo",
      sim5.var("_lives") == 0 and sim5.var("_game_state") == 3,
      "vidas=%d estado=%d" % (sim5.var("_lives"),
      sim5.var("_game_state")))
sim5.press(5, 0x02)                 # M volta
sim5.run(0.4)
check("fogo no fim de jogo volta ao titulo",
      sim5.var("_game_state") == 0, str(sim5.var("_game_state")))

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
