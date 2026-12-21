#!/usr/bin/env python3
"""Smoke test do binario do Ghost Hunter num emulador Z80 generico.

Nao usa a BIOS do MC-1000: carrega o binario em 0x0100, entra em
0x0200 (modo gaming/TLOAD do z88dk), simula as portas do
AY-3-8910 e a porta 0x80, dispara o interrupt de 368 Hz e confere
a VRAM (0x8000, CG6 128x192). Variaveis do jogo sao lidas da
memoria pelos enderecos do .map do build (-m). Entidades sao
lidas/escritas nas structs _player/_ghosts (5 ints: x, y, dir,
state, timer).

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
  1. titulo -> M comeca (teclado): cacador come pontos, Q sobe,
     A desce, P/O andam na fileira de baixo, fantasmas saem do
     centro.
  2. lanterna: teleporta o cacador p/ perto da lanterna do canto,
     ela acende (fright), fantasma teleportado p/ cima dele e
     comido e pontua.
  3. fantasma teleportado p/ cima do cacador sem lanterna tira
     uma vida.
  4. pellets_left=1: comer o proximo ponto limpa a fase e entra
     na fase 2 com o labirinto cheio de novo.
  5. fogo do joystick comeca (modo joystick): cima sobe, baixo
     desce, esquerda anda.

Dependencias: pip install z80 pillow
Uso: python3 tests/smoke_z80.py [ghost] [preview.ppm] [cg6|gr]
     python3 tests/smoke_z80.py ghost-gr /tmp/g.ppm gr
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "ghost"
PPM = sys.argv[2] if len(sys.argv) > 2 else "/tmp/ghost-screen.ppm"
GR = len(sys.argv) > 3 and sys.argv[3] == "gr"
if GR:
    VIDEO, SCREEN_H, TILE_W, TILE_H, MAZE_Y, VRAM = \
        0x88, 64, 4, 3, 2, 2048
    PREVIEW, PREVIEW_TITLE = "preview-gr.png", "preview-gr-title.png"
else:
    VIDEO, SCREEN_H, TILE_W, TILE_H, MAZE_Y, VRAM = \
        0x98, 192, 8, 8, 24, 6144
    PREVIEW, PREVIEW_TITLE = "preview.png", "preview-title.png"

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_player", "_ghosts", "_score", "_lives", "_level_no",
             "_pellets_left", "_pellets_eaten", "_ghosts_eaten",
             "_deaths", "_fright_timer", "_bonus_active",
             "_control_joystick_mode", "_ticks"):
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

    def run(self, sec, sample=None):
        steps = int(sec * 368)
        for i in range(steps):
            self.m.ticks_to_stop = 3579545 // 368
            self.m.run()
            self.m.on_handle_active_int()
            if sample is not None and i % 6 == 0:
                sample(self)

    def press(self, line, mask, sec=0.3):
        self.pressed[line] = mask
        self.run(sec)
        self.pressed[line] = 0
        self.run(0.3)

    def hold(self, line, mask, sec, sample=None):
        self.pressed[line] = mask
        self.run(sec, sample=sample)
        self.pressed[line] = 0

    def var(self, name):
        addr = symbols[name]
        value = self.m.memory[addr] | (self.m.memory[addr + 1] << 8)
        return value - 0x10000 if value & 0x8000 else value

    def poke(self, name, value):
        addr = symbols[name]
        self.m.memory[addr] = value & 0xFF
        self.m.memory[addr + 1] = (value >> 8) & 0xFF

    def ent(self, base, slot=0):
        addr = symbols[base] + slot * 10
        out = []
        for k in range(5):
            v = self.m.memory[addr + k * 2] | \
                (self.m.memory[addr + k * 2 + 1] << 8)
            out.append(v - 0x10000 if v & 0x8000 else v)
        return out          # x, y, dir, state, timer

    def poke_ent(self, base, slot, x, y, direction=None, state=None):
        addr = symbols[base] + slot * 10
        vals = [x, y]
        if direction is not None:
            vals.append(direction)
        for k, v in enumerate(vals):
            self.m.memory[addr + k * 2] = v & 0xFF
            self.m.memory[addr + k * 2 + 1] = (v >> 8) & 0xFF
        if state is not None:
            self.m.memory[addr + 6] = state & 0xFF
            self.m.memory[addr + 7] = (state >> 8) & 0xFF

    def freeze_ghosts(self):
        """fantasmas 'comidos' com timer longo: nao atrapalham"""
        for i in range(3):
            addr = symbols["_ghosts"] + i * 10
            self.m.memory[addr + 6] = 1     # state
            self.m.memory[addr + 7] = 0
            self.m.memory[addr + 8] = 0xFF  # timer
            self.m.memory[addr + 9] = 0x7F

    def colors(self):
        counts = [0, 0, 0, 0]
        for i in range(0x8000, 0x8000 + VRAM):
            b = self.m.memory[i]
            for shift in (6, 4, 2, 0):
                counts[(b >> shift) & 3] += 1
        return counts

    def pixel(self, x, y):
        b = self.m.memory[0x8000 + y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


def save_images(sim, ppm_path, png="preview.png"):
    palette = [(0, 200, 0), (240, 220, 0), (0, 60, 220), (220, 30, 30)]
    with open(ppm_path, "wb") as f:
        f.write(b"P6\n128 %d\n255\n" % SCREEN_H)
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


class Snap:
    def __init__(self, data):
        self.data = data

    def pixel(self, x, y):
        b = self.data[y * 32 + (x >> 2)]
        return (b >> (6 - (x & 3) * 2)) & 3


def capture_best(sim, sec=1.0):
    best = (-1, None)
    for _ in range(int(sec / 0.02)):
        sim.run(0.02)
        c = sim.colors()
        score = c[3] * 2 + c[1]
        if score > best[0]:
            best = (score, bytes(sim.m.memory[0x8000:0x8000 + VRAM]))
    return Snap(best[1])


checks = []


def check(name, ok, detail=""):
    checks.append(ok)
    print(("OK  " if ok else "FALHA"), name, detail)


def start_keyboard(sim):
    sim.run(2)
    sim.press(5, 0x02)              # M comeca (teclado)
    sim.run(1.4)                    # PREPARE (1 s) + primeiros passos


# ---------- cenario 1: titulo, M comeca, comer pontos e mover
sim = Sim()
sim.run(2)
check("video %s (porta 0x80=0x%02X)" % ("GR" if GR else "CG6", VIDEO),
      sim.video_mode == VIDEO,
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
check("tela de titulo desenhada (fundo azul + verde + amarelo)",
      sim.colors()[2] > (4000 if GR else 15000)
      and sim.colors()[0] > (100 if GR else 300)
      and sim.colors()[1] > (100 if GR else 300), str(sim.colors()))
save_images(sim, "/tmp/ghost-title.ppm", PREVIEW_TITLE)
print(PREVIEW_TITLE, "atualizado")

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.6)                        # ainda no PREPARE
check("M comeca no modo teclado",
      sim.var("_control_joystick_mode") == 0 and sim.var("_lives") == 3
      and sim.var("_level_no") == 1
      and sim.var("_pellets_left") == 156,
      "vidas=%d fase=%d pontos=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_pellets_left")))
check("labirinto desenhado (verde + azul + amarelo)",
      sim.colors()[0] > (1000 if GR else 3000)
      and sim.colors()[2] > (3000 if GR else 8000)
      and sim.colors()[1] > (100 if GR else 200), str(sim.colors()))
ghost_spawn = [sim.ent("_ghosts", i)[:2] for i in range(3)]
sim.run(2.6)                        # PREPARE acaba, cacador anda
check("cacador come pontos e pontua",
      sim.var("_pellets_eaten") >= 2 and sim.var("_score") >= 20
      and sim.var("_pellets_left") == 156 - sim.var("_pellets_eaten"),
      "comidos=%d pontos=%d" % (sim.var("_pellets_eaten"),
                                sim.var("_score")))
check("fantasmas sairam do centro",
      any(sim.ent("_ghosts", i)[:2] != ghost_spawn[i]
          for i in range(3)),
      str([sim.ent("_ghosts", i)[:2] for i in range(3)]))
# previa do jogo com os fantasmas na tela (melhor quadro)
save_images(capture_best(sim), PPM, PREVIEW)
print(PREVIEW, "atualizado")
sim.freeze_ghosts()
sim.hold(1, 0x04, 0.2)              # want=cima antes do teleporte
# volta p/ a saida e testa as direcoes sem fantasma no caminho
sim.poke_ent("_player", 0, 7 * TILE_W, MAZE_Y + 17 * TILE_H,
             direction=1)
y0 = sim.ent("_player")[1]
sim.hold(1, 0x04, 1.2)              # Q sobe (modo teclado)
check("Q sobe", sim.ent("_player")[1] <= y0 - (4 if GR else 6),
      "player_y %d -> %d" % (y0, sim.ent("_player")[1]))
y1 = sim.ent("_player")[1]
sim.hold(1, 0x01, 1.2)              # A desce
check("A desce", sim.ent("_player")[1] >= y1 + (4 if GR else 6),
      "player_y %d -> %d" % (y1, sim.ent("_player")[1]))
x0 = sim.ent("_player")[0]
sim.hold(0, 0x04, 1.0)              # P direita (fileira de baixo)
check("P anda p/ a direita",
      sim.ent("_player")[0] >= x0 + (6 if GR else 8),
      "player_x %d -> %d" % (x0, sim.ent("_player")[0]))
x1 = sim.ent("_player")[0]
sim.hold(7, 0x02, 1.4)              # O esquerda
check("O anda p/ a esquerda",
      sim.ent("_player")[0] <= x1 - (6 if GR else 8),
      "player_x %d -> %d" % (x1, sim.ent("_player")[0]))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
check("placar espelhado no modo de jogo (MC_SCOREA)",
      mem[0x123] == sim.var("_score") // 10,
      "MC_SCOREA=%d pontos=%d" % (mem[0x123], sim.var("_score")))

# ---------- cenario 2: lanterna acende e fantasma e comido
sim2 = Sim()
start_keyboard(sim2)
sim2.freeze_ghosts()
# cacador a direita da lanterna (1,3), andando p/ a esquerda
sim2.poke_ent("_player", 0, 2 * TILE_W, MAZE_Y + 3 * TILE_H,
              direction=1)
sim2.run(0.8)
check("lanterna acende (fright) e vale 50",
      sim2.var("_fright_timer") > 0 and sim2.var("_score") >= 50,
      "fright=%d pontos=%d" % (sim2.var("_fright_timer"),
                               sim2.var("_score")))
px, py = sim2.ent("_player")[:2]
sim2.poke_ent("_ghosts", 0, px, py, direction=3, state=0)
sim2.run(0.5)
check("fantasma comido durante a lanterna pontua 200",
      sim2.var("_ghosts_eaten") >= 1 and sim2.var("_score") >= 250
      and sim2.ent("_ghosts", 0)[3] == 1,
      "comidos=%d pontos=%d" % (sim2.var("_ghosts_eaten"),
                                sim2.var("_score")))

# ---------- cenario 3: fantasma pega o cacador, perde vida
sim3 = Sim()
start_keyboard(sim3)
px, py = sim3.ent("_player")[:2]
sim3.poke_ent("_ghosts", 0, px, py, direction=3, state=0)
sim3.run(3.5)                       # morte + banner + PREPARE
check("fantasma sem lanterna tira uma vida",
      sim3.var("_deaths") >= 1 and sim3.var("_lives") == 2,
      "mortes=%d vidas=%d" % (sim3.var("_deaths"),
                              sim3.var("_lives")))

# ---------- cenario 4: limpar o labirinto avanca a fase
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)                       # no PREPARE
sim4.poke("_pellets_left", 1)
sim4.run(5)                         # come 1 ponto, banner, fase 2
check("limpar o labirinto avanca p/ a fase 2",
      sim4.var("_level_no") == 2 and sim4.var("_pellets_left") > 100,
      "fase=%d pontos restantes=%d" % (sim4.var("_level_no"),
                                       sim4.var("_pellets_left")))

# ---------- cenario 5: fogo do joystick comeca (modo joystick)
sim5 = Sim()
sim5.run(2)
sim5.press(1, 0x20)                 # fogo / tecla 9
sim5.run(1.4)
check("fogo comeca no modo joystick",
      sim5.var("_control_joystick_mode") == 1
      and sim5.var("_lives") == 3)
sim5.freeze_ghosts()
sim5.poke_ent("_player", 0, 7 * TILE_W, MAZE_Y + 17 * TILE_H,
              direction=1)
y0 = sim5.ent("_player")[1]
sim5.hold(1, 0x02, 1.2)             # joystick cima
check("joystick cima sobe",
      sim5.ent("_player")[1] <= y0 - (4 if GR else 6),
      "player_y %d -> %d" % (y0, sim5.ent("_player")[1]))
y1 = sim5.ent("_player")[1]
sim5.hold(1, 0x04, 1.2)             # joystick baixo (linha do Q)
check("joystick baixo desce no modo joystick",
      sim5.ent("_player")[1] >= y1 + (4 if GR else 6),
      "player_y %d -> %d" % (y1, sim5.ent("_player")[1]))
x0 = sim5.ent("_player")[0]
sim5.hold(1, 0x08, 1.2)             # joystick esquerda
check("joystick esquerda anda",
      sim5.ent("_player")[0] <= x0 - (6 if GR else 8),
      "player_x %d -> %d" % (x0, sim5.ent("_player")[0]))
x1 = sim5.ent("_player")[0]
sim5.hold(1, 0x10, 1.4)             # joystick direita
check("joystick direita anda",
      sim5.ent("_player")[0] >= x1 + (6 if GR else 8),
      "player_x %d -> %d" % (x1, sim5.ent("_player")[0]))
check("nao travou no joystick (halted=False)", not sim5.m.halted)

ok = all(checks)
print("SMOKE TEST:", "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
