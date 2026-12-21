#!/usr/bin/env python3
"""Smoke test do binario do Attack of the Killer Tomatoes num emulador Z80
generico (sem BIOS): carrega em 0x0100, entra em 0x0200
(modo gaming/TLOAD do z88dk), simula AY-3-8910 e porta 0x80,
dispara a IRQ de 368 Hz e confere a VRAM CG6 128x192.
Variaveis lidas pelos enderecos do .map (-m).

A simulacao do AY impoe a direcao do reg7, comecando com
reg7=0xFF (errada de proposito): o latch de linha (reg14) so
vale com IOA saida e a matriz (reg15) so le com IOB entrada.

Matriz (bits ativos em 0):
  Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
             1/joy-dir=10 9/fogo=20
  Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
  Y4 (0xEF): espaco=08

Cenarios, cada um numa maquina fresca:
  1. titulo -> M comeca (teclado): onda 1 rola sozinha,
     P/O movem o jogador, M atira.
  2. tiro plantado sob tomate gigante: encolhe e pontua;
     sob tomate pequeno: mata e pontua.
  3. semente plantada sobre o jogador: perde uma vida.
  4. ultimo tomate morto: limpa a onda e avanca.
  5. tomate plantado na cidade: destroi uma casa.
  6. ultima casa destruida: fim de jogo.
  7. fogo do joystick comeca (modo joystick): esquerda/
     direita movem, fogo atira.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [tomatoes|tomatoes-gr]  (modo pelo nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "tomatoes"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
# parametros que mudam com a escala vertical do modo
P = dict(city_y=54, player_y=46) if GR else \
    dict(city_y=176, player_y=166)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_player_x", "_score", "_lives", "_level_no",
             "_tomatoes_alive", "_tomatoes_killed", "_shots_fired",
             "_player_hits", "_houses_alive", "_houses_destroyed",
             "_tomato_steps", "_bullet_active", "_bullet_x",
             "_bullet_y", "_seed_active", "_seed_x", "_seed_y",
             "_tomato_active", "_tomato_x", "_tomato_y",
             "_tomato_hp", "_game_over", "_level_clears",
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



def plant_bullet(sim, x, y):
    sim.poke("_bullet_x", x, 0)
    sim.poke("_bullet_y", y, 0)
    sim.poke("_bullet_active", 1, 0)


# ---------- cenario 1: titulo, M comeca, rolamento e controles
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
check("titulo desenhado (fundo azul + verde + vermelho)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > SCREEN_H * 4
      and sim.colors()[3] > 50, str(sim.colors()))
save_png(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado, onda 1 com 5 tomates e 4 casas",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_tomatoes_alive") == 5
      and sim.var("_houses_alive") == 4,
      "vidas=%d onda=%d tomates=%d casas=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_tomatoes_alive"),
      sim.var("_houses_alive")))
steps0 = sim.var("_tomato_steps")
x_tom0 = sim.var("_tomato_x", 0)
sim.run(1.5)
check("tomates rolam sozinhos",
      sim.var("_tomato_steps") > steps0 + 2
      and sim.var("_tomato_x", 0) != x_tom0,
      "passos %d -> %d, x0 %d -> %d" % (steps0,
      sim.var("_tomato_steps"), x_tom0, sim.var("_tomato_x", 0)))
x0 = sim.var("_player_x")
sim.hold(0, 0x04, 0.4)              # P direita
check("P move o jogador para a direita",
      sim.var("_player_x") > x0 + 8,
      "x %d -> %d" % (x0, sim.var("_player_x")))
x1 = sim.var("_player_x")
sim.hold(7, 0x02, 0.4)              # O esquerda
check("O move o jogador para a esquerda",
      sim.var("_player_x") < x1 - 8,
      "x %d -> %d" % (x1, sim.var("_player_x")))
for i in range(3):                  # sem semente no caminho do teste
    sim.poke("_seed_active", 0, i)
shots0 = sim.var("_shots_fired")
for _ in range(8):                  # M atira (borda de subida)
    sim.hold(5, 0x02, 0.12)
    if sim.var("_shots_fired") > shots0:
        break
    sim.run(0.2)
check("M atira (ate 2 tiros por vez)",
      sim.var("_shots_fired") >= shots0 + 1,
      "tiros=%d" % sim.var("_shots_fired"))
sim.run(0.6)                        # espera o tiro sair de cena
for i in range(3):
    sim.poke("_seed_active", 0, i)
sim.hold(5, 0x02, 0.1)              # tiro em voo para o preview
for _ in range(30):                 # espera fora do redesenho
    if sim.colors()[3] > (650 if GR else 1100):
        break
    sim.run(0.07)
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)
sim.run(0.5)
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: tiro encolhe e mata tomate
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
tom_h = 10 if GR else 14
plant_bullet(sim2, sim2.var("_tomato_x", 1) + 4,
             sim2.var("_tomato_y", 1) + tom_h + 3)
sim2.run(0.4)
check("tiro encolhe tomate gigante e pontua 30",
      sim2.var("_tomato_hp", 1) == 2 and sim2.var("_score") >= 30,
      "hp=%d pontos=%d" % (sim2.var("_tomato_hp", 1),
                           sim2.var("_score")))
sim2.poke("_tomato_hp", 1, 0)
plant_bullet(sim2, sim2.var("_tomato_x", 0) + 3,
             sim2.var("_tomato_y", 0) + (7 if GR else 9) + 3)
sim2.run(0.4)
check("tiro mata tomate pequeno e pontua 80",
      sim2.var("_tomatoes_killed") >= 1
      and sim2.var("_tomatoes_alive") < 5
      and sim2.var("_score") >= 110,
      "mortos=%d vivos=%d pontos=%d" % (sim2.var("_tomatoes_killed"),
      sim2.var("_tomatoes_alive"), sim2.var("_score")))

# ---------- cenario 3: semente acerta o jogador
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
sim3.poke("_seed_x", sim3.var("_player_x") + 5, 0)
sim3.poke("_seed_y", P["player_y"] - 7, 0)
sim3.poke("_seed_active", 1, 0)
sim3.run(3)
check("semente acerta o jogador e perde vida",
      sim3.var("_player_hits") >= 1 and sim3.var("_lives") == 2,
      "acertos=%d vidas=%d" % (sim3.var("_player_hits"),
                               sim3.var("_lives")))

# ---------- cenario 4: matar o ultimo limpa a onda
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
for i in range(1, 8):
    sim4.poke("_tomato_active", 0, i)
sim4.poke("_tomatoes_alive", 1)
sim4.poke("_tomato_hp", 1, 0)
plant_bullet(sim4, sim4.var("_tomato_x", 0) + 3,
             sim4.var("_tomato_y", 0) + (7 if GR else 9) + 3)
sim4.run(4)
check("matar o ultimo limpa a onda e avanca (onda 2: 6 tomates)",
      sim4.var("_level_clears") >= 1
      and sim4.var("_level_no") >= 2
      and sim4.var("_tomatoes_alive") == 6,
      "limpezas=%d onda=%d vivos=%d" % (sim4.var("_level_clears"),
      sim4.var("_level_no"), sim4.var("_tomatoes_alive")))

# ---------- cenario 5: tomate alcanca a cidade
sim5 = Sim()
sim5.run(2)
sim5.press(5, 0x02)
sim5.run(0.4)
sim5.poke("_tomato_x", 8, 0)
sim5.poke("_tomato_y", P["city_y"] - 5, 0)
sim5.run(2)
check("tomate na cidade destroi uma casa",
      sim5.var("_houses_alive") == 3
      and sim5.var("_houses_destroyed") >= 1
      and sim5.var("_game_over") == 0,
      "casas=%d destruidas=%d" % (sim5.var("_houses_alive"),
                                  sim5.var("_houses_destroyed")))

# ---------- cenario 6: ultima casa destruida acaba o jogo
sim6 = Sim()
sim6.run(2)
sim6.press(5, 0x02)
sim6.run(0.4)
sim6.poke("_houses_alive", 1)
sim6.poke("_tomato_x", 8, 0)
sim6.poke("_tomato_y", P["city_y"] - 5, 0)
sim6.run(2)
check("sem casas, fim de jogo",
      sim6.var("_game_over") == 1 and sim6.var("_houses_alive") <= 0,
      "game_over=%d casas=%d" % (sim6.var("_game_over"),
                                 sim6.var("_houses_alive")))

# ---------- cenario 7: joystick
sim7 = Sim()
sim7.run(2)
sim7.press(1, 0x20)                 # fogo / tecla 9
sim7.run(0.5)
check("fogo comeca no modo joystick",
      sim7.var("_control_joystick_mode") == 1
      and sim7.var("_lives") == 3)
x0 = sim7.var("_player_x")
sim7.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita move", sim7.var("_player_x") > x0 + 8,
      "x %d -> %d" % (x0, sim7.var("_player_x")))
x1 = sim7.var("_player_x")
sim7.hold(1, 0x08, 0.4)             # joystick esquerda
check("joystick esquerda move", sim7.var("_player_x") < x1 - 8,
      "x %d -> %d" % (x1, sim7.var("_player_x")))
sim7.hold(1, 0x20, 0.2)             # fogo atira
check("fogo do joystick atira", sim7.var("_shots_fired") >= 1,
      "tiros=%d" % sim7.var("_shots_fired"))
check("nao travou no joystick (halted=False)", not sim7.m.halted)

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
