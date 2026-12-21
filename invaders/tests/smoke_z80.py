#!/usr/bin/env python3
"""Smoke test do binario do VZ Invaders num emulador Z80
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
  1. titulo -> M comeca (teclado): formacao completa marcha,
     P/O movem o canhao, M atira.
  2. tiro plantado sob um alienigena: mata e pontua; tiro
     plantado sob o escudo: erode um bloco.
  3. bomba plantada sobre o canhao: perde uma vida.
  4. ultimo alienigena morto: limpa a fase e avanca.
  5. formacao plantada na borda junto a base: desce, alcanca
     a base e acaba o jogo.
  6. fogo do joystick comeca (modo joystick): esquerda/
     direita movem, fogo atira.
  7. bombas lancadas de verdade (spawn natural, sem plantar):
     na fase 1 varias bombas com no maximo 2 simultaneas;
     com 2 ativas fixadas no alto a fase 1 nao lanca outra
     (teto=2) e com level_no=5 lanca alem (teto=4).
     (Regressao do miscompile do sccz80 em
     2 + (level_no > 2) + (level_no > 4), que zerava o
     lancamento de bombas.)
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [invaders|invaders-gr]  (modo pelo nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "invaders"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
# parametros que mudam com a escala vertical do modo
P = dict(rows=4, alien_h=5, shield_y=44, player_y=53) if GR else \
    dict(rows=5, alien_h=7, shield_y=152, player_y=174)
TOTAL = P["rows"] * 8

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_player_x", "_score", "_lives", "_level_no",
             "_aliens_alive", "_aliens_killed", "_shots_fired",
             "_player_hits", "_bombs_spawned",
             "_formation_x", "_formation_y",
             "_formation_steps", "_bullet_active", "_bullet_x",
             "_bullet_y", "_bomb_active", "_bomb_x", "_bomb_y",
             "_alien_mask", "_shield_x", "_shields_destroyed",
             "_game_over", "_level_clears",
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
    sim.poke("_bullet_x", x)
    sim.poke("_bullet_y", y)
    sim.poke("_bullet_active", 1)


# ---------- cenario 1: titulo, M comeca, marcha e controles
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
check("M comeca no modo teclado, formacao completa",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_aliens_alive") == TOTAL,
      "vidas=%d fase=%d alienigenas=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_aliens_alive")))
steps0 = sim.var("_formation_steps")
sim.run(1.5)
check("formacao marcha sozinha",
      sim.var("_formation_steps") > steps0 + 2,
      "passos %d -> %d" % (steps0, sim.var("_formation_steps")))
x0 = sim.var("_player_x")
sim.hold(0, 0x04, 0.4)              # P direita
check("P move o canhao para a direita",
      sim.var("_player_x") > x0 + 8,
      "x %d -> %d" % (x0, sim.var("_player_x")))
x1 = sim.var("_player_x")
sim.hold(7, 0x02, 0.4)              # O esquerda
check("O move o canhao para a esquerda",
      sim.var("_player_x") < x1 - 8,
      "x %d -> %d" % (x1, sim.var("_player_x")))
sim.hold(7, 0x02, 0.15)             # centra no vao entre escudos
for i in range(4):                  # sem bomba no caminho do teste
    sim.poke("_bomb_active", 0, i)
shots0 = sim.var("_shots_fired")
for _ in range(8):                  # M atira (borda de subida)
    sim.hold(5, 0x02, 0.12)
    if sim.var("_shots_fired") > shots0:
        break
    sim.run(0.2)
check("M atira (um tiro por vez)",
      sim.var("_shots_fired") >= shots0 + 1,
      "tiros=%d" % sim.var("_shots_fired"))
sim.run(0.6)                        # espera o tiro sair de cena
for i in range(4):
    sim.poke("_bomb_active", 0, i)
sim.hold(5, 0x02, 0.1)              # tiro em voo para o preview
for _ in range(30):                 # espera fora do redesenho
    fx = sim.var("_formation_x")
    fy = sim.var("_formation_y")
    row_dy = 6 if GR else 13
    if sim.pixel(fx + 4, fy + (P["rows"] - 1) * row_dy + 2) != 2:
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

# ---------- cenario 2: tiro mata alienigena e erode escudo
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
fx = sim2.var("_formation_x")
fy = sim2.var("_formation_y")
plant_bullet(sim2, fx + 4, fy + P["alien_h"] + 3)
sim2.run(0.4)
check("tiro mata alienigena e pontua",
      sim2.var("_aliens_killed") >= 1
      and sim2.var("_aliens_alive") < TOTAL
      and sim2.var("_score") >= 10,
      "mortos=%d vivos=%d pontos=%d" % (sim2.var("_aliens_killed"),
      sim2.var("_aliens_alive"), sim2.var("_score")))
plant_bullet(sim2, sim2.var("_shield_x", 0) + 9,
             P["shield_y"] + (12 if not GR else 8))
sim2.run(0.5)
check("tiro erode bloco do escudo",
      sim2.var("_shields_destroyed") >= 1,
      "blocos=%d" % sim2.var("_shields_destroyed"))

# ---------- cenario 3: bomba acerta o canhao
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
sim3.poke("_bomb_x", sim3.var("_player_x") + 5, 0)
sim3.poke("_bomb_y", P["player_y"] - 7, 0)
sim3.poke("_bomb_active", 1, 0)
sim3.run(3)
check("bomba acerta o canhao e perde vida",
      sim3.var("_player_hits") >= 1 and sim3.var("_lives") == 2,
      "acertos=%d vidas=%d" % (sim3.var("_player_hits"),
                               sim3.var("_lives")))

# ---------- cenario 4: limpar a formacao avanca a fase
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
for r in range(5):
    sim4.poke("_alien_mask", 1 if r == 0 else 0, r)
sim4.poke("_aliens_alive", 1)
plant_bullet(sim4, sim4.var("_formation_x") + 4,
             sim4.var("_formation_y") + P["alien_h"] + 3)
sim4.run(4)
check("matar o ultimo limpa a fase e avanca",
      sim4.var("_level_clears") >= 1
      and sim4.var("_level_no") >= 2
      and sim4.var("_aliens_alive") == TOTAL,
      "limpezas=%d fase=%d vivos=%d" % (sim4.var("_level_clears"),
      sim4.var("_level_no"), sim4.var("_aliens_alive")))

# ---------- cenario 5: formacao alcanca a base
sim5 = Sim()
sim5.run(2)
sim5.press(5, 0x02)
sim5.run(0.4)
# na borda direita e com a base da formacao junto ao canhao:
# o proximo passo vira, desce e alcanca a linha do canhao
sim5.poke("_formation_x", 26)
row_dy = 6 if GR else 13
sim5.poke("_formation_y",
          P["player_y"] - 2 - P["alien_h"] - (P["rows"] - 1) * row_dy)
sim5.run(2)
check("formacao alcanca a base e acaba o jogo",
      sim5.var("_game_over") == 1,
      "game_over=%d form_y=%d" % (sim5.var("_game_over"),
                                  sim5.var("_formation_y")))

# ---------- cenario 6: joystick
sim6 = Sim()
sim6.run(2)
sim6.press(1, 0x20)                 # fogo / tecla 9
sim6.run(0.5)
check("fogo comeca no modo joystick",
      sim6.var("_control_joystick_mode") == 1
      and sim6.var("_lives") == 3)
x0 = sim6.var("_player_x")
sim6.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita move", sim6.var("_player_x") > x0 + 8,
      "x %d -> %d" % (x0, sim6.var("_player_x")))
x1 = sim6.var("_player_x")
sim6.hold(1, 0x08, 0.4)             # joystick esquerda
check("joystick esquerda move", sim6.var("_player_x") < x1 - 8,
      "x %d -> %d" % (x1, sim6.var("_player_x")))
sim6.hold(1, 0x20, 0.2)             # fogo atira
check("fogo do joystick atira", sim6.var("_shots_fired") >= 1,
      "tiros=%d" % sim6.var("_shots_fired"))
check("nao travou no joystick (halted=False)", not sim6.m.halted)

# ---------- cenario 7: bombas lancadas (spawn natural)
# Sem plantar bomba nenhuma: observa bomb_active/bombs_spawned
# durante a partida. Vidas reforcadas so para a observacao nao
# acabar em game over; o lancamento e o do jogo.
def observe_bombs(sim, seconds, pin_y=None):
    # pin_y: mantem as bombas ativas nessa altura (nao morrem
    # no escudo/solo), para provar o teto de simultaneas
    max_sim = 0
    for _ in range(int(seconds / 0.05)):
        sim.run(0.05)
        active = 0
        for i in range(4):
            if sim.var("_bomb_active", i):
                active += 1
                if pin_y is not None:
                    sim.poke("_bomb_y", pin_y, i)
        max_sim = max(max_sim, active)
    return max_sim


sim7 = Sim()
sim7.run(2)
sim7.press(5, 0x02)
sim7.run(0.5)
sim7.poke("_lives", 9)
max1 = observe_bombs(sim7, 15)
spawned1 = sim7.var("_bombs_spawned")
check("bombas lancadas na fase 1 (teto 2 simultaneas)",
      spawned1 >= 4 and 1 <= max1 <= 2,
      "lancadas=%d max_simultaneas=%d em 15s"
      % (spawned1, max1))
# teto exato: com 2 bombas ativas fixadas no alto, a fase 1
# nao lanca nenhuma nova; na fase 5 (teto 4) lanca as outras
pin_y = 14 if GR else 30
for i in range(4):
    sim7.poke("_bomb_active", 1 if i < 2 else 0, i)
    sim7.poke("_bomb_x", 20 + i * 30, i)
    sim7.poke("_bomb_y", pin_y, i)
spawned_cap = sim7.var("_bombs_spawned")
observe_bombs(sim7, 5, pin_y)
check("fase 1 com 2 ativas nao lanca outra (teto=2)",
      sim7.var("_bombs_spawned") == spawned_cap,
      "lancadas=%d (antes %d) em +5s"
      % (sim7.var("_bombs_spawned"), spawned_cap))
sim7.poke("_level_no", 5)           # teto sobe para 4
max5 = observe_bombs(sim7, 8, pin_y)
check("fase 5 lanca alem das 2 (teto=4)",
      sim7.var("_bombs_spawned") >= spawned_cap + 2
      and max5 >= 3,
      "lancadas=%d max_simultaneas=%d em +8s"
      % (sim7.var("_bombs_spawned"), max5))
check("nao travou lancando bombas (halted=False)",
      not sim7.m.halted)

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
