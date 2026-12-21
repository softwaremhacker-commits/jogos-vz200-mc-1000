#!/usr/bin/env python3
"""Smoke test do binario do Base Defender num emulador Z80
generico (sem BIOS): carrega em 0x0100, entra em 0x0200
(modo gaming/TLOAD do z88dk), simula AY-3-8910 e porta 0x80,
dispara a IRQ de 368 Hz e confere a VRAM CG6 128x192 ou
GR 128x64. Variaveis lidas pelos enderecos do .map (-m);
arrays unsigned char (base_hp, enemy_active/type,
missile/explosion_active, explosion_r) sao lidos/escritos
byte a byte.

A simulacao do AY impoe a direcao do reg7, comecando com
reg7=0xFF (errada de proposito): o latch de linha (reg14) so
vale com IOA saida e a matriz (reg15) so le com IOB entrada.

Matriz (bits ativos em 0):
  Y1 (0xFD): A=01 I/joy-cima=02 Q/joy-baixo=04 Y/joy-esq=08
             1/joy-dir=10 9/fogo=20
  Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
  Y4 (0xEF): espaco=08

Cenarios, cada um numa maquina fresca:
  1. titulo -> M comeca (teclado): inimigos surgem, mira
     move com O/P/Q/A, missel plantado na mira destroi
     bombardeiro plantado (+100), bomba plantada danifica
     instalacao, bomba na bateria a avaria, cota cumprida
     encerra a onda com bonus e reparo, onda 2 comeca.
  2. fogo do joystick comeca (modo joystick): direita e
     cima movem a mira e fogo dispara.
  3. todas as instalacoes destruidas: fim de jogo e volta
     ao titulo.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [base|base-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "base"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
GROUND_Y = 56 if GR else 178
INST_H = 8 if GR else 16
CROSS_Y0 = 34 if GR else 96

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_score", "_wave", "_bases_alive", "_base_hp",
             "_cross_x", "_cross_y", "_quota", "_spawned_count",
             "_enemies_active", "_enemies_destroyed",
             "_missiles_fired", "_bases_lost", "_waves_cleared",
             "_cannon_disabled", "_enemy_active", "_enemy_type",
             "_enemy_x", "_enemy_y", "_enemy_x16", "_enemy_y16",
             "_enemy_vx16", "_enemy_vy16", "_missile_active",
             "_explosion_active", "_explosion_x", "_explosion_y",
             "_explosion_r", "_explosion_phase", "_spawn_timer",
             "_game_state", "_control_joystick_mode", "_ticks"):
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

    def var_b(self, name, idx=0):
        return self.m.memory[symbols[name] + idx]

    def poke_b(self, name, value, idx=0):
        self.m.memory[symbols[name] + idx] = value & 0xFF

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
    # captura o quadro com mais vermelho+amarelo (objetos e
    # bola de fogo completos, nao o meio do apagar/redesenhar)
    best = None
    best_red = -1
    for _ in range(int(sec / 0.003)):
        sim.run(0.003)
        red = sim.colors()[3] + sim.colors()[1]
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


def plant_enemy(sim, slot, etype, x, y, vy=16):
    sim.poke_b("_enemy_active", 1, slot)
    sim.poke_b("_enemy_type", etype, slot)
    sim.poke("_enemy_x", x, slot)
    sim.poke("_enemy_y", y, slot)
    sim.poke("_enemy_x16", x << 4, slot)
    sim.poke("_enemy_y16", y << 4, slot)
    sim.poke("_enemy_vx16", 0, slot)
    sim.poke("_enemy_vy16", vy, slot)


def clear_enemies(sim):
    for i in range(6):
        sim.poke_b("_enemy_active", 0, i)


# ---------- cenario 1: titulo, M comeca, mira, abate, onda
sim = Sim()
sim.run(2.0)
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
check("titulo desenhado (ceu azul + solo verde + instalacoes)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > 100
      and sim.colors()[3] > 100, str(sim.colors()))
check("estado titulo", sim.var("_game_state") == 0,
      str(sim.var("_game_state")))
save_png_best(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado, onda 1, 6 instalacoes",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_game_state") == 1
      and sim.var("_wave") == 1
      and sim.var("_bases_alive") == 6
      and sim.var("_cross_x") == 64
      and sim.var("_cross_y") == CROSS_Y0,
      "onda=%d bases=%d mira=%d,%d" % (sim.var("_wave"),
      sim.var("_bases_alive"), sim.var("_cross_x"),
      sim.var("_cross_y")))
sim.run(2.0)
check("inimigos surgem na onda",
      sim.var("_spawned_count") >= 1,
      "surgidos=%d ativos=%d" % (sim.var("_spawned_count"),
      sim.var("_enemies_active")))
# congela o spawn para os testes plantados
sim.poke("_spawn_timer", 10000)
clear_enemies(sim)
x0 = sim.var("_cross_x")
sim.hold(0, 0x04, 0.4)              # P: mira p/ direita
check("P move a mira para a direita",
      sim.var("_cross_x") > x0 + 4,
      "%d -> %d" % (x0, sim.var("_cross_x")))
x0 = sim.var("_cross_x")
sim.hold(7, 0x02, 0.4)              # O: mira p/ esquerda
check("O move a mira para a esquerda",
      sim.var("_cross_x") < x0 - 4,
      "%d -> %d" % (x0, sim.var("_cross_x")))
y0 = sim.var("_cross_y")
sim.hold(1, 0x04, 0.4)              # Q: mira p/ cima (teclado)
check("Q move a mira para cima no teclado",
      sim.var("_cross_y") < y0 - 4,
      "%d -> %d" % (y0, sim.var("_cross_y")))
y0 = sim.var("_cross_y")
sim.hold(1, 0x01, 0.4)              # A: mira p/ baixo
check("A move a mira para baixo",
      sim.var("_cross_y") > y0 + 4,
      "%d -> %d" % (y0, sim.var("_cross_y")))
# bombardeiro plantado no centro da mira: disparo abate
sim.poke("_cross_x", 64)
sim.poke("_cross_y", CROSS_Y0)
clear_enemies(sim)
plant_enemy(sim, 0, 0, 58, CROSS_Y0 - 3, vy=8)
s0 = sim.var("_score")
sim.press(5, 0x02)                  # M dispara
sim.run(2.0)
check("missel explode na mira e abate bombardeiro (+100)",
      sim.var("_missiles_fired") >= 1
      and sim.var("_enemies_destroyed") >= 1
      and sim.var("_score") >= s0 + 100,
      "disparos=%d abates=%d pontos %d -> %d" % (
      sim.var("_missiles_fired"), sim.var("_enemies_destroyed"),
      s0, sim.var("_score")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
# bomba plantada sobre a instalacao 0 danifica
clear_enemies(sim)
sim.run(0.6)                        # explosao anterior apaga
hp0 = sim.var_b("_base_hp", 0)
plant_enemy(sim, 1, 1, 8, GROUND_Y - INST_H - 3, vy=24)
sim.run(1.0)
check("bomba que alcanca a instalacao danifica (hp 2->1)",
      hp0 == 2 and sim.var_b("_base_hp", 0) == 1
      and sim.var("_bases_alive") == 6,
      "hp %d -> %d bases=%d" % (hp0, sim.var_b("_base_hp", 0),
      sim.var("_bases_alive")))
# bomba plantada sobre a bateria a avaria
clear_enemies(sim)
sim.run(0.6)
plant_enemy(sim, 2, 1, 63, GROUND_Y - INST_H - 3, vy=24)
sim.run(0.8)
check("bomba na bateria a avaria por um tempo",
      sim.var("_cannon_disabled") > 0,
      "avaria=%d pontos=%d abates=%d ativo=%d y=%d" % (
      sim.var("_cannon_disabled"), sim.var("_score"),
      sim.var("_enemies_destroyed"), sim.var_b("_enemy_active", 2),
      sim.var("_enemy_y", 2)))
# cota cumprida: onda encerra com bonus e reparo
clear_enemies(sim)
sim.poke("_spawned_count", sim.var("_quota"))
s0 = sim.var("_score")
sim.run(4.5)
check("onda defendida: bonus, reparo e onda 2",
      sim.var("_waves_cleared") >= 1
      and sim.var("_wave") >= 2
      and sim.var("_score") > s0
      and sim.var_b("_base_hp", 0) == 2
      and sim.var("_game_state") == 1,
      "ondas=%d onda=%d pontos %d -> %d hp0=%d" % (
      sim.var("_waves_cleared"), sim.var("_wave"), s0,
      sim.var("_score"), sim.var_b("_base_hp", 0)))

# cena do preview: partida com inimigos e explosao
simp = Sim()
simp.run(2.0)
simp.press(5, 0x02)
simp.run(1.5)
simp.poke("_spawn_timer", 10000)
clear_enemies(simp)
if GR:
    plant_enemy(simp, 0, 0, 18, 20, vy=8)
    plant_enemy(simp, 1, 1, 96, 30, vy=8)
    plant_enemy(simp, 2, 2, 108, 18, vy=8)
    plant_enemy(simp, 3, 0, 76, 16, vy=8)
    exp_x, exp_y = 44, 28
else:
    plant_enemy(simp, 0, 0, 22, 70, vy=8)
    plant_enemy(simp, 1, 1, 92, 84, vy=8)
    plant_enemy(simp, 2, 2, 104, 62, vy=8)
    plant_enemy(simp, 3, 0, 70, 52, vy=8)
    exp_x, exp_y = 44, 80
simp.poke("_score", 1250)
simp.poke("_spawned_count", 6)
simp.poke_b("_explosion_active", 1, 0)
simp.poke("_explosion_x", exp_x, 0)
simp.poke("_explosion_y", exp_y, 0)
simp.poke_b("_explosion_r", 6, 0)
simp.poke("_explosion_phase", 1, 0)
save_png_best(simp, "preview-%s.png" % MODE, sec=0.6)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: joystick
sim3 = Sim()
sim3.run(2.0)
sim3.press(1, 0x20)                 # fogo / tecla 9
sim3.run(0.4)
check("fogo comeca no modo joystick",
      sim3.var("_control_joystick_mode") == 1
      and sim3.var("_game_state") == 1
      and sim3.var("_bases_alive") == 6)
x0 = sim3.var("_cross_x")
sim3.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita move a mira",
      sim3.var("_cross_x") > x0 + 4,
      "%d -> %d" % (x0, sim3.var("_cross_x")))
y0 = sim3.var("_cross_y")
sim3.hold(1, 0x02, 0.4)             # joystick cima
check("joystick cima move a mira",
      sim3.var("_cross_y") < y0 - 4,
      "%d -> %d" % (y0, sim3.var("_cross_y")))
sim3.run(0.2)
f0 = sim3.var("_missiles_fired")
sim3.hold(1, 0x20, 0.4)             # fogo dispara
check("fogo do joystick dispara missel",
      sim3.var("_missiles_fired") > f0,
      "disparos %d -> %d" % (f0, sim3.var("_missiles_fired")))
check("nao travou no joystick (halted=False)", not sim3.m.halted)

# ---------- cenario 3: base destruida, fim de jogo
sim4 = Sim()
sim4.run(2.0)
sim4.press(5, 0x02)
sim4.run(0.4)
for i in range(6):
    sim4.poke_b("_base_hp", 0, i)
sim4.run(3.4)
check("sem instalacoes e fim de jogo",
      sim4.var("_bases_alive") == 0 and sim4.var("_game_state") == 3,
      "bases=%d estado=%d" % (sim4.var("_bases_alive"),
                              sim4.var("_game_state")))
sim4.press(5, 0x02)                 # M volta
sim4.run(0.4)
check("fogo no fim de jogo volta ao titulo",
      sim4.var("_game_state") == 0, str(sim4.var("_game_state")))

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
