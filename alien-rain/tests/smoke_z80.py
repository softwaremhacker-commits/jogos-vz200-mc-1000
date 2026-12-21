#!/usr/bin/env python3
"""Smoke test do binario do Alien Rain num emulador Z80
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
  1. titulo -> M comeca (teclado): cidade inteira, discos
     cruzando, P/O movem o canhao, M atira.
  2. tiro plantado sob um disco: derruba e pontua; tiro sob
     uma bomba: intercepta; tiro sob um alienigena de
     paraquedas: derruba.
  3. bomba plantada sobre um predio: destroi um andar.
  4. bomba plantada sobre o canhao: perde uma vida.
  5. cota da fase fechada: limpa a fase, avanca e repara
     um andar de cada predio.
  6. ultimo predio cai: a cidade acabou, fim de jogo.
  7. fogo do joystick comeca (modo joystick): esquerda/
     direita movem, fogo atira.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [rain|rain-gr]  (modo pelo nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "rain"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
# parametros que mudam com a escala vertical do modo
P = dict(player_y=53, ground=60, seg_h=4, saucer_h=5,
         bomb_h=5, lane0=14, mid=34) if GR else \
    dict(player_y=174, ground=184, seg_h=7, saucer_h=7,
         bomb_h=6, lane0=20, mid=100)
CITY_HP = 4 + 5 + 3 + 5 + 4 + 3

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_player_x", "_score", "_lives", "_level_no",
             "_level_quota", "_targets_killed",
             "_saucers_killed", "_pods_killed",
             "_bombs_intercepted", "_city_damage",
             "_shots_fired", "_player_hits",
             "_bullet_active", "_bullet_x", "_bullet_y",
             "_bomb_active", "_bomb_x", "_bomb_y",
             "_saucer_active", "_saucer_x", "_saucer_y",
             "_pod_active", "_pod_x", "_pod_y",
             "_building_x", "_building_hp",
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
    sim.poke("_bullet_x", x, 0)
    sim.poke("_bullet_y", y, 0)
    sim.poke("_bullet_active", 1, 0)


def plant_saucer(sim, x=40):
    sim.poke("_saucer_x", x, 0)
    sim.poke("_saucer_y", P["lane0"] + (6 if GR else 18), 0)
    sim.poke("_saucer_active", 1, 0)
    return sim.var("_saucer_y", 0)


def city_hp(sim):
    return sum(sim.var("_building_hp", i) for i in range(6))


# ---------- cenario 1: titulo, M comeca, discos e controles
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
check("M comeca no modo teclado, cidade inteira e discos",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_level_quota") == 12
      and city_hp(sim) == CITY_HP
      and sim.var("_saucer_active", 0) == 1,
      "vidas=%d fase=%d cota=%d andares=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_level_quota"), city_hp(sim)))
sx0 = sim.var("_saucer_x", 0)
sim.run(1.0)
check("disco cruza o topo sozinho",
      sim.var("_saucer_active", 0) == 0
      or abs(sim.var("_saucer_x", 0) - sx0) >= 8,
      "x %d -> %d" % (sx0, sim.var("_saucer_x", 0)))
sim.hold(5, 0x02, 0.1)              # tiro em voo para o preview
sim.run(0.2)
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)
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
shots0 = sim.var("_shots_fired")
for _ in range(8):                  # M atira (borda de subida)
    sim.hold(5, 0x02, 0.12)
    if sim.var("_shots_fired") > shots0:
        break
    sim.run(0.2)
check("M atira", sim.var("_shots_fired") >= shots0 + 1,
      "tiros=%d" % sim.var("_shots_fired"))
sim.run(0.5)
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: tiro derruba disco, bomba e alienigena
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
sy = plant_saucer(sim2)
plant_bullet(sim2, 47, sy + P["saucer_h"] + 8)
sim2.run(0.4)
check("tiro derruba disco e pontua",
      sim2.var("_saucers_killed") >= 1
      and sim2.var("_targets_killed") >= 1
      and sim2.var("_score") >= 50,
      "discos=%d alvos=%d pontos=%d" % (sim2.var("_saucers_killed"),
      sim2.var("_targets_killed"), sim2.var("_score")))
sim2.poke("_bomb_x", 60, 0)
sim2.poke("_bomb_y", P["mid"], 0)
sim2.poke("_bomb_active", 1, 0)
plant_bullet(sim2, 60, P["mid"] + P["bomb_h"] + 8)
sim2.run(0.4)
check("tiro intercepta bomba no ar",
      sim2.var("_bombs_intercepted") >= 1,
      "interceptadas=%d" % sim2.var("_bombs_intercepted"))
sim2.poke("_pod_x", 84, 0)
sim2.poke("_pod_y", P["mid"], 0)
sim2.poke("_pod_active", 1, 0)
plant_bullet(sim2, 87, P["mid"] + (8 if GR else 10) + 8)
sim2.run(0.4)
check("tiro derruba alienigena de paraquedas",
      sim2.var("_pods_killed") >= 1,
      "alienigenas=%d" % sim2.var("_pods_killed"))

# ---------- cenario 3: bomba destroi andar de predio
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
hp0 = sim3.var("_building_hp", 0)
top0 = P["ground"] - hp0 * P["seg_h"]
sim3.poke("_bomb_x", sim3.var("_building_x", 0) + 7, 0)
sim3.poke("_bomb_y", top0 - P["bomb_h"] - 4, 0)
sim3.poke("_bomb_active", 1, 0)
sim3.run(1.0)
check("bomba destroi um andar do predio",
      sim3.var("_building_hp", 0) == hp0 - 1
      and sim3.var("_city_damage") >= 1,
      "andares %d -> %d dano=%d" % (hp0,
      sim3.var("_building_hp", 0), sim3.var("_city_damage")))

# ---------- cenario 4: bomba acerta o canhao
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
sim4.poke("_bomb_x", sim4.var("_player_x") + 5, 0)
sim4.poke("_bomb_y", P["player_y"] - 10, 0)
sim4.poke("_bomb_active", 1, 0)
sim4.run(3)
check("bomba acerta o canhao e perde vida",
      sim4.var("_player_hits") >= 1 and sim4.var("_lives") == 2,
      "acertos=%d vidas=%d" % (sim4.var("_player_hits"),
                               sim4.var("_lives")))

# ---------- cenario 5: fechar a cota limpa a fase e repara
sim5 = Sim()
sim5.run(2)
sim5.press(5, 0x02)
sim5.run(0.4)
sim5.poke("_building_hp", 2, 0)     # predio danificado
sim5.poke("_targets_killed", sim5.var("_level_quota") - 1)
sy = plant_saucer(sim5)
plant_bullet(sim5, 47, sy + P["saucer_h"] + 8)
sim5.run(4)
check("fechar a cota limpa a fase, avanca e repara predio",
      sim5.var("_level_clears") >= 1
      and sim5.var("_level_no") >= 2
      and sim5.var("_targets_killed") == 0
      and sim5.var("_building_hp", 0) == 3,
      "limpezas=%d fase=%d alvos=%d predio0=%d" % (
      sim5.var("_level_clears"), sim5.var("_level_no"),
      sim5.var("_targets_killed"), sim5.var("_building_hp", 0)))

# ---------- cenario 6: ultimo predio cai, cidade acabou
sim6 = Sim()
sim6.run(2)
sim6.press(5, 0x02)
sim6.run(0.4)
for i in range(6):
    sim6.poke("_building_hp", 1 if i == 0 else 0, i)
top0 = P["ground"] - P["seg_h"]
sim6.poke("_bomb_x", sim6.var("_building_x", 0) + 7, 0)
sim6.poke("_bomb_y", top0 - P["bomb_h"] - 4, 0)
sim6.poke("_bomb_active", 1, 0)
sim6.run(4)
check("ultimo predio cai e acaba o jogo",
      sim6.var("_game_over") == 1 and city_hp(sim6) == 0,
      "game_over=%d andares=%d" % (sim6.var("_game_over"),
                                   city_hp(sim6)))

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
