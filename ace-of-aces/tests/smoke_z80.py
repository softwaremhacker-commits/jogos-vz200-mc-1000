#!/usr/bin/env python3
"""Smoke test do binario do Ace of Aces num emulador Z80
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
  1. titulo -> M comeca (teclado): Q sobe, A desce, P voa
     para a direita acelerando, O vira para a esquerda,
     tiro abate inimigo plantado (+100, 3o abate sobe a
     onda com +50).
  2. tiro inimigo plantado acerta o jogador: perde aviao.
  3. mergulho plantado ate o solo: batida, perde aviao.
  4. fogo do joystick comeca (modo joystick): direita
     acelera, esquerda vira, cima sobe, fogo atira.
  5. ultimo aviao perdido: fim de jogo e volta ao titulo.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [ace|ace-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "ace"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
GROUND_Y = 54 if GR else 170
PLANE_H = 8 if GR else 11
FLOOR_Y = GROUND_Y - PLANE_H
START_Y = 30 if GR else 96
MID_Y = 28 if GR else 88

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_player_x", "_player_y", "_player_x16",
             "_player_y16", "_player_vy", "_facing", "_boost",
             "_enemy_x", "_enemy_y", "_enemy_x16", "_enemy_y16",
             "_enemy_facing", "_enemy_active", "_enemy_respawn",
             "_enemy_fire_cool", "_score", "_lives", "_wave",
             "_kills", "_shots_fired", "_player_downs",
             "_ebul_active", "_ebul_x", "_ebul_y", "_ebul_vx",
             "_bul_active", "_bul_x", "_bul_y", "_bul_vx",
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


def calm_world(sim):
    """inimigo nao atira nem colide durante o teste"""
    sim.poke("_enemy_fire_cool", 9000)
    sim.poke("_invuln_frames", 9000)
    for i in range(3):
        sim.poke("_ebul_active", 0, i)


def plant(sim, px, py, ex, ey):
    sim.poke("_player_x16", px << 4)
    sim.poke("_player_y16", py << 4)
    sim.poke("_player_x", px)
    sim.poke("_player_y", py)
    sim.poke("_player_vy", 0)
    sim.poke("_facing", 1)
    sim.poke("_enemy_active", 1)
    sim.poke("_enemy_x16", ex << 4)
    sim.poke("_enemy_y16", ey << 4)
    sim.poke("_enemy_x", ex)
    sim.poke("_enemy_y", ey)
    sim.poke("_enemy_facing", -1)


# ---------- cenario 1: titulo, M comeca, voo e abate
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
check("titulo desenhado (ceu azul + solo verde + vermelho)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > SCREEN_H * 4
      and sim.colors()[3] > 50, str(sim.colors()))
check("estado titulo", sim.var("_game_state") == 0,
      str(sim.var("_game_state")))
save_png_best(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado, voando com inimigo ativo",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_game_state") == 1
      and sim.var("_lives") == 3 and sim.var("_wave") == 1
      and sim.var("_enemy_active") == 1
      and sim.var("_facing") == 1,
      "vidas=%d onda=%d y=%d" % (sim.var("_lives"),
      sim.var("_wave"), sim.var("_player_y")))
calm_world(sim)
plant(sim, 30, MID_Y, 100, MID_Y)
y0 = sim.var("_player_y")
sim.hold(1, 0x04, 0.4)              # Q sobe
check("Q sobe", sim.var("_player_y") < y0 - 5,
      "y %d -> %d" % (y0, sim.var("_player_y")))
y0 = sim.var("_player_y")
sim.hold(1, 0x01, 0.6)              # A desce
check("A desce", sim.var("_player_y") > y0 + 5,
      "y %d -> %d" % (y0, sim.var("_player_y")))
calm_world(sim)
plant(sim, 30, MID_Y, 100, MID_Y)
x0 = sim.var("_player_x")
sim.hold(0, 0x04, 0.4)              # P direita acelera
check("P voa para a direita acelerando",
      sim.var("_facing") == 1 and sim.var("_boost") == 1
      and sim.var("_player_x") > x0 + 8,
      "x %d -> %d boost=%d" % (x0, sim.var("_player_x"),
      sim.var("_boost")))
x0 = sim.var("_player_x")
sim.hold(7, 0x02, 0.4)              # O vira para a esquerda
check("O vira e voa para a esquerda",
      sim.var("_facing") == -1 and sim.var("_player_x") < x0 - 5,
      "x %d -> %d facing=%d" % (x0, sim.var("_player_x"),
      sim.var("_facing")))
# tiro abate inimigo plantado a frente (3o abate: onda sobe)
calm_world(sim)
plant(sim, 24, MID_Y, 66, MID_Y)
sim.run(0.15)               # limpa entrada residual do O
calm_world(sim)
plant(sim, 24, MID_Y, 66, MID_Y)
sim.poke("_kills", 2)
s0 = sim.var("_score")
sim.hold(5, 0x02, 0.6)              # M atira
sim.run(0.4)
check("tiro abate o inimigo (+100) e sobe a onda (+50)",
      sim.var("_kills") == 3 and sim.var("_wave") == 2
      and sim.var("_score") >= s0 + 150
      and sim.var("_shots_fired") >= 1,
      "abates=%d onda=%d pontos %d -> %d tiros=%d px=%d py=%d ex=%d ey=%d ea=%d" % (
      sim.var("_kills"), sim.var("_wave"), s0,
      sim.var("_score"), sim.var("_shots_fired"),
      sim.var("_player_x"), sim.var("_player_y"),
      sim.var("_enemy_x"), sim.var("_enemy_y"),
      sim.var("_enemy_active")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
# cena do preview: maquina fresca, duelo frente a frente
# (plantar teleportando na maquina do cenario 1 deixaria
# fantasma se a poke caisse no meio do quadro)
simp = Sim()
simp.run(1.2)
simp.press(5, 0x02)
simp.run(0.4)
calm_world(simp)
plant(simp, 18, START_Y, 92, START_Y + (8 if GR else 18))
simp.poke("_bul_active", 1, 0)
simp.poke("_bul_x", 44, 0)
simp.poke("_bul_y", START_Y - (8 if GR else 12), 0)
simp.poke("_bul_vx", 6, 0)
simp.poke("_ebul_active", 1, 0)
simp.poke("_ebul_x", 76, 0)
simp.poke("_ebul_y", START_Y + (8 if GR else 18) + (PLANE_H >> 1), 0)
simp.poke("_ebul_vx", -6, 0)
simp.poke("_invuln_frames", 0)
simp.run(0.25)              # assenta a cena do preview
save_png_best(simp, "preview-%s.png" % MODE, sec=0.15)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: tiro inimigo acerta o jogador
sim2 = Sim()
sim2.run(1.2)
sim2.press(5, 0x02)
sim2.run(0.4)
plant(sim2, 60, MID_Y, 100, MID_Y)
sim2.poke("_enemy_fire_cool", 9000)
sim2.poke("_invuln_frames", 0)
sim2.poke("_ebul_active", 1, 0)
sim2.poke("_ebul_x", 44, 0)
sim2.poke("_ebul_y", MID_Y + (PLANE_H >> 1), 0)
sim2.poke("_ebul_vx", 6, 0)
sim2.run(3.5)
check("ser atingido derruba o aviao e renasce",
      sim2.var("_player_downs") == 1 and sim2.var("_lives") == 2
      and sim2.var("_game_state") == 1,
      "quedas=%d vidas=%d estado=%d" % (sim2.var("_player_downs"),
      sim2.var("_lives"), sim2.var("_game_state")))

# ---------- cenario 3: mergulho ate o solo bate
sim3 = Sim()
sim3.run(1.2)
sim3.press(5, 0x02)
sim3.run(0.4)
calm_world(sim3)
plant(sim3, 40, FLOOR_Y - 3, 100, MID_Y)
sim3.hold(1, 0x01, 0.4)             # A: desce ate o solo
sim3.run(3.2)
check("bater no solo perde o aviao",
      sim3.var("_player_downs") == 1 and sim3.var("_lives") == 2,
      "quedas=%d vidas=%d" % (sim3.var("_player_downs"),
                              sim3.var("_lives")))

# ---------- cenario 4: joystick
sim4 = Sim()
sim4.run(1.2)
sim4.press(1, 0x20)                 # fogo / tecla 9
sim4.run(0.4)
check("fogo comeca no modo joystick",
      sim4.var("_control_joystick_mode") == 1
      and sim4.var("_game_state") == 1
      and sim4.var("_lives") == 3)
calm_world(sim4)
plant(sim4, 40, MID_Y, 100, MID_Y)
sim4.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita acelera",
      sim4.var("_facing") == 1 and sim4.var("_boost") == 1,
      "facing=%d boost=%d" % (sim4.var("_facing"),
                              sim4.var("_boost")))
sim4.hold(1, 0x08, 0.3)             # joystick esquerda vira
check("joystick esquerda vira",
      sim4.var("_facing") == -1, str(sim4.var("_facing")))
y0 = sim4.var("_player_y")
sim4.hold(1, 0x02, 0.4)             # joystick cima sobe
check("joystick cima sobe",
      sim4.var("_player_y") < y0 - 5,
      "y %d -> %d" % (y0, sim4.var("_player_y")))
calm_world(sim4)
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
calm_world(sim5)
sim5.poke("_lives", 1)
plant(sim5, 40, FLOOR_Y - 3, 100, MID_Y)
sim5.hold(1, 0x01, 0.4)
sim5.run(3.2)
check("perder o ultimo aviao e fim de jogo",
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
