#!/usr/bin/env python3
"""Smoke test do binario do Asteroid Field num emulador Z80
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
  1. titulo -> M comeca (teclado): O/P movem, Q sobe,
     A desce, M atira.
  2. tiro plantado numa rocha pequena: destroi, pontua 50
     e baixa a cota.
  3. tiro plantado numa rocha grande: encolhe para media
     e pontua 20.
  4. rocha plantada sobre a nave: batida, perde nave.
  5. cota zerada plantada: avanca de nivel.
  6. rocha saindo por baixo conta como escapada e o
     temporizador do cometa faz o cometa aparecer.
  7. fogo do joystick comeca (modo joystick): esquerda e
     cima movem, fogo atira.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [field|field-gr]  (modo do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "field"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
P = dict(home_y=56, ast_dy=18, play_top=14) if GR else \
    dict(home_y=172, ast_dy=34, play_top=24)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_ship_x", "_ship_y", "_ship_x16", "_ship_y16",
             "_vel_x", "_vel_y", "_ship_alive",
             "_score", "_lives", "_level_no", "_quota_left",
             "_ast_count", "_ast_size", "_ast_x16", "_ast_y16",
             "_ast_vx", "_ast_vy", "_bullets_active",
             "_shots_fired", "_hits", "_destroyed", "_escaped",
             "_deaths", "_comet_active", "_comet_timer",
             "_invuln_timer", "_spawn_timer",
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



def plant_ship(sim, x, y):
    sim.poke("_ship_x16", x << 4)
    sim.poke("_ship_y16", y << 4)
    sim.poke("_vel_x", 0)
    sim.poke("_vel_y", 0)
    sim.poke("_invuln_timer", 400)


def plant_ast(sim, idx, size, x, y, vx=0, vy=0):
    sim.poke("_ast_size", size, idx)
    sim.poke("_ast_x16", x << 4, idx)
    sim.poke("_ast_y16", y << 4, idx)
    sim.poke("_ast_vx", vx, idx)
    sim.poke("_ast_vy", vy, idx)


def only_ast0(sim):
    for i in range(1, 12):
        sim.poke("_ast_size", 0, i)
    sim.poke("_ast_count", 1)
    sim.poke("_spawn_timer", 9999)
    sim.poke("_comet_timer", 9999)


def clear_asts(sim):
    for i in range(12):
        sim.poke("_ast_size", 0, i)
    sim.poke("_ast_count", 0)
    sim.poke("_spawn_timer", 9999)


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
check("M comeca no modo teclado, nivel 1 com cota",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_ship_alive") == 1
      and sim.var("_quota_left") == 10,
      "vidas=%d nivel=%d faltam=%d rochas=%d" %
      (sim.var("_lives"), sim.var("_level_no"),
       sim.var("_quota_left"), sim.var("_ast_count")))
sim.poke("_invuln_timer", 400)
sim.poke("_comet_timer", 9999)
x0 = sim.var("_ship_x")
sim.hold(0, 0x04, 0.4)              # P direita
x1 = sim.var("_ship_x")
check("P move a nave para a direita", x1 > x0 + 4,
      "x %d -> %d" % (x0, x1))
sim.hold(7, 0x02, 0.4)              # O esquerda
x2 = sim.var("_ship_x")
check("O move a nave para a esquerda", x2 < x1 - 4,
      "x %d -> %d" % (x1, x2))
plant_ship(sim, 64, P["home_y"])
sim.run(0.1)
sim.hold(1, 0x04, 0.5)              # Q sobe
y1 = sim.var("_ship_y")
check("Q sobe a nave", y1 < P["home_y"] - 3,
      "y %d -> %d" % (P["home_y"], y1))
sim.hold(1, 0x01, 0.5)              # A desce
y2 = sim.var("_ship_y")
check("A desce a nave", y2 > y1 + 3, "y %d -> %d" % (y1, y2))
sim.hold(5, 0x02, 0.3)              # M atira
check("M atira", sim.var("_shots_fired") >= 1,
      "tiros=%d ativos=%d" % (sim.var("_shots_fired"),
                              sim.var("_bullets_active")))
# preview com campo plantado, para a tela sair cheia
plant_ship(sim, 64, P["home_y"])
sim.poke("_invuln_timer", 0)
clear_asts(sim)
sim.poke("_ast_count", 6)
plant_ast(sim, 0, 3, 30, P["play_top"] + P["ast_dy"], 4, 6)
plant_ast(sim, 1, 2, 92, P["play_top"] + P["ast_dy"] + 6, -5, 6)
plant_ast(sim, 2, 1, 58, P["home_y"] - P["ast_dy"] * 2, 3, 6)
plant_ast(sim, 3, 3, 108, P["home_y"] - P["ast_dy"], -4, 5)
plant_ast(sim, 4, 2, 16, P["home_y"] - P["ast_dy"], 5, 5)
plant_ast(sim, 5, 1, 80, P["play_top"] + 8, -3, 6)
sim.run(0.35)
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)
check("nave viva e visivel no preview",
      sim.var("_ship_alive") == 1 and sim.var("_lives") == 3,
      "viva=%d vidas=%d x=%d y=%d" % (sim.var("_ship_alive"),
      sim.var("_lives"), sim.var("_ship_x"), sim.var("_ship_y")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 50,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: tiro destroi rocha pequena
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
only_ast0(sim2)
plant_ast(sim2, 0, 1, 64, P["home_y"] - P["ast_dy"])
plant_ship(sim2, 64, P["home_y"])
quota0 = sim2.var("_quota_left")
sim2.run(0.1)
sim2.hold(5, 0x02, 0.25)   # um tiro para cima
sim2.run(1.2)
check("tiro destroi a pequena, pontua 50 e baixa a cota",
      sim2.var("_hits") >= 1 and sim2.var("_destroyed") >= 1
      and sim2.var("_score") >= 50
      and sim2.var("_quota_left") == quota0 - 1,
      "acertos=%d destruidas=%d pontos=%d faltam=%d" %
      (sim2.var("_hits"), sim2.var("_destroyed"),
       sim2.var("_score"), sim2.var("_quota_left")))

# ---------- cenario 3: tiro encolhe rocha grande
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
only_ast0(sim3)
plant_ast(sim3, 0, 3, 64, P["home_y"] - P["ast_dy"])
plant_ship(sim3, 64, P["home_y"])
sim3.run(0.1)
sim3.hold(5, 0x02, 0.25)
sim3.run(1.2)
check("tiro encolhe a grande para media e pontua 20",
      sim3.var("_hits") == 1 and sim3.var("_score") == 20
      and sim3.var("_ast_size", 0) == 2,
      "acertos=%d pontos=%d tamanho=%d" %
      (sim3.var("_hits"), sim3.var("_score"),
       sim3.var("_ast_size", 0)))

# ---------- cenario 4: batida perde nave
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
only_ast0(sim4)
plant_ship(sim4, 64, P["home_y"])
plant_ast(sim4, 0, 3, 64, P["home_y"])
sim4.poke("_invuln_timer", 0)
sim4.run(1)
check("bater no asteroide perde uma nave",
      sim4.var("_deaths") >= 1 and sim4.var("_lives") == 2,
      "mortes=%d vidas=%d" % (sim4.var("_deaths"),
                              sim4.var("_lives")))

# ---------- cenario 5: cota cumprida avanca de nivel
sim5 = Sim()
sim5.run(2)
sim5.press(5, 0x02)
sim5.run(0.4)
clear_asts(sim5)
sim5.poke("_comet_timer", 9999)
sim5.poke("_invuln_timer", 9999)
sim5.poke("_quota_left", 0)
sim5.run(4.5)
check("cumprir a cota traz o nivel 2 com cota nova",
      sim5.var("_level_no") >= 2 and sim5.var("_quota_left") == 12,
      "nivel=%d faltam=%d" % (sim5.var("_level_no"),
                              sim5.var("_quota_left")))

# ---------- cenario 6: escapada e cometa
sim6 = Sim()
sim6.run(2)
sim6.press(5, 0x02)
sim6.run(0.4)
only_ast0(sim6)
plant_ship(sim6, 20, P["home_y"])
plant_ast(sim6, 0, 1, 100, SCREEN_H - 4, 0, 24)
sim6.run(1)
check("rocha que sai por baixo conta como escapada",
      sim6.var("_escaped") >= 1 and sim6.var("_ast_count") == 0,
      "escapadas=%d rochas=%d" % (sim6.var("_escaped"),
                                  sim6.var("_ast_count")))
sim6.poke("_comet_timer", 2)
sim6.run(1.5)
check("cometa aparece pelo temporizador",
      sim6.var("_comet_active") == 1,
      "cometa=%d" % sim6.var("_comet_active"))

# ---------- cenario 7: joystick
sim7 = Sim()
sim7.run(2)
sim7.press(1, 0x20)                 # fogo / tecla 9
sim7.run(0.5)
check("fogo comeca no modo joystick",
      sim7.var("_control_joystick_mode") == 1
      and sim7.var("_lives") == 3
      and sim7.var("_quota_left") == 10)
sim7.poke("_invuln_timer", 400)
sim7.poke("_comet_timer", 9999)
x0 = sim7.var("_ship_x")
sim7.hold(1, 0x08, 0.4)             # joystick esquerda
x1 = sim7.var("_ship_x")
check("joystick esquerda move a nave", x1 < x0 - 4,
      "x %d -> %d" % (x0, x1))
plant_ship(sim7, 64, P["home_y"])
sim7.run(0.1)
sim7.hold(1, 0x02, 0.5)             # joystick cima
check("joystick cima sobe a nave",
      sim7.var("_ship_y") < P["home_y"] - 3,
      "y=%d" % sim7.var("_ship_y"))
sim7.hold(1, 0x20, 0.3)             # fogo atira
check("fogo do joystick atira", sim7.var("_shots_fired") >= 1,
      "tiros=%d" % sim7.var("_shots_fired"))
check("nao travou no joystick (halted=False)", not sim7.m.halted)

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
