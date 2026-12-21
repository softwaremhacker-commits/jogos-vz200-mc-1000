#!/usr/bin/env python3
"""Smoke test do binario do Asteroids num emulador Z80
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
  1. titulo -> M comeca (teclado): O/P giram, Q acelera,
     M atira, A hiperespaco.
  2. tiro plantado num asteroide grande parado: parte em
     dois medios e pontua.
  3. asteroide plantado sobre a nave: batida, perde nave.
  4. onda limpa plantada: avanca de onda com mais rochas.
  5. temporizador do disco plantado: disco aparece.
  6. fogo do joystick comeca (modo joystick): esquerda gira,
     cima acelera, fogo atira.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [asteroids|asteroids-gr]  (modo do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "asteroids"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
P = dict(wave_start=3, center_y=39, ast_dy=20) if GR else \
    dict(wave_start=4, center_y=108, ast_dy=34)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_ship_x", "_ship_y", "_ship_x16", "_ship_y16",
             "_ship_angle", "_vel_x", "_vel_y", "_ship_alive",
             "_score", "_lives", "_level_no", "_ast_count",
             "_ast_size", "_ast_x16", "_ast_y16", "_ast_vx",
             "_ast_vy", "_bullets_active", "_shots_fired",
             "_hits", "_deaths", "_hyperspace_count",
             "_saucer_active", "_saucer_timer", "_invuln_timer",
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

    def ast_sizes(self):
        return [self.var("_ast_size", i) for i in range(22)
                if self.var("_ast_size", i)]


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


def plant_ship(sim, x, y, angle=0):
    sim.poke("_ship_x16", x << 4)
    sim.poke("_ship_y16", y << 4)
    sim.poke("_ship_angle", angle)
    sim.poke("_vel_x", 0)
    sim.poke("_vel_y", 0)
    sim.poke("_invuln_timer", 400)


def plant_ast(sim, idx, size, x, y):
    sim.poke("_ast_size", size, idx)
    sim.poke("_ast_x16", x << 4, idx)
    sim.poke("_ast_y16", y << 4, idx)
    sim.poke("_ast_vx", 0, idx)
    sim.poke("_ast_vy", 0, idx)


def only_ast0(sim):
    for i in range(1, 24):
        sim.poke("_ast_size", 0, i)
    sim.poke("_ast_count", 1)


# ---------- cenario 1: titulo, M comeca, controles
sim = Sim()
sim.run(2)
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
check("titulo desenhado (espaco azul + rochas verdes + amarelo)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > 40
      and sim.colors()[1] > 100, str(sim.colors()))
save_png(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado com a onda 1",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_ship_alive") == 1
      and sim.var("_ast_count") == P["wave_start"],
      "vidas=%d onda=%d rochas=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_ast_count")))
sim.poke("_invuln_timer", 400)
sim.poke("_saucer_timer", 9999)
ang0 = sim.var("_ship_angle")
sim.hold(0, 0x04, 0.4)              # P gira direita
ang1 = sim.var("_ship_angle")
check("P gira a nave para a direita",
      ang1 != ang0 and 1 <= ((ang1 - ang0) & 15) <= 8,
      "angulo %d -> %d" % (ang0, ang1))
sim.hold(7, 0x02, 0.4)              # O gira esquerda
ang2 = sim.var("_ship_angle")
check("O gira a nave para a esquerda",
      1 <= ((ang1 - ang2) & 15) <= 8,
      "angulo %d -> %d" % (ang1, ang2))
plant_ship(sim, 64, P["center_y"], 0)
sim.run(0.1)
sim.hold(1, 0x04, 0.6)              # Q propulsor
check("Q acelera a nave para cima",
      sim.var("_vel_y") < 0 and sim.var("_ship_y") < P["center_y"],
      "vel_y=%d y=%d" % (sim.var("_vel_y"), sim.var("_ship_y")))
sim.hold(5, 0x02, 0.3)              # M atira
check("M atira", sim.var("_shots_fired") >= 1,
      "tiros=%d ativos=%d" % (sim.var("_shots_fired"),
                              sim.var("_bullets_active")))
sim.poke("_invuln_timer", 0)
sim.run(0.25)
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)
sim.press(1, 0x01)                  # A hiperespaco
check("A aciona o hiperespaco",
      sim.var("_hyperspace_count") >= 1
      and sim.var("_ship_alive") == 1,
      "hiper=%d" % sim.var("_hyperspace_count"))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 50,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: tiro parte asteroide grande
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
only_ast0(sim2)
plant_ast(sim2, 0, 3, 64, P["center_y"] - P["ast_dy"])
plant_ship(sim2, 64, P["center_y"], 0)
sim2.poke("_saucer_timer", 9999)
sim2.run(0.1)
sim2.hold(5, 0x02, 0.25)            # um tiro para cima
sim2.run(1.2)
check("tiro parte o grande em dois medios e pontua 20",
      sim2.var("_hits") >= 1 and sim2.var("_score") >= 20
      and sorted(sim2.ast_sizes()) == [2, 2],
      "acertos=%d pontos=%d rochas=%s" % (sim2.var("_hits"),
      sim2.var("_score"), sim2.ast_sizes()))

# ---------- cenario 3: batida perde nave
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
only_ast0(sim3)
plant_ship(sim3, 64, P["center_y"], 0)
plant_ast(sim3, 0, 3, 64, P["center_y"])
sim3.poke("_invuln_timer", 0)
sim3.run(1)
check("bater no asteroide perde uma nave",
      sim3.var("_deaths") >= 1 and sim3.var("_lives") == 2,
      "mortes=%d vidas=%d" % (sim3.var("_deaths"),
                              sim3.var("_lives")))

# ---------- cenario 4: onda limpa avanca
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
for i in range(22):
    sim4.poke("_ast_size", 0, i)
sim4.poke("_ast_count", 0)
sim4.poke("_invuln_timer", 9999)
sim4.run(4)
check("limpar a onda traz a onda 2 com mais rochas",
      sim4.var("_level_no") >= 2
      and sim4.var("_ast_count") >= P["wave_start"] + 1,
      "onda=%d rochas=%d" % (sim4.var("_level_no"),
                             sim4.var("_ast_count")))

# ---------- cenario 5: disco voador aparece
sim5 = Sim()
sim5.run(2)
sim5.press(5, 0x02)
sim5.run(0.4)
for i in range(22):
    sim5.poke("_ast_size", 0, i)
sim5.poke("_invuln_timer", 9999)
sim5.poke("_saucer_timer", 2)
sim5.run(1.5)
check("disco voador aparece pelo temporizador",
      sim5.var("_saucer_active") == 1,
      "disco=%d" % sim5.var("_saucer_active"))

# ---------- cenario 6: joystick
sim6 = Sim()
sim6.run(2)
sim6.press(1, 0x20)                 # fogo / tecla 9
sim6.run(0.5)
check("fogo comeca no modo joystick",
      sim6.var("_control_joystick_mode") == 1
      and sim6.var("_lives") == 3
      and sim6.var("_ast_count") == P["wave_start"])
sim6.poke("_invuln_timer", 400)
sim6.poke("_saucer_timer", 9999)
ang0 = sim6.var("_ship_angle")
sim6.hold(1, 0x08, 0.4)             # joystick esquerda
ang1 = sim6.var("_ship_angle")
check("joystick esquerda gira a nave",
      1 <= ((ang0 - ang1) & 15) <= 8,
      "angulo %d -> %d" % (ang0, ang1))
plant_ship(sim6, 64, P["center_y"], 12)
sim6.run(0.1)
sim6.hold(1, 0x02, 0.6)             # joystick cima = propulsor
check("joystick cima acelera na direcao do bico",
      sim6.var("_vel_x") < 0,
      "vel_x=%d vel_y=%d" % (sim6.var("_vel_x"),
                             sim6.var("_vel_y")))
sim6.hold(1, 0x20, 0.3)             # fogo atira
check("fogo do joystick atira", sim6.var("_shots_fired") >= 1,
      "tiros=%d" % sim6.var("_shots_fired"))
check("nao travou no joystick (halted=False)", not sim6.m.halted)

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
