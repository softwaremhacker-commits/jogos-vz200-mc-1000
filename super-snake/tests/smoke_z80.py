#!/usr/bin/env python3
"""Smoke test do binario do Super Snake num emulador Z80 generico.

Nao usa a BIOS do MC-1000: carrega o binario em 0x0100, entra em
0x0200 (modo gaming/TLOAD do z88dk), simula as portas do
AY-3-8910 e a porta 0x80, dispara o interrupt de 368 Hz e confere
a VRAM (0x8000; CG6 128x192 por padrao, GR 128x64 com --gr ou
binario *-gr). Variaveis do jogo sao lidas da
memoria pelos enderecos do .map do build (-m).

A simulacao do AY impoe a direcao do registrador 7, comecando de
proposito com reg7=0xFF (IOA entrada, IOB saida): o latch de
linha (reg 14) so e aceito com IOA saida e a leitura da matriz
(reg 15) so devolve dados com IOB entrada. Se o jogo nao
reescrever o reg7 a cada varredura, nenhuma tecla aparece.

Matriz simulada (bits ativos em 0):
  Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
             1/joy-dir=10 9/fogo=20
  Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
  Y4 (0xEF): espaco=08

Cenarios, cada um numa maquina fresca:
  1. titulo -> M comeca (teclado): inversao recusada, Q/A/O/P
     viram a cobra, pausa com M congela e retoma.
  2. comida plantada na frente: come, pontua e cresce; na 5a
     comida sobe o nivel e aparece o bonus; bonus plantado vale 50.
  3. parede: andar reto ate bater perde vida e renasce.
  4. corpo plantado na frente da cabeca: colisao consigo perde vida.
  5. fogo do joystick comeca (modo joystick): sobe/esq/desce/dir.
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "snake"
PPM = sys.argv[2] if len(sys.argv) > 2 else "/tmp/snake-screen.ppm"
GR = "--gr" in sys.argv or "-gr" in BIN
# GR: 128x64 (CG2, 2 KB, porta 0x88); CG6: 128x192 (6 KB, 0x98)
SCREEN_H = 64 if GR else 192
VRAM_BYTES = 2048 if GR else 6144
VIDEO_PORT = 0x88 if GR else 0x98
MODE = "GR" if GR else "CG6"
PREVIEW = "preview-gr.png" if GR else "preview.png"
PREVIEW_TITLE = "preview-gr-title.png" if GR else "preview-title.png"
# geometria da arena (celulas) de cada versao
ARENA_X, ARENA_Y = (4, 10) if GR else (4, 24)
CELL_W, CELL_H = (3, 2) if GR else (4, 4)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_score", "_lives", "_level", "_snake_len",
             "_head_x", "_head_y", "_dir_x", "_dir_y",
             "_food_x", "_food_y", "_foods_eaten", "_deaths",
             "_paused", "_bonus_active", "_control_joystick_mode",
             "_snake_xs", "_snake_ys"):
    if name not in symbols:
        print("SMOKE TEST: FALHOU (sem simbolo", name,
              "no .map; rode ./build.sh)")
        sys.exit(1)


class Sim:
    def __init__(self):
        self.m = z80.Z80Machine()
        self.m.set_memory_block(0x0100, open(BIN, "rb").read())
        self.m.set_memory_block(0x0038, bytes([0xC3, 0x3B, 0x00, 0xED, 0x4D]))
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
        steps = int(sec * 368)
        for i in range(steps):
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

    def var(self, name):
        addr = symbols[name]
        value = self.m.memory[addr] | (self.m.memory[addr + 1] << 8)
        return value - 0x10000 if value & 0x8000 else value

    def poke(self, name, value):
        addr = symbols[name]
        self.m.memory[addr] = value & 0xFF
        self.m.memory[addr + 1] = (value >> 8) & 0xFF

    def colors(self):
        counts = [0, 0, 0, 0]
        for i in range(0x8000, 0x8000 + VRAM_BYTES):
            b = self.m.memory[i]
            for shift in (6, 4, 2, 0):
                counts[(b >> shift) & 3] += 1
        return counts

    def pixel(self, x, y):
        b = self.m.memory[0x8000 + y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


def save_images(sim, ppm_path, png=None):
    png = png or PREVIEW
    palette = [(0, 200, 0), (240, 220, 0), (0, 60, 220), (220, 30, 30)]
    with open(ppm_path, "wb") as f:
        f.write(("P6\n128 %d\n255\n" % SCREEN_H).encode())
        for y in range(SCREEN_H):
            for x in range(128):
                f.write(bytes(palette[sim.pixel(x, y)]))
    try:
        from PIL import Image
    except ImportError:
        return False
    img = Image.new("RGB", (128, SCREEN_H))
    img.putdata([palette[sim.pixel(x, y)]
                 for y in range(SCREEN_H) for x in range(128)])
    img = img.resize((512, SCREEN_H * 4), Image.NEAREST)
    img.save(png)
    return True


checks = []


def check(name, ok, detail=""):
    checks.append(ok)
    print(("OK  " if ok else "FALHA"), name, detail)


# ---------- cenario 1: titulo, M comeca, curvas e pausa
sim = Sim()
sim.run(2)
check("video %s (porta 0x80=%s)" % (MODE, hex(VIDEO_PORT)),
      sim.video_mode == VIDEO_PORT,
      hex(sim.video_mode or 0))
check("reg7 configurado no titulo (IOA saida, IOB entrada)",
      (sim.ay_regs[7] & 0xC0) == 0x40, hex(sim.ay_regs[7]))
check("sem violacao de direcao do AY", sim.direction_violations == 0,
      str(sim.direction_violations))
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
check("tela de titulo desenhada (azul + verde + amarelo + vermelho)",
      sim.colors()[2] > (6000 if GR else 15000)
      and sim.colors()[0] > (100 if GR else 200)
      and sim.colors()[1] > (100 if GR else 200)
      and sim.colors()[3] > 5,
      str(sim.colors()))
save_images(sim, "/tmp/snake-title.ppm", PREVIEW_TITLE)
print(PREVIEW_TITLE, "atualizado")

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado (3 vidas, nivel 1, 5 segmentos)",
      sim.var("_control_joystick_mode") == 0 and sim.var("_lives") == 3
      and sim.var("_level") == 1 and sim.var("_snake_len") == 5
      and sim.var("_dir_x") == 1,
      "vidas=%d nivel=%d tam=%d cabeca=(%d,%d)" % (
          sim.var("_lives"), sim.var("_level"), sim.var("_snake_len"),
          sim.var("_head_x"), sim.var("_head_y")))
check("arena %s desenhada (fundo azul + parede verde)" % MODE,
      sim.colors()[2] > (5000 if GR else 15000)
      and sim.colors()[0] > 500,
      str(sim.colors()))
x0 = sim.var("_head_x")
sim.hold(7, 0x02, 0.4)              # O: inversao, deve recusar
check("inversao recusada (O andando para a direita)",
      sim.var("_dir_x") == 1 and sim.var("_head_x") > x0,
      "dir=(%d,%d) cabeca=(%d,%d)" % (sim.var("_dir_x"),
      sim.var("_dir_y"), sim.var("_head_x"), sim.var("_head_y")))
y0 = sim.var("_head_y")
sim.hold(1, 0x04, 0.5)              # Q sobe (teclado)
check("Q sobe no modo teclado",
      sim.var("_dir_y") == -1 and sim.var("_head_y") < y0,
      "dir=(%d,%d) cabeca=(%d,%d)" % (sim.var("_dir_x"),
      sim.var("_dir_y"), sim.var("_head_x"), sim.var("_head_y")))
sim.hold(7, 0x02, 0.5)              # O esquerda
check("O vira para a esquerda", sim.var("_dir_x") == -1,
      "dir=(%d,%d)" % (sim.var("_dir_x"), sim.var("_dir_y")))
sim.hold(1, 0x01, 0.5)              # A desce
check("A desce", sim.var("_dir_y") == 1,
      "dir=(%d,%d)" % (sim.var("_dir_x"), sim.var("_dir_y")))
sim.hold(0, 0x04, 0.5)              # P direita
check("P vira para a direita", sim.var("_dir_x") == 1,
      "dir=(%d,%d)" % (sim.var("_dir_x"), sim.var("_dir_y")))
sim.press(5, 0x02, 0.2)             # M pausa
hx, hy = sim.var("_head_x"), sim.var("_head_y")
sim.run(1)
check("M pausa e congela a cobra",
      sim.var("_paused") == 1 and sim.var("_head_x") == hx
      and sim.var("_head_y") == hy,
      "paused=%d cabeca=(%d,%d)" % (sim.var("_paused"),
      sim.var("_head_x"), sim.var("_head_y")))
sim.press(5, 0x02, 0.2)             # M retoma
sim.run(0.6)
check("M retoma o jogo",
      sim.var("_paused") == 0 and sim.var("_head_x") != hx,
      "paused=%d cabeca=(%d,%d)" % (sim.var("_paused"),
      sim.var("_head_x"), sim.var("_head_y")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# previa do jogo: cresce com comida plantada e faz uma curva
simp = Sim()
simp.run(2)
simp.press(5, 0x02)
simp.run(0.3)
def clear_cell(sim, cx, cy):
    # apaga uma celula da arena na VRAM pixel a pixel (azul=2),
    # sem tocar nas celulas vizinhas (celula GR de 3 px cruza
    # fronteira de byte)
    for dy in range(CELL_H):
        for dx in range(CELL_W):
            x = ARENA_X + cx * CELL_W + dx
            y = ARENA_Y + cy * CELL_H + dy
            addr = 0x8000 + y * 32 + (x >> 2)
            shift = 6 - (x & 3) * 2
            sim.m.memory[addr] = (sim.m.memory[addr]
                                  & ~(3 << shift)) | (2 << shift)


for _ in range(5):
    clear_cell(simp, simp.var("_food_x"), simp.var("_food_y"))
    simp.poke("_food_x", simp.var("_head_x") + 2)
    simp.poke("_food_y", simp.var("_head_y"))
    simp.run(0.45)
simp.hold(1, 0x04, 0.8)             # Q sobe
simp.hold(7, 0x02, 0.6)             # O esquerda
clear_cell(simp, simp.var("_food_x"), simp.var("_food_y"))
if "_bonus_x" in symbols:
    clear_cell(simp, simp.var("_bonus_x"), simp.var("_bonus_y"))
simp.poke("_bonus_active", 0)
# comida na frente da cabeca: ao comer, a proxima e desenhada
simp.poke("_food_x", simp.var("_head_x") + simp.var("_dir_x") * 3)
simp.poke("_food_y", simp.var("_head_y") + simp.var("_dir_y") * 3)
simp.run(0.8)
save_images(simp, PPM)
print(PREVIEW, "atualizado (tam=%d pontos=%d)" %
      (simp.var("_snake_len"), simp.var("_score")))

# ---------- cenario 2: comida, nivel e bonus
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.3)
s0, l0 = sim2.var("_score"), sim2.var("_snake_len")
sim2.poke("_food_x", sim2.var("_head_x") + 3)
sim2.poke("_food_y", sim2.var("_head_y"))
sim2.run(1)
check("comer pontua 10 e cresce 1",
      sim2.var("_score") == s0 + 10
      and sim2.var("_snake_len") == l0 + 1
      and sim2.var("_foods_eaten") == 1,
      "pontos %d->%d tam %d->%d" % (s0, sim2.var("_score"),
      l0, sim2.var("_snake_len")))
sim2.poke("_foods_eaten", 4)
sim2.poke("_food_x", sim2.var("_head_x") + 3)
sim2.poke("_food_y", sim2.var("_head_y"))
sim2.run(1)
check("5a comida sobe o nivel e chama o bonus",
      sim2.var("_level") == 2 and sim2.var("_bonus_active") == 1,
      "nivel=%d bonus=%d" % (sim2.var("_level"),
                             sim2.var("_bonus_active")))
# bonus plantado na frente: variaveis internas _bonus_x/_bonus_y
if "_bonus_x" in symbols and "_bonus_y" in symbols:
    s1 = sim2.var("_score")
    sim2.poke("_bonus_x", sim2.var("_head_x") + 3)
    sim2.poke("_bonus_y", sim2.var("_head_y"))
    sim2.run(1)
    check("bonus vale 50 pontos",
          sim2.var("_score") == s1 + 50
          and sim2.var("_bonus_active") == 0,
          "pontos %d->%d" % (s1, sim2.var("_score")))

# ---------- cenario 3: parede perde vida e renasce
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(6.5 if GR else 5)          # reto ate a parede
check("bater na parede perde vida e renasce",
      sim3.var("_deaths") >= 1 and sim3.var("_lives") == 2
      and sim3.var("_snake_len") == 5,
      "mortes=%d vidas=%d tam=%d cabeca=(%d,%d)" % (
          sim3.var("_deaths"), sim3.var("_lives"),
          sim3.var("_snake_len"), sim3.var("_head_x"),
          sim3.var("_head_y")))

# ---------- cenario 4: corpo na frente perde vida
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.3)
mem4 = sim4.m.memory
mem4[symbols["_snake_xs"] + 2] = sim4.var("_head_x") + 1
mem4[symbols["_snake_ys"] + 2] = sim4.var("_head_y")
sim4.run(2)
check("bater no proprio corpo perde vida",
      sim4.var("_deaths") >= 1 and sim4.var("_lives") == 2,
      "mortes=%d vidas=%d" % (sim4.var("_deaths"),
                              sim4.var("_lives")))

# ---------- cenario 5: fogo do joystick comeca (modo joystick)
sim5 = Sim()
sim5.run(2)
sim5.press(1, 0x20)                 # fogo / tecla 9
sim5.run(0.5)
check("fogo comeca no modo joystick",
      sim5.var("_control_joystick_mode") == 1
      and sim5.var("_lives") == 3)
sim5.hold(1, 0x02, 0.5)             # joystick sobe
check("joystick sobe", sim5.var("_dir_y") == -1,
      "dir=(%d,%d)" % (sim5.var("_dir_x"), sim5.var("_dir_y")))
sim5.hold(1, 0x08, 0.5)             # joystick esquerda
check("joystick esquerda", sim5.var("_dir_x") == -1,
      "dir=(%d,%d)" % (sim5.var("_dir_x"), sim5.var("_dir_y")))
sim5.hold(1, 0x04, 0.5)             # joystick desce (linha do Q)
check("joystick desce no modo joystick",
      sim5.var("_dir_y") == 1,
      "dir=(%d,%d)" % (sim5.var("_dir_x"), sim5.var("_dir_y")))
sim5.hold(1, 0x10, 0.5)             # joystick direita
check("joystick direita", sim5.var("_dir_x") == 1,
      "dir=(%d,%d)" % (sim5.var("_dir_x"), sim5.var("_dir_y")))
check("nao travou no joystick (halted=False)", not sim5.m.halted)

if GR:
    beyond = bytes(sim.m.memory[0x8800:0x9800])
    check("GR nao escreve alem dos 2 KB de VRAM (0x8800+ intacto)",
          beyond == bytes(len(beyond)), str(sum(1 for b in beyond if b)))

ok = all(checks)
print("SMOKE TEST:", "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
