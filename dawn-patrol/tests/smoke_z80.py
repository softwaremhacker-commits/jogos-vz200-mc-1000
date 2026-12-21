#!/usr/bin/env python3
"""Smoke test do binario do Dawn Patrol num emulador Z80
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
Teclado: Q sobe, A desce, O/P esquerda/direita, M atira.
Joystick: direcoes voam, fogo atira.

Cenarios, cada um numa maquina fresca:
  1. titulo -> M comeca (teclado) pousado na base: Q decola,
     P voa para a direita e a camera rola, pouso suave, tiro
     destroi tanque plantado, tiro derruba predio plantado e
     liberta refens, pouso perto embarca refem, entrega na
     base pontua e reabastece, missao avanca.
  2. queda rapida no solo: batida, perde helicoptero e
     renasce na base.
  3. fogo do joystick comeca (modo joystick): cima decola,
     direita voa, fogo atira.
  4. ultimo helicoptero perdido: fim de jogo e volta ao
     titulo.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [dawn|dawn-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "dawn"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
GROUND_Y = 50 if GR else 166
HELI_H = 9 if GR else 14
GROUND_TOP = GROUND_Y - HELI_H     # heli_y pousado

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_heli_x", "_heli_y", "_heli_x16", "_heli_y16",
             "_vel_x", "_vel_y", "_on_ground", "_facing",
             "_cam_x", "_score", "_lives", "_mission", "_fuel",
             "_aboard", "_rescued", "_rescued_total",
             "_hostages_dead", "_crashed", "_tanks_shot",
             "_jets_shot", "_buildings_down",
             "_hostages_boarded", "_shots_fired", "_jet_in",
             "_jet_active", "_jet_x", "_jet_y", "_jet_dir",
             "_bld_x", "_bld_hp", "_host_state", "_host_x",
             "_tank_active", "_tank_x", "_invuln_frames",
             "_game_state", "_control_joystick_mode", "_ticks",
             "_msg_timer"):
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


def var_b(sim, name, idx=0):
    return sim.m.memory[symbols[name] + idx]


def poke_b(sim, name, value, idx=0):
    sim.m.memory[symbols[name] + idx] = value & 0xFF


def hold_keys(sim, keys, sec):
    """keys: lista de (linha, mascara) seguradas juntas"""
    for line, mask in keys:
        sim.pressed[line] |= mask
    sim.run(sec)
    for line, mask in keys:
        sim.pressed[line] &= ~mask


def clear_world(sim):
    """sem tanques/caca e sem spawn por um tempo"""
    for i in range(4):
        poke_b(sim, "_tank_active", 0, i)
    sim.poke("_jet_active", 0)
    sim.poke("_jet_in", 9000)
    sim.poke("_invuln_frames", 9000)


def place_heli(sim, x, y, on_ground=0):
    # poke duas vezes com uma pausa: o quadro em andamento pode
    # ter lido a entrada anterior e reaplicar velocidade/rumo
    for _ in range(2):
        sim.poke("_heli_x", x)
        sim.poke("_heli_y", y)
        sim.poke("_heli_x16", x << 4)
        sim.poke("_heli_y16", y << 4)
        sim.poke("_vel_x", 0)
        sim.poke("_vel_y", 0)
        sim.poke("_on_ground", on_ground)
        sim.poke("_facing", 1)
        sim.run(0.12)


# ---------- cenario 1: titulo, M comeca, voo e resgate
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
check("M comeca no modo teclado, pousado na base",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_game_state") == 1
      and sim.var("_lives") == 3 and sim.var("_mission") == 1
      and sim.var("_on_ground") == 1
      and sim.var("_heli_x") == 24
      and sim.var("_heli_y") == GROUND_TOP
      and sim.var("_fuel") == 1024,
      "vidas=%d missao=%d x=%d y=%d comb=%d" % (
      sim.var("_lives"), sim.var("_mission"), sim.var("_heli_x"),
      sim.var("_heli_y"), sim.var("_fuel")))
clear_world(sim)
hold_keys(sim, [(1, 0x04)], 0.5)    # Q sobe
check("Q decola (sai do solo)",
      sim.var("_on_ground") == 0
      and sim.var("_heli_y") < GROUND_TOP - 4,
      "y=%d solo=%d" % (sim.var("_heli_y"), GROUND_TOP))
x0 = sim.var("_heli_x")
hold_keys(sim, [(1, 0x04), (0, 0x04)], 2.0)   # Q + P
check("P voa para a direita e a camera rola",
      sim.var("_heli_x") > x0 + 40 and sim.var("_cam_x") > 0
      and sim.var("_facing") == 1 and sim.var("_crashed") == 0,
      "x %d -> %d camera=%d" % (x0, sim.var("_heli_x"),
      sim.var("_cam_x")))
x0 = sim.var("_heli_x")
hold_keys(sim, [(1, 0x04), (7, 0x02)], 1.8)   # Q + O
check("O voa para a esquerda (rumo inverte)",
      sim.var("_heli_x") < x0 and sim.var("_facing") == -1,
      "x %d -> %d rumo=%d" % (x0, sim.var("_heli_x"),
      sim.var("_facing")))
# pouso suave de baixa altura
clear_world(sim)
place_heli(sim, 120, GROUND_TOP - 6)
sim.poke("_facing", 1)
sim.run(1.0)
check("pouso suave nao bate",
      sim.var("_on_ground") == 1 and sim.var("_crashed") == 0
      and sim.var("_lives") == 3,
      "y=%d batidas=%d" % (sim.var("_heli_y"), sim.var("_crashed")))
# tiro destroi tanque plantado a frente
clear_world(sim)
place_heli(sim, 120, GROUND_TOP - 6)
poke_b(sim, "_tank_active", 1, 0)
sim.poke("_tank_x", 156, 0)
s0 = sim.var("_score")
hold_keys(sim, [(5, 0x02)], 0.6)   # M atira
sim.run(0.4)
check("tiro destroi o tanque (+50)",
      sim.var("_tanks_shot") >= 1 and sim.var("_score") >= s0 + 50
      and sim.var("_shots_fired") >= 1,
      "tanques=%d pontos %d -> %d tiros=%d" % (
      sim.var("_tanks_shot"), s0, sim.var("_score"),
      sim.var("_shots_fired")))
# tiro derruba predio plantado e liberta os refens
clear_world(sim)
place_heli(sim, 140, GROUND_TOP - (10 if GR else 16))
sim.poke("_bld_x", 180, 0)
poke_b(sim, "_bld_hp", 1, 0)
hold_keys(sim, [(1, 0x04), (5, 0x02)], 0.8)  # Q+M no predio
sim.run(0.4)
check("tiro derruba o predio e liberta refens",
      sim.var("_buildings_down") >= 1
      and var_b(sim, "_host_state", 0) == 1,
      "predios=%d refem0 estado=%d" % (
      sim.var("_buildings_down"), var_b(sim, "_host_state", 0)))
# pouso perto: refem corre e embarca
clear_world(sim)
hx = sim.var("_host_x", 0)
place_heli(sim, hx - 34, GROUND_TOP, on_ground=1)
sim.run(2.0)
check("refem corre para o helicoptero e embarca",
      sim.var("_aboard") >= 1 and sim.var("_hostages_boarded") >= 1
      and sim.var("_crashed") == 0,
      "a bordo=%d embarcados=%d" % (sim.var("_aboard"),
      sim.var("_hostages_boarded")))
# entrega na base: pontua e reabastece
clear_world(sim)
place_heli(sim, 24, GROUND_TOP, on_ground=1)
sim.poke("_fuel", 100)
s0 = sim.var("_score")
sim.run(1.2)
check("entrega na base pontua (+100) e reabastece",
      sim.var("_rescued") >= 1 and sim.var("_score") >= s0 + 100
      and sim.var("_fuel") > 100,
      "salvos=%d pontos %d -> %d comb=%d" % (
      sim.var("_rescued"), s0, sim.var("_score"), sim.var("_fuel")))
# completar os 12 fecha a missao e comeca outra
clear_world(sim)
sim.poke("_rescued", 11)
sim.poke("_aboard", 1)
place_heli(sim, 24, GROUND_TOP, on_ground=1)
sim.run(1.2)
check("salvar os 12 avanca a missao",
      sim.var("_mission") == 2 and sim.var("_rescued") == 0,
      "missao=%d salvos=%d" % (sim.var("_mission"),
      sim.var("_rescued")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
# cena do preview: voando sobre os escombros, refens, tanque
# e caca a frente
clear_world(sim)
sim.poke("_mission", 1)
sim.poke("_bld_x", 196, 0)
poke_b(sim, "_bld_hp", 0, 0)
for i in range(4):
    poke_b(sim, "_host_state", 1, i)
    sim.poke("_host_x", 228 + i * 6, i)
poke_b(sim, "_tank_active", 1, 1)
sim.poke("_tank_x", 262, 1)
place_heli(sim, 232, GROUND_TOP - (16 if GR else 52))
sim.poke("_invuln_frames", 0)
sim.poke("_msg_timer", 0)
sim.poke("_facing", 1)
sim.poke("_jet_active", 1)
sim.poke("_jet_x", 282)
sim.poke("_jet_y", 20 if GR else 40)
sim.poke("_jet_dir", -1)
save_png_best(sim, "preview-%s.png" % MODE, sec=0.25)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: queda rapida bate e renasce
sim2 = Sim()
sim2.run(1.2)
sim2.press(5, 0x02)
sim2.run(0.4)
clear_world(sim2)
sim2.poke("_invuln_frames", 0)
place_heli(sim2, 120, GROUND_TOP - 30)
sim2.poke("_vel_y", 60)
sim2.run(3.0)
check("queda rapida bate, perde helicoptero e renasce na base",
      sim2.var("_crashed") >= 1 and sim2.var("_lives") == 2
      and sim2.var("_on_ground") == 1
      and sim2.var("_heli_x") == 24,
      "batidas=%d vidas=%d x=%d" % (sim2.var("_crashed"),
      sim2.var("_lives"), sim2.var("_heli_x")))

# ---------- cenario 3: joystick
sim3 = Sim()
sim3.run(1.2)
sim3.press(1, 0x20)                 # fogo / tecla 9
sim3.run(0.4)
check("fogo comeca no modo joystick, pousado",
      sim3.var("_control_joystick_mode") == 1
      and sim3.var("_game_state") == 1
      and sim3.var("_lives") == 3
      and sim3.var("_on_ground") == 1)
clear_world(sim3)
hold_keys(sim3, [(1, 0x02)], 0.5)   # joystick cima
check("joystick cima decola",
      sim3.var("_on_ground") == 0
      and sim3.var("_heli_y") < GROUND_TOP - 4,
      "y=%d" % sim3.var("_heli_y"))
x0 = sim3.var("_heli_x")
hold_keys(sim3, [(1, 0x02 | 0x10)], 1.0)  # cima + direita
check("joystick direita voa para a direita",
      sim3.var("_heli_x") > x0 + 10,
      "x %d -> %d" % (x0, sim3.var("_heli_x")))
t0 = sim3.var("_shots_fired")
hold_keys(sim3, [(1, 0x02 | 0x20)], 0.5)  # cima + fogo
check("fogo do joystick atira",
      sim3.var("_shots_fired") > t0,
      "tiros %d -> %d" % (t0, sim3.var("_shots_fired")))
check("nao travou no joystick (halted=False)", not sim3.m.halted)

# ---------- cenario 4: fim de jogo volta ao titulo
sim4 = Sim()
sim4.run(1.2)
sim4.press(5, 0x02)
sim4.run(0.4)
clear_world(sim4)
sim4.poke("_invuln_frames", 0)
sim4.poke("_lives", 1)
place_heli(sim4, 120, GROUND_TOP - 30)
sim4.poke("_vel_y", 60)
sim4.run(3.2)
check("perder o ultimo helicoptero e fim de jogo",
      sim4.var("_lives") == 0 and sim4.var("_game_state") == 3,
      "vidas=%d estado=%d" % (sim4.var("_lives"),
      sim4.var("_game_state")))
sim4.press(5, 0x02)                 # M volta (a tela arma ao
sim4.press(5, 0x02)                 # soltar; segundo toque vale)
sim4.run(0.4)
check("fogo no fim de jogo volta ao titulo",
      sim4.var("_game_state") == 0, str(sim4.var("_game_state")))

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
