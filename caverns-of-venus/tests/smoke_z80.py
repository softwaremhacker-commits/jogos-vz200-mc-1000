#!/usr/bin/env python3
"""Smoke test do binario do Caverns of Venus num emulador Z80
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
  1. titulo -> M comeca (teclado): caverna rola (distancia),
     Q empurra para cima, A desce, O/P lados, M e espaco
     atiram, nivel avanca ao completar a distancia.
  2. galao de combustivel e tesouro plantados na nave:
     coletados, pontuam e reabastecem.
  3. pedregulho e morcego plantados na linha de tiro:
     destruidos a tiro.
  4. combustivel zerado: out_of_fuel, cai mesmo segurando Q.
  5. descer ate o chao e subir ate o teto: batida, perde nave.
  6. fogo do joystick comeca (modo joystick): direcoes voam,
     fogo atira.
  7. voo automatico de 20 s (empuxo quando abaixo do meio da
     caverna, atirando): distancia avanca sem travar.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [caverns|caverns-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "caverns"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
P = dict(fuel_run=0.5) if GR else dict(fuel_run=1.0)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_ship_x", "_ship_y", "_ship_x16", "_ship_y16",
             "_ship_vy16", "_fuel", "_score", "_lives", "_sector",
             "_distance", "_sector_dist", "_crashed",
             "_treasures_collected", "_fuel_collected",
             "_obstacles_destroyed", "_enemies_destroyed",
             "_shots_fired", "_out_of_fuel",
             "_pick_x", "_pick_y", "_pick_type", "_pick_alive",
             "_obs_x", "_obs_y", "_obs_h", "_obs_kind",
             "_obs_alive", "_en_x", "_en_y", "_en_alive",
             "_en_base_y", "_ground_y", "_ceil_y",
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

    def ceil_at(self, x):
        return self.m.memory[symbols["_ceil_y"] + x]

    def ground_at(self, x):
        return self.m.memory[symbols["_ground_y"] + x]

    def mid_y(self):
        x = min(120, self.var("_ship_x") + 7)
        return (self.ceil_at(x) + self.ground_at(x)) // 2 - 4

    def center_ship(self):
        for i in range(4):          # sem obstaculo no teste
            self.poke("_obs_alive", 0, i)
        for i in range(3):
            self.poke("_en_alive", 0, i)
        self.poke("_ship_y16", self.mid_y() << 4)
        self.poke("_ship_vy16", 0)
        self.run(0.25)              # ship_y atualizado no quadro
        self.poke("_ship_vy16", 0)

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


def start_keyboard():
    sim = Sim()
    sim.run(2)
    sim.press(5, 0x02)              # M comeca (teclado)
    sim.run(0.5)
    return sim


# ---------- cenario 1: titulo, M comeca, voo, tiro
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
check("titulo desenhado (interior azul + paredes verdes + vermelho)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > SCREEN_H * 2
      and sim.colors()[3] > 50, str(sim.colors()))
save_png(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.8)
check("M comeca no modo teclado",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_sector") == 1
      and sim.var("_fuel") > 600,
      "vidas=%d nivel=%d comb=%d" % (sim.var("_lives"),
      sim.var("_sector"), sim.var("_fuel")))
check("caverna rola (distancia avanca)",
      sim.var("_distance") >= 8, "dist=%d" % sim.var("_distance"))
check("coletaveis iniciais (galao + tesouro)",
      sim.var("_pick_alive", 0) == 1 and sim.var("_pick_type", 0) == 1
      and sim.var("_pick_alive", 1) == 1
      and sim.var("_pick_type", 1) == 2,
      "tipo0=%d x0=%d tipo1=%d x1=%d" % (sim.var("_pick_type", 0),
      sim.var("_pick_x", 0), sim.var("_pick_type", 1),
      sim.var("_pick_x", 1)))
check("teto acima do chao em toda a tela",
      all(sim.ceil_at(x) < sim.ground_at(x) - 16
          for x in range(128)))
for _ in range(600):                # espera nave+galao desenhados
    if (sim.pixel(sim.var("_ship_x") + 4, sim.var("_ship_y") + 3) == 1
            and sim.pixel(sim.var("_ship_x") + 7,
                          sim.var("_ship_y") + 3) == 2
            and sim.pixel(sim.var("_ship_x") + 12,
                          sim.var("_ship_y") + 3) == 3
            and sim.pixel(sim.var("_pick_x", 0) + 1,
                          sim.var("_pick_y", 0) + 5) == 3
            and sim.pixel(sim.var("_pick_x", 0) + 8,
                          sim.var("_pick_y", 0) + 5) == 3):
        break
    sim.pressed[1] = 0x04 if sim.var("_ship_y") > sim.mid_y() else 0
    sim.run(0.005)
sim.pressed[1] = 0
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)

sim.center_ship()
y0 = sim.var("_ship_y")
sim.hold(1, 0x04, 0.5)              # Q empurra para cima
check("Q empurra para cima (vence a gravidade)",
      sim.var("_ship_y") < y0 - 4,
      "y %d -> %d" % (y0, sim.var("_ship_y")))
sim.center_ship()
y1 = sim.var("_ship_y")
sim.hold(1, 0x01, 0.5)              # A desce
check("A desce", sim.var("_ship_y") > y1 + 6,
      "y %d -> %d" % (y1, sim.var("_ship_y")))
sim.center_ship()
x0 = sim.var("_ship_x")
sim.hold(0, 0x04, 0.6)              # P direita
check("P voa para a direita", sim.var("_ship_x") > x0 + 6,
      "x %d -> %d" % (x0, sim.var("_ship_x")))
x1 = sim.var("_ship_x")
sim.center_ship()
sim.hold(7, 0x02, 0.6)              # O esquerda
check("O voa para a esquerda", sim.var("_ship_x") < x1 - 6,
      "x %d -> %d" % (x1, sim.var("_ship_x")))
sim.center_ship()
sim.hold(5, 0x02, 0.4)              # M atira
check("M atira", sim.var("_shots_fired") >= 1,
      "tiros=%d" % sim.var("_shots_fired"))
shots0 = sim.var("_shots_fired")
sim.center_ship()
sim.hold(4, 0x08, 0.4)              # espaco tambem atira
check("espaco atira", sim.var("_shots_fired") > shots0,
      "tiros=%d" % sim.var("_shots_fired"))
sim.center_ship()
sim.poke("_sector_dist", 1016)
score0 = sim.var("_score")
for _ in range(5):                  # espera mantendo altitude
    sim.hold(1, 0x04, 0.15)
    sim.run(0.15)
check("completar a distancia avanca o nivel com bonus",
      sim.var("_sector") >= 2 and sim.var("_score") >= score0 + 500,
      "nivel=%d pontos %d -> %d" % (sim.var("_sector"), score0,
                                    sim.var("_score")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)

# ---------- cenario 2: coletar galao e tesouro
sim2 = start_keyboard()
sim2.center_ship()
sim2.poke("_pick_alive", 1, 0)
sim2.poke("_pick_type", 1, 0)       # galao
sim2.poke("_pick_x", sim2.var("_ship_x") + 2, 0)
sim2.poke("_pick_y", sim2.var("_ship_y") - 1, 0)
fuel0 = sim2.var("_fuel")
sim2.run(0.4)
check("coletar galao pontua e reabastece",
      sim2.var("_fuel_collected") >= 1
      and sim2.var("_score") >= 50
      and sim2.var("_fuel") > fuel0 + 150,
      "galoes=%d pontos=%d comb %d -> %d" %
      (sim2.var("_fuel_collected"), sim2.var("_score"), fuel0,
       sim2.var("_fuel")))
sim2.center_ship()
sim2.poke("_pick_alive", 1, 1)
sim2.poke("_pick_type", 2, 1)       # tesouro
sim2.poke("_pick_x", sim2.var("_ship_x") + 2, 1)
sim2.poke("_pick_y", sim2.var("_ship_y") - 1, 1)
sim2.run(0.4)
check("coletar tesouro pontua 200",
      sim2.var("_treasures_collected") >= 1
      and sim2.var("_score") >= 250,
      "tesouros=%d pontos=%d" % (sim2.var("_treasures_collected"),
                                 sim2.var("_score")))

# ---------- cenario 3: tiro destroi pedregulho e morcego
sim3 = start_keyboard()
sim3.center_ship()
sim3.poke("_obs_alive", 1, 0)
sim3.poke("_obs_kind", 2, 0)        # pedregulho solto
sim3.poke("_obs_x", 64, 0)
sim3.poke("_obs_y", sim3.var("_ship_y") - 2, 0)
sim3.poke("_obs_h", 10, 0)
sim3.hold(5, 0x02, 0.8)             # M atira no pedregulho
check("tiro destroi pedregulho",
      sim3.var("_obstacles_destroyed") >= 1
      and sim3.var("_score") >= 50,
      "obstaculos=%d pontos=%d" % (sim3.var("_obstacles_destroyed"),
                                   sim3.var("_score")))
sim3.center_ship()
sim3.poke("_en_alive", 1, 0)
sim3.poke("_en_x", 64, 0)
sim3.poke("_en_base_y", sim3.var("_ship_y"), 0)
sim3.poke("_en_y", sim3.var("_ship_y"), 0)
sim3.hold(5, 0x02, 0.8)
check("tiro abate morcego",
      sim3.var("_enemies_destroyed") >= 1,
      "morcegos=%d pontos=%d" % (sim3.var("_enemies_destroyed"),
                                 sim3.var("_score")))

# ---------- cenario 4: sem combustivel, cai mesmo com Q
sim4 = start_keyboard()
sim4.poke("_ship_y16",
          (sim4.ceil_at(sim4.var("_ship_x") + 7) + 8) << 4)
sim4.poke("_ship_vy16", 0)
sim4.run(0.25)
y0 = sim4.var("_ship_y")
sim4.poke("_fuel", 5)
sim4.run(P["fuel_run"])
check("combustivel zerado: sem empuxo e caindo",
      sim4.var("_out_of_fuel") == 1
      and sim4.var("_ship_y") > y0 + 1,
      "y %d -> %d comb=%d" % (y0, sim4.var("_ship_y"),
                              sim4.var("_fuel")))
y1 = sim4.var("_ship_y")
sim4.hold(1, 0x04, 0.5)             # Q sem combustivel nao sobe
check("Q sem combustivel nao vence a gravidade",
      sim4.var("_ship_y") > y1,
      "y %d -> %d" % (y1, sim4.var("_ship_y")))

# ---------- cenario 5: chao e teto fatais
sim5 = start_keyboard()
sim5.hold(1, 0x01, 3.5)             # A segurado ate o chao
sim5.run(0.5)
check("encostar no chao destroi a nave",
      sim5.var("_crashed") >= 1 and sim5.var("_lives") <= 2,
      "batidas=%d vidas=%d" % (sim5.var("_crashed"),
                               sim5.var("_lives")))
sim5b = start_keyboard()
sim5b.hold(1, 0x04, 3.5)            # Q segurado ate o teto
sim5b.run(0.5)
check("encostar no teto destroi a nave",
      sim5b.var("_crashed") >= 1 and sim5b.var("_lives") <= 2,
      "batidas=%d vidas=%d" % (sim5b.var("_crashed"),
                               sim5b.var("_lives")))

# ---------- cenario 6: joystick
sim6 = Sim()
sim6.run(2)
sim6.press(1, 0x20)                 # fogo / tecla 9
sim6.run(0.5)
check("fogo comeca no modo joystick",
      sim6.var("_control_joystick_mode") == 1
      and sim6.var("_lives") == 3)
sim6.center_ship()
y0 = sim6.var("_ship_y")
sim6.hold(1, 0x02, 0.5)             # joystick cima
check("joystick cima empurra para cima",
      sim6.var("_ship_y") < y0 - 4,
      "y %d -> %d" % (y0, sim6.var("_ship_y")))
sim6.center_ship()
y1 = sim6.var("_ship_y")
sim6.hold(1, 0x04, 0.5)             # joystick baixo (Q)
check("joystick baixo desce", sim6.var("_ship_y") > y1 + 6,
      "y %d -> %d" % (y1, sim6.var("_ship_y")))
x0 = sim6.var("_ship_x")
sim6.hold(1, 0x10, 0.6)             # joystick direita
check("joystick direita voa", sim6.var("_ship_x") > x0 + 6,
      "x %d -> %d" % (x0, sim6.var("_ship_x")))
x1 = sim6.var("_ship_x")
sim6.center_ship()
sim6.hold(1, 0x08, 0.6)             # joystick esquerda
check("joystick esquerda voa", sim6.var("_ship_x") < x1 - 6,
      "x %d -> %d" % (x1, sim6.var("_ship_x")))
sim6.center_ship()
sim6.hold(1, 0x20, 0.6)             # fogo atira
check("fogo do joystick atira",
      sim6.var("_shots_fired") >= 1,
      "tiros=%d" % sim6.var("_shots_fired"))
check("nao travou no joystick (halted=False)", not sim6.m.halted)

# ---------- cenario 7: voo automatico de 20 s
sim7 = start_keyboard()
for _ in range(200):
    sim7.pressed[5] = 0x02          # M: atirando sempre
    sim7.pressed[1] = 0x04 if sim7.var("_ship_y") > sim7.mid_y() else 0
    sim7.run(0.1)
sim7.pressed[5] = 0
sim7.pressed[1] = 0
check("voo automatico de 20 s avanca sem travar",
      sim7.var("_distance") >= 340 and not sim7.m.halted
      and sim7.direction_violations == 0,
      "dist=%d nivel=%d pontos=%d vidas=%d batidas=%d "
      "tesouros=%d galoes=%d obstaculos=%d morcegos=%d" %
      (sim7.var("_distance"), sim7.var("_sector"),
       sim7.var("_score"), sim7.var("_lives"),
       sim7.var("_crashed"), sim7.var("_treasures_collected"),
       sim7.var("_fuel_collected"),
       sim7.var("_obstacles_destroyed"),
       sim7.var("_enemies_destroyed")))

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
