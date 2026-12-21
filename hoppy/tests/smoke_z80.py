#!/usr/bin/env python3
"""Smoke test do binario do Hoppy num emulador Z80 generico.

Nao usa a BIOS do MC-1000: carrega o binario em 0x0100, entra em
0x0200 (modo gaming/TLOAD do z88dk), simula as portas do
AY-3-8910 e a porta 0x80, dispara o interrupt de 368 Hz e confere
a VRAM (0x8000, CG6 128x192). Variaveis do jogo sao lidas da
memoria pelos enderecos do .map do build (-m). Objetos sao
lidos no vetor _objs (struct de 9 ints: type, lane, x16, len,
dir, speed, prev_x, prev_y, active).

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
  1. titulo -> M comeca (teclado): Q sobe de faixa e pontua,
     O/P pulam para os lados, A desce.
  2. sapo plantado na frente de um carro morre; sapo sobre um
     tronco e carregado sem morrer; sapo na agua sem apoio
     afoga; pulo para o ninho preenche e pontua; tempo zerado
     perde vida.
  3. fogo do joystick comeca (modo joystick): cima/esquerda/
     direita/baixo pulam.
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "hoppy"
PPM = sys.argv[2] if len(sys.argv) > 2 else "/tmp/hoppy-screen.ppm"
MODE = sys.argv[3] if len(sys.argv) > 3 else "cg6"   # cg6 | gr
GR = MODE == "gr"
PREVIEW = "preview-gr.png" if GR else "preview.png"
PREVIEW_TITLE = "preview-gr-title.png" if GR else "preview-title.png"
# GR desenha mais devagar no emulador: toques e esperas maiores
TAP_PRESS = 0.42 if GR else 0.22
TAP_WAIT = 1.3 if GR else 0.7
LONG_WAIT = 7 if GR else 3.5

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_frog_x", "_frog_y", "_frog_row", "_score", "_lives",
             "_level_no", "_nests_filled", "_deaths", "_hops",
             "_time_left", "_control_joystick_mode", "_ticks",
             "_objs"):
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
        for _ in range(steps):
            self.m.ticks_to_stop = 3579545 // 368
            self.m.run()
            self.m.on_handle_active_int()

    def press(self, line, mask, sec=0.3):
        self.pressed[line] = mask
        self.run(sec)
        self.pressed[line] = 0
        self.run(0.3)

    def tap(self, line, mask):
        """toque curto: segura ate o pulo comecar, solta em seguida
        (deterministico mesmo com o quadro lento do emulador)"""
        h0 = self.var("_hops")
        self.pressed[line] = mask
        for _ in range(30):
            self.run(0.05)
            if self.var("_hops") > h0:
                break
        self.pressed[line] = 0
        last = None
        stable = 0
        for _ in range(40):
            self.run(0.1)
            pos = (self.var("_frog_x"), self.var("_frog_y"),
                   self.var("_frog_row"))
            stable = stable + 1 if pos == last else 0
            last = pos
            if stable >= 3:
                break

    def var(self, name):
        addr = symbols[name]
        value = self.m.memory[addr] | (self.m.memory[addr + 1] << 8)
        return value - 0x10000 if value & 0x8000 else value

    def poke(self, name, value):
        addr = symbols[name]
        self.m.memory[addr] = value & 0xFF
        self.m.memory[addr + 1] = (value >> 8) & 0xFF

    def objs(self):
        out = []
        for slot in range(28):
            base = symbols["_objs"] + slot * 24
            vals = []
            for k in range(9):
                v = self.m.memory[base + k * 2] | \
                    (self.m.memory[base + k * 2 + 1] << 8)
                vals.append(v - 0x10000 if v & 0x8000 else v)
            if vals[8]:
                out.append(vals)  # type lane x16 len dir speed ...
        return out

    def colors(self):
        counts = [0, 0, 0, 0]
        for i in range(0x8000, 0x8000 + (2048 if GR else 6144)):
            b = self.m.memory[i]
            for shift in (6, 4, 2, 0):
                counts[(b >> shift) & 3] += 1
        return counts

    def pixel(self, x, y):
        b = self.m.memory[0x8000 + y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


def save_images(sim, ppm_path, png="preview.png"):
    # CG6: 128x192. GR: 64x64 pontos logicos (pixel dobrado no
    # modo GM2 128x64; le o ponto logico do pixel fisico par).
    palette = [(0, 200, 0), (240, 220, 0), (0, 60, 220), (220, 30, 30)]
    w, h = (64, 64) if GR else (128, 192)

    def px(x, y):
        return sim.pixel(x * 2 if GR else x, y)

    with open(ppm_path, "wb") as f:
        f.write(("P6\n%d %d\n255\n" % (w, h)).encode())
        for y in range(h):
            for x in range(w):
                f.write(bytes(palette[px(x, y)]))
    try:
        from PIL import Image
    except ImportError:
        return False
    img = Image.new("RGB", (w, h))
    img.putdata([palette[px(x, y)] for y in range(h) for x in range(w)])
    # aspecto de TV: CG6 x4/x4; GR ponto logico 4x3 -> x8/x12
    img = img.resize((512, 768), Image.NEAREST)
    img.save(png)
    return True


checks = []


def check(name, ok, detail=""):
    checks.append(ok)
    print(("OK  " if ok else "FALHA"), name, detail)


def row_y(r):
    return 166 - r * 12


def place(sim, row, x):
    sim.poke("_frog_row", row)
    sim.poke("_frog_x", x)
    sim.poke("_frog_y", row_y(row))


# ---------- cenario 1: titulo, M comeca, pulos no teclado
sim = Sim()
sim.run(3)
check("video %s (porta 0x80=0x%02x)" % (MODE.upper(),
      0x88 if GR else 0x98),
      sim.video_mode == (0x88 if GR else 0x98),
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
check("tela de titulo desenhada (verde + azul + amarelo)",
      sim.colors()[0] > (600 if GR else 2000)
      and sim.colors()[2] > (1000 if GR else 3000)
      and sim.colors()[1] > (80 if GR else 200), str(sim.colors()))
save_images(sim, "/tmp/hoppy-title.ppm", PREVIEW_TITLE)
print(PREVIEW_TITLE, "atualizado")

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado",
      sim.var("_control_joystick_mode") == 0 and sim.var("_lives") == 3
      and sim.var("_level_no") == 1 and sim.var("_frog_row") == 0,
      "vidas=%d fase=%d linha=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_frog_row")))
check("cena desenhada (margem, agua, troncos, carros)",
      sim.colors()[0] > (500 if GR else 1500)
      and sim.colors()[2] > (1000 if GR else 3000)
      and sim.colors()[1] > (150 if GR else 400)
      and sim.colors()[3] > (150 if GR else 400),
      str(sim.colors()))
check("objetos nas 10 faixas", len(sim.objs()) == 20,
      "%d objetos" % len(sim.objs()))
# previa: sapo no canteiro; amostra quadros e guarda o com
# mais amarelo no rio (evita capturar no meio do apagar)
place(sim, 6, 60)
best = (-1, None)
for _ in range(24):
    sim.run(0.12)
    yellow = 0
    for yy in range(32, 92):
        for xx in range(0, 128, 2):
            if sim.pixel(xx, yy) == 1:
                yellow += 1
    if yellow > best[0]:
        best = (yellow, bytes(sim.m.memory[0x8000:0x8000 + 6144]))


class Snap:
    def pixel(self, x, y):
        b = best[1][y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


save_images(Snap(), PPM, PREVIEW)
print(PREVIEW, "atualizado (amarelo no rio=%d)" % best[0])
place(sim, 0, 60)
sim.run(0.2)
score0 = sim.var("_score")
sim.tap(1, 0x04)                    # Q sobe p/ a rua (linha 1)
# pode ser atropelado se um carro passar: confere pulo/ponto
check("Q pula para cima e pontua o avanco",
      sim.var("_hops") >= 1 and sim.var("_score") >= score0 + 10,
      "pulos=%d pontos=%d linha=%d" % (sim.var("_hops"),
      sim.var("_score"), sim.var("_frog_row")))
place(sim, 6, 60)                   # canteiro seguro p/ lados
sim.run(0.2)
x0 = sim.var("_frog_x")
sim.tap(7, 0x02)                    # O esquerda
check("O pula para a esquerda", sim.var("_frog_x") == x0 - 8,
      "frog_x %d -> %d" % (x0, sim.var("_frog_x")))
sim.tap(0, 0x04)                    # P direita
check("P pula para a direita", sim.var("_frog_x") == x0,
      "frog_x -> %d" % sim.var("_frog_x"))
sim.tap(1, 0x01)                    # A desce
check("A pula para baixo", sim.var("_frog_row") == 5,
      "linha=%d" % sim.var("_frog_row"))
check("tempo correndo", 0 < sim.var("_time_left") < 1200,
      "tempo=%d" % sim.var("_time_left"))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: carro, tronco, agua, ninho, tempo
sim2 = Sim()
sim2.run(3)
sim2.press(5, 0x02)
sim2.run(0.5)
car = [o for o in sim2.objs() if o[0] == 0 and o[1] == 0][0]
place(sim2, 1, max(0, min(120, (car[2] >> 4) + 2)))
sim2.run(1.2)
check("carro atropela e perde vida",
      sim2.var("_deaths") >= 1 and sim2.var("_lives") <= 2,
      "mortes=%d vidas=%d" % (sim2.var("_deaths"), sim2.var("_lives")))
sim2.run(LONG_WAIT)                 # respawn na margem
# tronco da faixa 5 do rio (linha 7), perto do centro
logs = [o for o in sim2.objs() if o[0] == 1 and o[1] == 5
        and 20 < (o[2] >> 4) < 80]
if not logs:
    sim2.run(2)
    logs = [o for o in sim2.objs() if o[0] == 1 and o[1] == 5]
log = logs[0]
place(sim2, 7, (log[2] >> 4) + 10)
x0 = sim2.var("_frog_x")
deaths0 = sim2.var("_deaths")
sim2.run(1.0)
check("tronco carrega o sapo sem morrer",
      sim2.var("_deaths") == deaths0
      and sim2.var("_frog_x") != x0
      and sim2.var("_frog_row") == 7,
      "frog_x %d -> %d mortes=%d" % (x0, sim2.var("_frog_x"),
                                     sim2.var("_deaths")))
# agua sem apoio: acha um vao na faixa 8 do rio (linha 10)
spans = sorted(((o[2] >> 4), (o[2] >> 4) + o[3])
               for o in sim2.objs() if o[1] == 8)
gap_x = None
edge = 0
for a, b in spans + [(128, 128)]:
    if a - edge >= 16:
        gap_x = edge + 4
        break
    edge = max(edge, b)
if gap_x is None:
    gap_x = 4
deaths0 = sim2.var("_deaths")
place(sim2, 10, max(0, min(120, gap_x)))
sim2.run(1.2)
check("cair na agua afoga", sim2.var("_deaths") > deaths0,
      "mortes %d -> %d" % (deaths0, sim2.var("_deaths")))
sim2.run(LONG_WAIT)                 # respawn
# ninho: da linha 11 (rio) pula para o ninho x=56
place(sim2, 11, 56)
sim2.pressed[1] = 0x04              # Q ja apertado
sim2.run(TAP_PRESS)
sim2.pressed[1] = 0
sim2.run(LONG_WAIT)
check("pulo para o ninho preenche e pontua",
      sim2.var("_nests_filled") >= 1 and sim2.var("_score") >= 50,
      "ninhos=%d pontos=%d" % (sim2.var("_nests_filled"),
                               sim2.var("_score")))
deaths0 = sim2.var("_deaths")
sim2.poke("_time_left", 3)
sim2.run(LONG_WAIT)
check("tempo zerado perde vida", sim2.var("_deaths") > deaths0,
      "mortes %d -> %d" % (deaths0, sim2.var("_deaths")))

# ---------- cenario 3: fogo do joystick comeca (modo joystick)
sim3 = Sim()
sim3.run(3)
sim3.press(1, 0x20)                 # fogo / tecla 9
sim3.run(0.5)
check("fogo comeca no modo joystick",
      sim3.var("_control_joystick_mode") == 1
      and sim3.var("_lives") == 3)
sim3.tap(1, 0x02)                   # joystick cima
check("joystick cima pula", sim3.var("_frog_row") >= 1
      or sim3.var("_hops") >= 1,
      "linha=%d pulos=%d" % (sim3.var("_frog_row"), sim3.var("_hops")))
place(sim3, 6, 60)
sim3.run(0.2)
sim3.tap(1, 0x08)                   # joystick esquerda
check("joystick esquerda pula", sim3.var("_frog_x") == 52,
      "frog_x=%d" % sim3.var("_frog_x"))
sim3.tap(1, 0x10)                   # joystick direita
check("joystick direita pula", sim3.var("_frog_x") == 60,
      "frog_x=%d" % sim3.var("_frog_x"))
sim3.tap(1, 0x04)                   # joystick baixo
check("joystick baixo pula no modo joystick",
      sim3.var("_frog_row") == 5, "linha=%d" % sim3.var("_frog_row"))
check("nao travou no joystick (halted=False)", not sim3.m.halted)

ok = all(checks)
print("SMOKE TEST:", "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
