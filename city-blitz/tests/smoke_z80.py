#!/usr/bin/env python3
"""Smoke test do binario do City Blitz num emulador Z80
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
  1. titulo -> M comeca (teclado): aviao voa e gasta
     combustivel, P acelera, O reduz, M solta bomba que
     destroi andares, pista de 4 colunas planas e detectada
     e o aviao pousa, avancando de cidade com bonus.
  2. aviao plantado na altura dos predios: batida e perde
     um aviao, voltando para nova tentativa.
  3. fogo do joystick comeca (modo joystick): direita
     acelera e fogo solta a bomba.
  4. combustivel acabando na ultima vida: fim de jogo e
     volta ao titulo.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [city|city-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "city"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
GROUND_Y = 56 if GR else 178
BLOCK_H = 3 if GR else 12
TOP_Y = 16 if GR else 30

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_plane_x", "_plane_y", "_plane_speed",
             "_alt_level", "_pass_no", "_fuel", "_fuel_max",
             "_score", "_lives", "_level", "_building_h",
             "_bomb_active", "_bomb_x", "_bomb_y",
             "_bombs_dropped", "_blocks_destroyed",
             "_buildings_razed", "_cities_cleared",
             "_runway_ready", "_runway_start", "_landing",
             "_crashed", "_game_state",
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


def set_buildings(sim, heights):
    for i, h in enumerate(heights):
        sim.poke("_building_h", h, i)


# ---------- cenario 1: titulo, M comeca, bomba, pouso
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
check("titulo desenhado (ceu azul + solo verde + predios)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > 100
      and sim.colors()[3] > 200, str(sim.colors()))
check("estado titulo", sim.var("_game_state") == 0,
      str(sim.var("_game_state")))
save_png_best(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado, voando na cidade 1",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_game_state") == 1
      and sim.var("_lives") == 3 and sim.var("_level") == 1
      and sim.var("_plane_y") == TOP_Y,
      "vidas=%d cidade=%d y=%d" % (sim.var("_lives"),
      sim.var("_level"), sim.var("_plane_y")))
f0 = sim.var("_fuel")
x0 = sim.var("_plane_x")
sim.run(1.0)
check("voa sozinho: avanca e gasta combustivel",
      sim.var("_fuel") < f0 - 10
      and sim.var("_plane_x") != x0,
      "comb %d -> %d x %d -> %d" % (f0, sim.var("_fuel"),
      x0, sim.var("_plane_x")))
sim.hold(0, 0x04, 0.4)              # P acelera
check("P acelera (velocidade 3)",
      sim.var("_plane_speed") == 3, str(sim.var("_plane_speed")))
sim.hold(7, 0x02, 0.4)              # O reduz
check("O reduz (velocidade 1)",
      sim.var("_plane_speed") == 1, str(sim.var("_plane_speed")))
sim.run(0.2)
check("soltou: volta a velocidade media",
      sim.var("_plane_speed") == 2, str(sim.var("_plane_speed")))
# bomba destroi andares de predios plantados
set_buildings(sim, [3] * 16)
sim.poke("_plane_x", 30)
sim.poke("_plane_y", TOP_Y)
sim.poke("_alt_level", 0)
sim.poke("_fuel", 1400)
sim.poke("_fuel_max", 1450)
s0 = sim.var("_score")
sim.press(5, 0x02)                  # M solta a bomba
sim.run(1.4)
check("bomba destroi andares e pontua",
      sim.var("_bombs_dropped") >= 1
      and sim.var("_blocks_destroyed") >= 3
      and sim.var("_score") >= s0 + 30,
      "bombas=%d andares=%d pontos %d -> %d" % (
      sim.var("_bombs_dropped"), sim.var("_blocks_destroyed"),
      s0, sim.var("_score")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
# pista de 4 colunas planas: pouso e proxima cidade
set_buildings(sim, [3, 3, 3, 3, 0, 0, 0, 0,
                    3, 3, 3, 3, 3, 3, 3, 3])
sim.poke("_bomb_active", 0)
sim.poke("_plane_x", 124)
sim.poke("_plane_y", TOP_Y)
sim.poke("_fuel", 800)
s0 = sim.var("_score")
sim.run(1.0)
check("pista de 4 colunas planas detectada",
      sim.var("_runway_ready") == 1
      and sim.var("_runway_start") == 4,
      "pronta=%d inicio=%d pouso=%d" % (sim.var("_runway_ready"),
      sim.var("_runway_start"), sim.var("_landing")))
sim.run(7.0)
check("pousa na pista e avanca de cidade com bonus",
      sim.var("_cities_cleared") >= 1
      and sim.var("_level") >= 2
      and sim.var("_score") > s0
      and sim.var("_crashed") == 0,
      "cidades=%d nivel=%d pontos %d -> %d batidas=%d" % (
      sim.var("_cities_cleared"), sim.var("_level"),
      s0, sim.var("_score"), sim.var("_crashed")))

# cena do preview: partida natural, bomba caindo
simp = Sim()
simp.run(1.2)
simp.press(5, 0x02)
simp.run(0.9)
simp.poke("_bomb_active", 1)
simp.poke("_bomb_x", simp.var("_plane_x") + 34)
simp.poke("_bomb_y", TOP_Y + BLOCK_H * 3)
save_png_best(simp, "preview-%s.png" % MODE, sec=0.15)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: batida em predio perde aviao
sim2 = Sim()
sim2.run(1.2)
sim2.press(5, 0x02)
sim2.run(0.4)
set_buildings(sim2, [8] * 16)
sim2.poke("_plane_x", 40)
sim2.poke("_plane_y", TOP_Y + 5 * BLOCK_H)
sim2.run(3.2)
check("bater no predio perde aviao e tenta de novo",
      sim2.var("_crashed") >= 1 and sim2.var("_lives") == 2
      and sim2.var("_game_state") == 1,
      "batidas=%d vidas=%d estado=%d" % (sim2.var("_crashed"),
      sim2.var("_lives"), sim2.var("_game_state")))

# ---------- cenario 3: joystick
sim3 = Sim()
sim3.run(1.2)
sim3.press(1, 0x20)                 # fogo / tecla 9
sim3.run(0.4)
check("fogo comeca no modo joystick",
      sim3.var("_control_joystick_mode") == 1
      and sim3.var("_game_state") == 1
      and sim3.var("_lives") == 3)
sim3.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita acelera",
      sim3.var("_plane_speed") == 3, str(sim3.var("_plane_speed")))
sim3.run(0.2)
sim3.poke("_plane_x", 40)
b0 = sim3.var("_bombs_dropped")
sim3.hold(1, 0x20, 0.4)             # fogo solta a bomba
check("fogo do joystick solta a bomba",
      sim3.var("_bombs_dropped") > b0,
      "bombas %d -> %d" % (b0, sim3.var("_bombs_dropped")))
check("nao travou no joystick (halted=False)", not sim3.m.halted)

# ---------- cenario 4: sem combustivel, fim de jogo
sim4 = Sim()
sim4.run(1.2)
sim4.press(5, 0x02)
sim4.run(0.4)
sim4.poke("_lives", 1)
sim4.poke("_fuel", 3)
sim4.run(3.4)
check("sem combustivel na ultima vida e fim de jogo",
      sim4.var("_lives") == 0 and sim4.var("_game_state") == 3,
      "vidas=%d estado=%d" % (sim4.var("_lives"),
                              sim4.var("_game_state")))
sim4.press(5, 0x02)                 # M volta
sim4.run(0.4)
check("fogo no fim de jogo volta ao titulo",
      sim4.var("_game_state") == 0, str(sim4.var("_game_state")))

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
