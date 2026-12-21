#!/usr/bin/env python3
"""Smoke test do binario do Lunar Lander num emulador Z80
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
  1. titulo -> M comeca (teclado): gravidade acelera a queda,
     Q (propulsor) freia e consome combustivel, P/O laterais.
  2. pouso plantado devagar sobre a plataforma x2: pontua,
     avanca de fase.
  3. queda rapida plantada: batida, perde modulo.
  4. pouso fora da plataforma devagar: batida.
  5. fogo do joystick comeca (modo joystick): cima propulsor,
     esquerda/direita laterais.
Previews: preview-<modo>.png e preview-title-<modo>.png.
Uso: smoke_z80.py [lunar|lunar-gr]  (modo inferido do nome)
"""
import re
import sys
import z80

BIN = sys.argv[1] if len(sys.argv) > 1 else "lunar"
GR = "-gr" in BIN or (len(sys.argv) > 2 and sys.argv[2] == "gr")
SCREEN_H = 64 if GR else 192
VIDEO_VAL = 0x88 if GR else 0x98
MODE = "gr" if GR else "cg6"
# parametros que mudam com a escala vertical do modo
P = dict(fuel_min=400, grav_gain=3, plant_y=24, plant_vy=12,
         land_dy=13, crash_dy=24, crash_vy=30, off_dy=15) if GR else \
    dict(fuel_min=700, grav_gain=8, plant_y=40, plant_vy=20,
         land_dy=15, crash_dy=40, crash_vy=40, off_dy=24)

symbols = {}
try:
    for line in open(BIN + ".map"):
        mm = re.match(r"(_\w+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if mm:
            symbols[mm.group(1)] = int(mm.group(2), 16)
except OSError:
    pass
for name in ("_ship_x", "_ship_y", "_ship_x16", "_ship_y16",
             "_vel_x", "_vel_y", "_fuel", "_score", "_lives",
             "_level_no", "_landed", "_crashed", "_last_result",
             "_pad_x", "_pad_w", "_pad_mult", "_pad_y",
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


def plant(sim, x, y, vx, vy):
    sim.poke("_ship_x16", x << 4)
    sim.poke("_ship_y16", y << 4)
    sim.poke("_vel_x", vx)
    sim.poke("_vel_y", vy)


# ---------- cenario 1: titulo, M comeca, fisica e controles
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
check("titulo desenhado (ceu azul + solo verde + vermelho)",
      sim.colors()[2] > SCREEN_H * 32 and sim.colors()[0] > SCREEN_H * 4
      and sim.colors()[3] > 50, str(sim.colors()))
save_png(sim, "preview-title-%s.png" % MODE)
print("preview-title-%s.png atualizado" % MODE)

sim.press(5, 0x02)                  # M comeca (teclado)
sim.run(0.5)
check("M comeca no modo teclado",
      sim.var("_control_joystick_mode") == 0
      and sim.var("_lives") == 3 and sim.var("_level_no") == 1
      and sim.var("_fuel") > P["fuel_min"],
      "vidas=%d fase=%d comb=%d" % (sim.var("_lives"),
      sim.var("_level_no"), sim.var("_fuel")))
check("plataformas x2/x3/x5 geradas",
      [sim.var("_pad_mult", i) for i in range(3)] == [2, 3, 5]
      and sim.var("_pad_w", 0) > sim.var("_pad_w", 2),
      str([(sim.var("_pad_x", i), sim.var("_pad_w", i),
            sim.var("_pad_y", i)) for i in range(3)]))
vy0 = sim.var("_vel_y")
sim.run(0.5)
check("gravidade acelera a queda", sim.var("_vel_y") > vy0 + P["grav_gain"],
      "vel_y %d -> %d" % (vy0, sim.var("_vel_y")))
plant(sim, 57, P["plant_y"], 0, P["plant_vy"])
sim.run(0.1)
fuel0 = sim.var("_fuel")
vy1 = sim.var("_vel_y")
sim.hold(1, 0x04, 0.8)              # Q propulsor
check("Q propulsor freia a queda e consome combustivel",
      sim.var("_vel_y") < vy1 and sim.var("_fuel") < fuel0,
      "vel_y %d -> %d comb %d -> %d" % (vy1, sim.var("_vel_y"),
      fuel0, sim.var("_fuel")))
plant(sim, 57, P["plant_y"], 0, 0)
sim.run(0.1)
vx0 = sim.var("_vel_x")
sim.hold(0, 0x04, 0.4)              # P lateral direita
check("P empurra para a direita", sim.var("_vel_x") > vx0 + 4,
      "vel_x %d -> %d" % (vx0, sim.var("_vel_x")))
vx1 = sim.var("_vel_x")
sim.hold(7, 0x02, 0.4)              # O lateral esquerda
check("O empurra para a esquerda", sim.var("_vel_x") < vx1 - 4,
      "vel_x %d -> %d" % (vx1, sim.var("_vel_x")))
check("sem violacao de direcao do AY no jogo",
      sim.direction_violations == 0, str(sim.direction_violations))
check("reg7 reescrito nas varreduras", sim.reg7_writes > 100,
      str(sim.reg7_writes))
check("nao travou (halted=False)", not sim.m.halted)
save_png(sim, "preview-%s.png" % MODE)
print("preview-%s.png atualizado" % MODE)

# ---------- cenario 2: pouso devagar na plataforma x2
sim2 = Sim()
sim2.run(2)
sim2.press(5, 0x02)
sim2.run(0.4)
px = sim2.var("_pad_x", 0) + sim2.var("_pad_w", 0) // 2 - 7
plant(sim2, px, sim2.var("_pad_y", 0) - P["land_dy"], 0, 0)
sim2.run(4)
check("pouso devagar na plataforma pontua e avanca a fase",
      sim2.var("_landed") >= 1 and sim2.var("_score") >= 200
      and sim2.var("_level_no") >= 2,
      "pousos=%d pontos=%d fase=%d" % (sim2.var("_landed"),
      sim2.var("_score"), sim2.var("_level_no")))

# ---------- cenario 3: queda rapida bate
sim3 = Sim()
sim3.run(2)
sim3.press(5, 0x02)
sim3.run(0.4)
px = sim3.var("_pad_x", 0) + sim3.var("_pad_w", 0) // 2 - 7
plant(sim3, px, sim3.var("_pad_y", 0) - P["crash_dy"], 0, P["crash_vy"])
sim3.run(4)
check("queda rapida na plataforma bate e perde modulo",
      sim3.var("_crashed") >= 1 and sim3.var("_lives") <= 2,
      "batidas=%d vidas=%d" % (sim3.var("_crashed"),
                               sim3.var("_lives")))

# ---------- cenario 4: devagar fora da plataforma bate
sim4 = Sim()
sim4.run(2)
sim4.press(5, 0x02)
sim4.run(0.4)
# acha uma coluna longe das tres plataformas
spot = None
for x in range(2, 112):
    if all(x + 11 < sim4.var("_pad_x", i) or
           x + 2 >= sim4.var("_pad_x", i) + sim4.var("_pad_w", i)
           for i in range(3)):
        spot = x
        break
gy = sim4.m.memory[symbols["_ground_y"] + spot + 7] \
    if "_ground_y" in symbols else 150
plant(sim4, spot, gy - P["off_dy"], 0, 5)
sim4.run(4)
check("pouso devagar fora da plataforma bate",
      spot is not None and sim4.var("_crashed") >= 1,
      "x=%s batidas=%d" % (spot, sim4.var("_crashed")))

# ---------- cenario 5: joystick
sim5 = Sim()
sim5.run(2)
sim5.press(1, 0x20)                 # fogo / tecla 9
sim5.run(0.5)
check("fogo comeca no modo joystick",
      sim5.var("_control_joystick_mode") == 1
      and sim5.var("_lives") == 3)
plant(sim5, 57, P["plant_y"], 0, P["plant_vy"])
sim5.run(0.1)
vy0 = sim5.var("_vel_y")
sim5.hold(1, 0x02, 0.8)             # joystick cima
check("joystick cima e o propulsor",
      sim5.var("_vel_y") < vy0 + 4,
      "vel_y %d -> %d" % (vy0, sim5.var("_vel_y")))
plant(sim5, 57, P["plant_y"], 0, 0)
sim5.run(0.1)
vx0 = sim5.var("_vel_x")
sim5.hold(1, 0x10, 0.4)             # joystick direita
check("joystick direita empurra", sim5.var("_vel_x") > vx0 + 4,
      "vel_x %d -> %d" % (vx0, sim5.var("_vel_x")))
vx1 = sim5.var("_vel_x")
sim5.hold(1, 0x08, 0.4)             # joystick esquerda
check("joystick esquerda empurra",
      sim5.var("_vel_x") < vx1 - 4,
      "vel_x %d -> %d" % (vx1, sim5.var("_vel_x")))
check("nao travou no joystick (halted=False)", not sim5.m.halted)

ok = all(checks)
print("SMOKE TEST (%s):" % MODE.upper(), "OK" if ok else "FALHOU",
      "(%d/%d verificacoes)" % (sum(checks), len(checks)))
sys.exit(0 if ok else 1)
