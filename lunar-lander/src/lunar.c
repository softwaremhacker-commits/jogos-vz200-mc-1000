/*
 * LUNAR LANDER MC-1000 - conversao para o CCE MC-1000
 * ---------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Lunar Lander" do catalogo de software
 * do Dick Smith Electronics VZ-200 e as regras genericas do
 * genero pouso lunar (gravidade, propulsor principal e
 * laterais, combustivel limitado, plataformas de pouso de
 * larguras/pontuacoes diferentes, pouso seguro so devagar e
 * na plataforma). Codigo, desenhos, terreno e sons sao
 * originais, escritos do zero em C (z88dk, alvo +mc1000);
 * nenhum codigo ou grafico do programa do VZ-200 foi copiado
 * ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: HUD compacto de duas linhas,
 *    terreno e fisica reescalados (gravidade, propulsor,
 *    limites de pouso e combustivel menores), sem a linha de
 *    mensagens do HUD. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid, testados no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847 CG6 128x192, 4 cores, VRAM direta em 0x8000,
 *    porta 0x80 = 0x98 (CSS=0): 0=verde (solo lunar),
 *    1=amarelo (modulo, estrelas, HUD), 2=azul (ceu),
 *    3=vermelho (plataformas, chama, alertas). O CSS=1 nao
 *    tem azul de verdade para o ceu.
 *  - Desenho incremental: ceu, estrelas e terreno sao
 *    desenhados uma vez por tentativa; o modulo apaga
 *    restaurando o fundo salvo sob ele (save-under) e so e
 *    redesenhado quando muda de pixel ou de chama.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (cima/fogo = propulsor); M/espaco
 *    = teclado (Q ou M/espaco = propulsor, O/P = laterais).
 *    Sem isso Q (mesmo ponto do "baixo" do joystick)
 *    cancelaria o propulsor.
 *
 * Regras (um jogador):
 *  - Gravidade puxa o modulo para baixo; propulsor principal
 *    freia/sobe, laterais corrigem a deriva. Tudo consome
 *    combustivel; sem combustivel, cai.
 *  - Tres plataformas por fase: larga x2, media x3, estreita
 *    x5. Pouso seguro: os dois pes na plataforma, velocidade
 *    vertical e horizontal abaixo do limite (HUD mostra VV e
 *    VH; seguro com VV ate 14 e VH ate 10, em unidades do
 *    mostrador). Fora da plataforma ou rapido demais = batida
 *    e perde um modulo (3 iniciais, extra a cada 5000).
 *  - Pontos do pouso: 100 x multiplicador + combustivel
 *    restante/10 + bonus de suavidade. Fases seguintes:
 *    menos combustivel, gravidade maior, deriva inicial maior
 *    e vento em rajadas a partir da fase 3.
 *  - O modulo fica sempre na vertical (sem rotacao): os
 *    laterais sao propulsores de translacao. E a
 *    simplificacao declarada desta versao.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* solo */
#define COL_YELLOW  1           /* modulo, estrelas, HUD */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* plataformas, chama */

#define SHIP_W      14
#define SHIP_H      14          /* inclui a chama */
#define SAFE_VX     10
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define SAFE_VY     8
#define START_Y     16
#define TERRAIN_BASE 44
#define STAR_RND    26
#define PROF_Y0     48
#define PROF_RND    8
#define PROF_STEP_RND 9
#define PROF_STEP_OFF 4
#define PROF_MIN    42
#define PROF_MAX    60
#define PAD_Y0      46
#define PAD_Y_RND   12
#define FUEL_START  500
#define FUEL_STEP   25
#define FUEL_MIN    320
#define FUEL_DIV    11
#define FUEL_LOW    100
#define THRUST_ACC  2
#define VY_CAP      20
#define VY_UP_CAP   (-14)
#define BANNER_Y    18
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define SAFE_VY     14
#define START_Y     30
#define TERRAIN_BASE 138
#define STAR_RND    104
#define PROF_Y0     150
#define PROF_RND    24
#define PROF_STEP_RND 25
#define PROF_STEP_OFF 12
#define PROF_MIN    138
#define PROF_MAX    182
#define PAD_Y0      146
#define PAD_Y_RND   34
#define FUEL_START  900
#define FUEL_STEP   40
#define FUEL_MIN    550
#define FUEL_DIV    19
#define FUEL_LOW    180
#define THRUST_ACC  4
#define VY_CAP      36
#define VY_UP_CAP   (-24)
#define BANNER_Y    52
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;             /* pixels */
int ship_x16, ship_y16;         /* 1/16 de pixel */
int vel_x, vel_y;               /* 1/16 px por quadro */
int fuel;
int score;
int lives;
int level_no;
int landed;                     /* pousos seguros */
int crashed;                    /* batidas */
int last_result;                /* 0 voando 1 pousou 2 bateu */
int pad_x[3], pad_w[3], pad_mult[3], pad_y[3];
unsigned char ground_y[128];

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;

/* rect_fast em assembly, reaproveitado do Freeway v2 */
#asm
rect_set_pat:
    and 3
    ld b,a
    rlca
    rlca
    or b
    rlca
    rlca
    or b
    rlca
    rlca
    or b
    ld (rect_pat),a
    ret

; span_small: retangulo pequeno com y/h ja validos; recorta so x.
; Entrada: span_x (dw, com sinal), span_y/w/h (db), rect_pat.
span_small:
    ld hl,(span_x)
    bit 7,h
    jr z,span_xok
    ld a,(span_w)
    ld e,a
    ld d,0
    add hl,de
    bit 7,h
    ret nz
    ld a,h
    or l
    ret z
    ld a,l
    ld (span_w),a
    ld hl,0
    ld (span_x),hl
span_xok:
    ld a,(span_x)
    cp 128
    ret nc
    ld b,a
    ld a,(span_w)
    or a
    ret z
    add a,b
    cp 129
    jr c,span_wok
    ld a,128
    sub b
    ld (span_w),a
span_wok:
    ld a,(span_x)
    ld b,a
    ld a,(span_w)
    add a,b
    dec a
    ld (span_x2),a
    ld a,b
    srl a
    srl a
    ld (span_bx),a
    ld a,(span_x2)
    srl a
    srl a
    ld c,a
    ld a,(span_bx)
    ld b,a
    ld a,c
    sub b
    ld (span_n),a
    ld a,(span_x)
    and 3
    ld e,a
    ld d,0
    ld hl,span_m1tab
    add hl,de
    ld a,(hl)
    ld (rect_m1v),a
    ld a,(span_x2)
    and 3
    ld e,a
    ld d,0
    ld hl,span_m2tab
    add hl,de
    ld a,(hl)
    ld (rect_m2v),a
    ld a,(rect_m1v)
    ld b,a
    cpl
    ld (rect_nm1),a
    ld a,(rect_pat)
    and b
    ld (rect_pat1),a
    ld a,(rect_m2v)
    ld b,a
    cpl
    ld (rect_nm2),a
    ld a,(rect_pat)
    and b
    ld (rect_pat2),a
    ld a,(rect_m1v)
    ld b,a
    ld a,(rect_m2v)
    and b
    ld b,a
    cpl
    ld (rect_nm),a
    ld a,(rect_pat)
    and b
    ld (rect_patm),a
    ld a,(span_y)
    ld l,a
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$8000
    add hl,de
    ld a,(span_bx)
    ld e,a
    ld d,0
    add hl,de
    ld a,(span_h)
    ld (span_rows),a
span_row:
    push hl
    ld a,(span_n)
    or a
    jr z,span_single
    ld a,(rect_nm1)
    and (hl)
    ld b,a
    ld a,(rect_pat1)
    or b
    ld (hl),a
    inc hl
    ld a,(span_n)
    dec a
    jr z,span_last
    ld b,a
    ld a,(rect_pat)
span_mid:
    ld (hl),a
    inc hl
    djnz span_mid
span_last:
    ld a,(rect_nm2)
    and (hl)
    ld b,a
    ld a,(rect_pat2)
    or b
    ld (hl),a
    jr span_next
span_single:
    ld a,(rect_nm)
    and (hl)
    ld b,a
    ld a,(rect_patm)
    or b
    ld (hl),a
span_next:
    pop hl
    ld de,32
    add hl,de
    ld a,(span_rows)
    dec a
    ld (span_rows),a
    jr nz,span_row
    ret
rect_pat: db 0
rect_pat1: db 0
rect_pat2: db 0
rect_patm: db 0
rect_m1v: db 0
rect_m2v: db 0
rect_nm1: db 0
rect_nm2: db 0
rect_nm: db 0
span_m1tab: db $FF,$3F,$0F,$03
span_m2tab: db $C0,$F0,$FC,$FF
span_x: dw 0
span_y: db 0
span_w: db 0
span_h: db 0
span_bx: db 0
span_x2: db 0
span_n: db 0
span_rows: db 0

_rect_fast:
    push ix
    ld ix,0
    add ix,sp
    ld a,(ix+4)
    call rect_set_pat
    ld a,(ix+6)
    ld (span_h),a
    ld a,(ix+8)
    ld (span_w),a
    ld a,(ix+10)
    ld (span_y),a
    ld l,(ix+12)
    ld h,(ix+13)
    ld (span_x),hl
    pop ix
    jp span_small
#endasm
static void plot(int x, int y, unsigned char c)
{
    if (x >= 0 && x < 128 && y >= 0 && y < SCREEN_H)
        rect_fast(x, y, 1, 1, c);
}

/* ---------------- fonte 3x5 original ---------------- */
struct glyph { char ch; unsigned int bits; };
static const struct glyph font[] = {
    {' ', 0x0000}, {'0', 0x7B6F}, {'1', 0x2C97}, {'2', 0x73E7},
    {'3', 0x72CF}, {'4', 0x5BC9}, {'5', 0x79CF}, {'6', 0x79EF},
    {'7', 0x7292}, {'8', 0x7BEF}, {'9', 0x7BCF}, {'A', 0x2BED},
    {'B', 0x6BAE}, {'C', 0x3923}, {'D', 0x6B6E}, {'E', 0x79A7},
    {'F', 0x79A4}, {'G', 0x396B}, {'H', 0x5BED}, {'I', 0x7497},
    {'J', 0x126A}, {'K', 0x5BAD}, {'L', 0x4927}, {'M', 0x5FED},
    {'N', 0x5FFD}, {'O', 0x2B6A}, {'P', 0x6BA4}, {'Q', 0x2B73},
    {'R', 0x6BAD}, {'S', 0x388E}, {'T', 0x7492}, {'U', 0x5B6F},
    {'V', 0x5B6A}, {'W', 0x5B7D}, {'X', 0x5AAD}, {'Y', 0x5A92},
    {'Z', 0x72A7}, {'-', 0x01C0}, {'!', 0x2482}, {'+', 0x05D0},
    {':', 0x0410}, {'/', 0x12A4}, {'.', 0x0002}, {'<', 0x1511},
    {'>', 0x4454}, {0, 0}
};

static int dt_x, dt_y, dt_r, dt_col, dt_scale;
static unsigned int dt_mask;
static unsigned char dt_c;
static const char *dt_s;
static const struct glyph *dt_g;
static char dn_buf[8];
static int dn_i;

static void draw_text(int x, int y, const char *str,
                      unsigned char c, int scale)
{
    dt_x = x; dt_y = y; dt_s = str; dt_c = c; dt_scale = scale;
    for (; *dt_s; dt_s++) {
        dt_g = font;
        while (dt_g->ch && dt_g->ch != *dt_s) dt_g++;
        dt_mask = 0x4000;
        for (dt_r = 0; dt_r < 5; dt_r++)
            for (dt_col = 0; dt_col < 3; dt_col++, dt_mask >>= 1)
                if (dt_g->bits & dt_mask) {
                    if (dt_scale == 1)
                        plot(dt_x + dt_col, dt_y + dt_r, dt_c);
                    else
                        rect_fast(dt_x + dt_col * dt_scale,
                                  dt_y + dt_r * dt_scale,
                                  dt_scale, dt_scale, dt_c);
                }
        dt_x += dt_scale << 2;
    }
}

static void draw_text_c(int y, const char *str, unsigned char c,
                        int scale)
{
    draw_text((128 - ((int)strlen(str) * 4 * scale - scale)) >> 1,
              y, str, c, scale);
}

static void draw_num(int x, int y, int value, int digits,
                     unsigned char c)
{
    if (value < 0) value = 0;
    for (dn_i = digits - 1; dn_i >= 0; dn_i--) {
        dn_buf[dn_i] = (char)('0' + value % 10);
        value /= 10;
    }
    dn_buf[digits] = 0;
    draw_text(x, y, dn_buf, c, 1);
}

/* numero com sinal, 2 digitos: +07 / -12 */
static void draw_snum(int x, int y, int value, unsigned char c)
{
    dn_buf[0] = value < 0 ? '-' : '+';
    if (value < 0) value = -value;
    if (value > 99) value = 99;
    dn_buf[1] = (char)('0' + value / 10);
    dn_buf[2] = (char)('0' + value % 10);
    dn_buf[3] = 0;
    draw_text(x, y, dn_buf, c, 1);
}

/* ---------------- som (AY-3-8910) ----------------
 * Canal A: efeitos. Canal B: ruido do propulsor (tom grave).
 * Ruido no canal C: explosao/propulsor. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura da
 * matriz reescreve o mesmo valor, som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 pouso 2 explosao 3 alerta 4 fanfarra */

static void ay_write(unsigned char reg, unsigned char val)
{
    z80_outp(0x20, reg);
    z80_outp(0x60, val);
}

static void ay_tone(int chan, int period, int vol)
{
    ay_write((unsigned char)(chan * 2), (unsigned char)(period & 0xFF));
    ay_write((unsigned char)(chan * 2 + 1),
             (unsigned char)((period >> 8) & 0x0F));
    ay_write((unsigned char)(8 + chan), (unsigned char)vol);
}

static void ay_noise(int period, int vol)
{
    ay_write(6, (unsigned char)(period & 0x1F));
    ay_write(10, (unsigned char)vol);
}

static void sound_off(void)
{
    ay_tone(0, 0, 0);
    ay_tone(1, 0, 0);
    ay_noise(16, 0);
    sfx_frames = 0;
}

static void ay_init(void)
{
    ay_write(7, AY_MIXER);
    sound_off();
}

static void sfx_start(int kind)
{
    if (sfx_frames > 0 && sfx_kind == 2 && kind != 2)
        return;
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 40 : (kind == 2) ? 34 :
                 (kind == 3) ? 6 : 44;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt, int thrusting)
{
    if (sfx_frames > 0) {
        sfx_period = 95; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* pouso: desce e firma */
            static const int n1[5] = { 152, 191, 255, 255, 127 };
            sfx_period = n1[(40 - sfx_frames) >> 3];
        } else if (sfx_kind == 2) {
            sfx_period = 640 - sfx_frames * 14; sfx_vol = 12;
        } else if (sfx_kind == 3) {
            sfx_period = 760; sfx_vol = 8;
        } else {
            static const int n4[6] = { 255, 191, 152, 127, 95, 95 };
            sfx_period = n4[(44 - sfx_frames) >> 3]; sfx_vol = 11;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 2 && sfx_frames > 0) {
        ay_noise(7, 13);
        ay_tone(1, 0, 0);
    } else if (thrusting) {
        ay_noise(10, 7);            /* rugido do propulsor */
        ay_tone(1, 420, 4);
    } else {
        ay_noise(16, 0);
        ay_tone(1, 0, 0);
    }
}

/* ---------------- entrada: matriz direta pelo AY ----------------
 * Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08 */
static unsigned char scan_line(unsigned char latch)
{
    z80_outp(0x20, 7);
    z80_outp(0x60, AY_MIXER);
    z80_outp(0x20, 14);
    z80_outp(0x60, latch);
    z80_outp(0x20, 15);
    return (unsigned char)~z80_inp(0x40);
}

int control_joystick_mode;
static int input_fire_joy;
static int input_fire_key;
static int ri_input;
static unsigned char ri_y1;
static const unsigned char *ri_kp;

static int read_input(void)
{
    static const unsigned char keys[12] = {
        0x7F, 0x02, MOVE_LEFT,      /* O */
        0xFE, 0x04, MOVE_RIGHT,     /* P */
        0xDF, 0x02, MOVE_FIRE,      /* M */
        0xEF, 0x08, MOVE_FIRE       /* espaco */
    };
    ri_input = 0;
    ri_y1 = scan_line(0xFD);
    if (ri_y1 & 0x02) ri_input |= MOVE_UP;   /* joystick sobe ou I */
    if (ri_y1 & 0x04)                /* Q = desce do joystick */
        ri_input |= control_joystick_mode ? MOVE_DOWN : MOVE_UP;
    if (ri_y1 & 0x01) ri_input |= MOVE_DOWN; /* A */
    if (ri_y1 & 0x08) ri_input |= MOVE_LEFT; /* joystick esq ou Y */
    if (ri_y1 & 0x10) ri_input |= MOVE_RIGHT;/* joystick dir ou 1 */
    input_fire_joy = (ri_y1 & 0x20) != 0;   /* fogo ou 9 */
    if (input_fire_joy) ri_input |= MOVE_FIRE;
    input_fire_key = 0;
    for (ri_kp = keys; ri_kp < keys + 12; ri_kp += 3)
        if (scan_line(ri_kp[0]) & ri_kp[1]) {
            ri_input |= ri_kp[2];
            if (ri_kp[2] == MOVE_FIRE)
                input_fire_key = 1;
        }
    if (input_fire_key) ri_input |= MOVE_FIRE;
    return ri_input;
}

/* IRQ propria de 368 Hz, sem encadear a da ROM */
volatile unsigned int ticks;
static unsigned int next_frame;

extern void tick_isr(void);
#asm
_tick_isr:
    push    hl
    ld      hl, (_ticks)
    inc     hl
    ld      (_ticks), hl
    pop     hl
    ei
    reti
#endasm

static unsigned int fw_guard;
static unsigned int fw_now;
static int fw_dt;

/* espera o proximo quadro (~20 fps) e devolve quantos quadros
 * se passaram (1..3), para compensar a fisica pelo dt */
static int frame_wait(void)
{
    fw_guard = 0;
    fw_now = ticks;
    fw_dt = (int)(fw_now - next_frame) / 18;
    next_frame += 18;
    if ((int)(ticks - next_frame) > 18)
        next_frame = ticks;
    while ((int)(ticks - next_frame) < 0) {
        if (++fw_guard > 20000U) {
            next_frame = ticks;
            break;
        }
    }
    if (fw_dt < 1) fw_dt = 1;
    if (fw_dt > 3) fw_dt = 3;
    return fw_dt;
}

static int rnd(int n)               /* 0..n-1 */
{
    rng_state = rng_state * 25173U + 13849U;
    return (int)((rng_state >> 8) % (unsigned int)n);
}

/* ---------------- terreno e plataformas ----------------
 * Perfil por coluna (ground_y[x] = y da superficie), gerado
 * por passeio aleatorio a cada 8 px com interpolacao, e tres
 * plataformas planas: larga x2, media x3, estreita x5, uma em
 * cada terco da tela, alturas sorteadas. Desenho original. */
static int tg_x, tg_i, tg_h, tg_h2, tg_step;

static void gen_terrain(void)
{
    static const int widths[3] = { 24, 18, 14 };
    static const int mults[3] = { 2, 3, 5 };
    tg_h = PROF_Y0 + rnd(PROF_RND);
    for (tg_i = 0; tg_i < 16; tg_i++) {
        tg_h2 = tg_h + rnd(PROF_STEP_RND) - PROF_STEP_OFF;
        if (tg_h2 < PROF_MIN) tg_h2 = PROF_MIN + rnd(4);
        if (tg_h2 > PROF_MAX) tg_h2 = PROF_MAX - rnd(4);
        for (tg_step = 0; tg_step < 8; tg_step++)
            ground_y[tg_i * 8 + tg_step] =
                (unsigned char)(tg_h + (tg_h2 - tg_h) * tg_step / 8);
        tg_h = tg_h2;
    }
    for (tg_i = 0; tg_i < 3; tg_i++) {
        pad_w[tg_i] = widths[tg_i];
        pad_mult[tg_i] = mults[tg_i];
        pad_x[tg_i] = tg_i * 42 + 2 + rnd(40 - widths[tg_i]);
        pad_y[tg_i] = PAD_Y0 + rnd(PAD_Y_RND);
        for (tg_x = pad_x[tg_i]; tg_x < pad_x[tg_i] + pad_w[tg_i];
             tg_x++)
            ground_y[tg_x] = (unsigned char)pad_y[tg_i];
    }
}

static int ds_x, ds_i;

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    /* estrelas deterministicas */
    rng_state = 0xACE1U + (unsigned int)level_no * 977U;
    for (ds_i = 0; ds_i < 42; ds_i++)
        plot(rnd(128), HUD_H + 2 + rnd(STAR_RND), COL_YELLOW);
    /* Terra no canto, desenho proprio */
#ifdef GR_MODE
    rect_fast(110, 17, 10, 2, COL_GREEN);
    rect_fast(108, 19, 14, 3, COL_GREEN);
    rect_fast(110, 22, 10, 2, COL_GREEN);
    rect_fast(112, 18, 4, 2, COL_YELLOW);
#else
    rect_fast(108, 30, 12, 3, COL_GREEN);
    rect_fast(106, 33, 16, 5, COL_GREEN);
    rect_fast(108, 38, 12, 3, COL_GREEN);
    rect_fast(111, 32, 5, 3, COL_YELLOW);
#endif
    /* solo: bloco verde + ajuste por coluna, borda amarela */
    rect_fast(0, TERRAIN_BASE, 128, SCREEN_H - TERRAIN_BASE,
              COL_GREEN);
    for (ds_x = 0; ds_x < 128; ds_x++) {
        if (ground_y[ds_x] > TERRAIN_BASE)
            rect_fast(ds_x, TERRAIN_BASE, 1,
                      ground_y[ds_x] - TERRAIN_BASE, COL_BLUE);
        else if (ground_y[ds_x] < TERRAIN_BASE)
            rect_fast(ds_x, ground_y[ds_x], 1,
                      TERRAIN_BASE - ground_y[ds_x], COL_GREEN);
        plot(ds_x, ground_y[ds_x], COL_YELLOW);
    }
    /* plataformas: faixa vermelha + multiplicador no solo */
    for (ds_i = 0; ds_i < 3; ds_i++) {
        rect_fast(pad_x[ds_i], pad_y[ds_i], pad_w[ds_i], 2,
                  COL_RED);
        rect_fast(pad_x[ds_i], pad_y[ds_i] + 2, 2, 3, COL_RED);
        rect_fast(pad_x[ds_i] + pad_w[ds_i] - 2, pad_y[ds_i] + 2,
                  2, 3, COL_RED);
        dn_buf[0] = 'X';
        dn_buf[1] = (char)('0' + pad_mult[ds_i]);
        dn_buf[2] = 0;
        if (pad_y[ds_i] + 11 < SCREEN_H)
            draw_text(pad_x[ds_i] + (pad_w[ds_i] >> 1) - 3,
                      pad_y[ds_i] + 6, dn_buf, COL_BLUE, 1);
    }
}

/* ---------------- modulo: desenho e save-under ----------------
 * Desenho original 14x11 (+chama): corpo amarelo, janela azul,
 * pernas com pes largos. Apaga restaurando o fundo salvo. */
static unsigned char under_buf[5 * SHIP_H];
static int su_x, su_y, su_bw, su_active;
static int su_i, su_j;

static unsigned char *su_dst, *su_buf;

static void save_under(int x, int y)
{
    su_x = x & ~3;
    su_y = y;
    su_bw = ((x & 3) + SHIP_W + 3) >> 2;
    su_dst = (unsigned char *)0x8000 + su_y * 32 + (su_x >> 2);
    su_buf = under_buf;
    for (su_i = 0; su_i < SHIP_H; su_i++) {
        memcpy(su_buf, su_dst, su_bw);
        su_buf += 5;
        su_dst += 32;
    }
    su_active = 1;
}

static void restore_under(void)
{
    if (!su_active)
        return;
    su_active = 0;
    su_dst = (unsigned char *)0x8000 + su_y * 32 + (su_x >> 2);
    su_buf = under_buf;
    for (su_i = 0; su_i < SHIP_H; su_i++) {
        memcpy(su_dst, su_buf, su_bw);
        su_buf += 5;
        su_dst += 32;
    }
}

static int dr_x, dr_y, dr_flame, dr_jet;

static void draw_ship(int x, int y, int flame, int jet)
{
    dr_x = x; dr_y = y; dr_flame = flame; dr_jet = jet;
    plot(dr_x + 6, dr_y, COL_YELLOW);          /* antena */
    rect_fast(dr_x + 4, dr_y + 1, 6, 5, COL_YELLOW);
    rect_fast(dr_x + 6, dr_y + 2, 2, 2, COL_BLUE);  /* janela */
    rect_fast(dr_x + 3, dr_y + 6, 8, 2, COL_YELLOW);
    plot(dr_x + 3, dr_y + 8, COL_YELLOW);      /* pernas */
    plot(dr_x + 2, dr_y + 9, COL_YELLOW);
    plot(dr_x + 10, dr_y + 8, COL_YELLOW);
    plot(dr_x + 11, dr_y + 9, COL_YELLOW);
    rect_fast(dr_x, dr_y + 10, 5, 1, COL_YELLOW);   /* pes */
    rect_fast(dr_x + 9, dr_y + 10, 5, 1, COL_YELLOW);
    if (dr_flame) {
        rect_fast(dr_x + 5, dr_y + 8, 4, 2, COL_RED);
        rect_fast(dr_x + 6, dr_y + 10, 2,
                  (frame_no & 1) ? 3 : 2, COL_YELLOW);
    }
    if (dr_jet < 0)                 /* jato lateral esquerdo */
        rect_fast(dr_x, dr_y + 3, 3, 2, COL_RED);
    else if (dr_jet > 0)
        rect_fast(dr_x + 11, dr_y + 3, 3, 2, COL_RED);
}

/* ---------------- HUD ---------------- */
static int hud_fuel_w, hud_i;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_fuelw, hud_last_msg;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(52, 1, "FASE", COL_YELLOW, 1);
    draw_text(86, 1, "MODULOS", COL_YELLOW, 1);
    draw_text(2, 8, "COMB", COL_YELLOW, 1);
    draw_text(50, 8, "VV", COL_YELLOW, 1);
    draw_text(76, 8, "VH", COL_YELLOW, 1);
    draw_text(100, 8, "ALT", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(52, 2, "FASE", COL_YELLOW, 1);
    draw_text(86, 2, "MODULOS", COL_YELLOW, 1);
    draw_text(2, 10, "COMB", COL_YELLOW, 1);
    draw_text(72, 10, "VV", COL_YELLOW, 1);
    draw_text(98, 10, "VH", COL_YELLOW, 1);
    draw_text(2, 17, "ALT", COL_YELLOW, 1);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_fuelw = hud_last_msg = -1;
}

static void draw_hud(void)
{
#ifdef GR_MODE
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 1, 22, 5, COL_BLUE);
        draw_num(26, 1, score, 5, COL_YELLOW);
    }
    if (level_no != hud_last_level) {
        hud_last_level = level_no;
        rect_fast(68, 1, 8, 5, COL_BLUE);
        draw_num(68, 1, level_no, 2, COL_YELLOW);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(114, 1, 14, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 4; hud_i++)
            rect_fast(114 + hud_i * 4, 1, 3, 4, COL_YELLOW);
    }
    hud_fuel_w = fuel / FUEL_DIV;
    if (hud_fuel_w > 28) hud_fuel_w = 28;
    if (hud_fuel_w < 0) hud_fuel_w = 0;
    if (hud_fuel_w != hud_last_fuelw) {
        hud_last_fuelw = hud_fuel_w;
        rect_fast(18, 8, 28, 5, COL_GREEN);
        rect_fast(18, 8, hud_fuel_w, 5,
                  fuel < FUEL_LOW ? COL_RED : COL_YELLOW);
    }
    if ((frame_no & 3) == 0) {      /* velocidades e altitude */
        rect_fast(58, 8, 14, 5, COL_BLUE);
        draw_snum(58, 8, vel_y,
                  (vel_y > SAFE_VY || vel_y < -SAFE_VY) ?
                  COL_RED : COL_GREEN);
        rect_fast(84, 8, 14, 5, COL_BLUE);
        draw_snum(84, 8, vel_x,
                  (vel_x > SAFE_VX || vel_x < -SAFE_VX) ?
                  COL_RED : COL_GREEN);
        rect_fast(112, 8, 14, 5, COL_BLUE);
        hud_i = ground_y[ship_x + 7] - (ship_y + 11);
        draw_num(112, 8, hud_i < 0 ? 0 : hud_i, 3, COL_YELLOW);
    }
#else
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 2, 22, 5, COL_BLUE);
        draw_num(26, 2, score, 5, COL_YELLOW);
    }
    if (level_no != hud_last_level) {
        hud_last_level = level_no;
        rect_fast(68, 2, 8, 5, COL_BLUE);
        draw_num(68, 2, level_no, 2, COL_YELLOW);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(114, 2, 14, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 4; hud_i++)
            rect_fast(114 + hud_i * 4, 2, 3, 4, COL_YELLOW);
    }
    hud_fuel_w = fuel / FUEL_DIV;
    if (hud_fuel_w > 48) hud_fuel_w = 48;
    if (hud_fuel_w < 0) hud_fuel_w = 0;
    if (hud_fuel_w != hud_last_fuelw) {
        hud_last_fuelw = hud_fuel_w;
        rect_fast(20, 10, 48, 5, COL_GREEN);
        rect_fast(20, 10, hud_fuel_w, 5,
                  fuel < FUEL_LOW ? COL_RED : COL_YELLOW);
    }
    if ((frame_no & 3) == 0) {      /* velocidades e altitude */
        rect_fast(80, 10, 14, 5, COL_BLUE);
        draw_snum(80, 10, vel_y,
                  (vel_y > SAFE_VY || vel_y < -SAFE_VY) ?
                  COL_RED : COL_GREEN);
        rect_fast(106, 10, 14, 5, COL_BLUE);
        draw_snum(106, 10, vel_x,
                  (vel_x > SAFE_VX || vel_x < -SAFE_VX) ?
                  COL_RED : COL_GREEN);
        rect_fast(16, 17, 16, 5, COL_BLUE);
        hud_i = ground_y[ship_x + 7] - (ship_y + 11);
        draw_num(16, 17, hud_i < 0 ? 0 : hud_i, 3, COL_YELLOW);
    }
    hud_i = fuel <= 0 ? 2 : (level_no >= 3 ? 1 : 0);
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(40, 17, 80, 5, COL_BLUE);
        if (hud_i == 2)
            draw_text(40, 17, "SEM COMBUSTIVEL!", COL_RED, 1);
        else if (hud_i == 1)
            draw_text(40, 17, "VENTO EM RAJADAS", COL_GREEN, 1);
    }
#endif
}

/* ---------------- placar espelhado no modo de jogo ------- */
#define MC_SCOREA  ((volatile unsigned char *)0x0123)
#define MC_SCOREB  ((volatile unsigned char *)0x0124)

static void mirror_score(void)
{
    *MC_SCOREA = (unsigned char)(score / 10 > 255 ? 255 :
                                 score / 10);
    *MC_SCOREB = (unsigned char)(hi_score / 10 > 255 ? 255 :
                                 hi_score / 10);
}

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_extra) {
        next_extra += 5000;
        if (lives < 5) lives++;
        sfx_start(4);
    }
    mirror_score();
}

/* ---------------- uma tentativa de pouso ----------------- */
static int pl_input, pl_dt, pl_step, pl_grav, pl_wind;
static int pl_thrust, pl_jet, pl_prev_x, pl_prev_y, pl_prev_fl;
static int pl_foot_l, pl_foot_r, pl_ground, pl_pad, pl_i;
static int pl_wait, pl_alert;

static int wind_accel(void)
{
    static const int gusts[8] = { 0, 1, 1, 0, 0, -1, -1, 0 };
    if (level_no < 3)
        return 0;
    return gusts[(frame_no >> 5) & 7];
}

static void explosion(int x, int y)
{
    static const int sparks[12] = {
        -6, -4, -3, -7, 0, -8, 4, -6, 7, -3, 8, 1
    };
    rect_fast(x + 2, y + 2, 10, 8, COL_RED);
    rect_fast(x + 4, y, 6, 12, COL_YELLOW);
    for (pl_i = 0; pl_i < 6; pl_i++)
        plot(x + 7 + sparks[pl_i * 2], y + 6 + sparks[pl_i * 2 + 1],
             COL_RED);
}

static void end_attempt(int result, int pad)
{
    last_result = result;
    restore_under();
    if (result == 1) {
        landed++;
        draw_ship(ship_x, pad_y[pad] - 11, 0, 0);
        add_score(100 * pad_mult[pad] + fuel / 10 +
                  (SAFE_VY - vel_y > 0 ? (SAFE_VY - vel_y) * 5 : 0));
        sfx_start(1);
        rect_fast(24, BANNER_Y, 80, 20, COL_GREEN);
        rect_fast(26, BANNER_Y + 2, 76, 16, COL_BLUE);
        draw_text_c(BANNER_Y + 4, "POUSO SEGURO!", COL_YELLOW, 1);
        draw_text(44, BANNER_Y + 11, "BONUS X", COL_GREEN, 1);
        draw_num(72, BANNER_Y + 11, pad_mult[pad], 1, COL_YELLOW);
    } else {
        crashed++;
        lives--;
        explosion(ship_x, ship_y);
        sfx_start(2);
        rect_fast(24, BANNER_Y, 80, 20, COL_RED);
        rect_fast(26, BANNER_Y + 2, 76, 16, COL_BLUE);
        draw_text_c(BANNER_Y + 4, "BATIDA!", COL_RED, 1);
        draw_text_c(BANNER_Y + 11, pad >= 0 ? "RAPIDO DEMAIS" : "FORA DA PLATAFORMA",
                    COL_YELLOW, 1);
    }
    draw_hud();
    for (pl_wait = 0; pl_wait < 44; pl_wait++) {
        pl_dt = frame_wait();
        frame_no++;
        sfx_tick(pl_dt, 0);
        (void)read_input();
    }
    sound_off();
}

/* devolve 1 se pousou (avanca de fase), 0 se bateu */
static int play_attempt(void)
{
    gen_terrain();
    draw_hud_frame();
    draw_scene();
    ship_x16 = (10 + rnd(100)) << 4;
    ship_y16 = START_Y << 4;
    vel_x = (rnd(2) ? 1 : -1) * (5 + level_no);
    vel_y = 2;
    fuel = FUEL_START - level_no * FUEL_STEP;
    if (fuel < FUEL_MIN) fuel = FUEL_MIN;
    pl_grav = 1;
    if (level_no > 5) pl_grav++;
    if (level_no > 9) pl_grav++;
    last_result = 0;
    pl_alert = 0;
    ship_x = ship_x16 >> 4;
    ship_y = ship_y16 >> 4;
    save_under(ship_x, ship_y);
    draw_ship(ship_x, ship_y, 0, 0);
    pl_prev_x = ship_x; pl_prev_y = ship_y; pl_prev_fl = 0;
    draw_hud();

    for (;;) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        pl_thrust = 0;
        pl_jet = 0;
        for (pl_step = 0; pl_step < pl_dt; pl_step++) {
#ifdef GR_MODE
            if (((frame_no + pl_step) & 1) == 0)
                vel_y += pl_grav;   /* GR: gravidade pela metade */
#else
            vel_y += pl_grav;               /* gravidade */
#endif
            if (fuel > 0 &&
                (pl_input & (MOVE_UP | MOVE_FIRE))) {
                vel_y -= THRUST_ACC;        /* propulsor */
                fuel -= 3;
                pl_thrust = 1;
            }
            if (fuel > 0 && (pl_input & MOVE_LEFT)) {
                vel_x -= 1;
                fuel -= 2;
                pl_jet = 1;                 /* jato a direita */
            }
            if (fuel > 0 && (pl_input & MOVE_RIGHT)) {
                vel_x += 1;
                fuel -= 2;
                pl_jet = -1;
            }
            if (frame_no & 1)
                vel_x += wind_accel();
            if (vel_y > VY_CAP) vel_y = VY_CAP;
            if (vel_y < VY_UP_CAP) vel_y = VY_UP_CAP;
            if (vel_x > 32) vel_x = 32;
            if (vel_x < -32) vel_x = -32;
            if (fuel < 0) fuel = 0;
            ship_x16 += vel_x;
            ship_y16 += vel_y;
            if (ship_x16 < 0) { ship_x16 = 0; vel_x = 0; }
            if (ship_x16 > 114 << 4) {
                ship_x16 = 114 << 4; vel_x = 0;
            }
            if (ship_y16 < HUD_H << 4) {
                ship_y16 = HUD_H << 4;
                if (vel_y < 0) vel_y = 0;
            }
        }
        ship_x = ship_x16 >> 4;
        ship_y = ship_y16 >> 4;
        if (fuel > 0 && fuel < FUEL_LOW && (frame_no % 20) == 0)
            sfx_start(3);                   /* alerta de combustivel */
        sfx_tick(pl_dt, pl_thrust);

        /* contato com o solo: pes em x+2 e x+11, base y+11 */
        pl_foot_l = ship_x + 2;
        pl_foot_r = ship_x + 11;
        pl_ground = ground_y[pl_foot_l];
        if (ground_y[pl_foot_r] < pl_ground)
            pl_ground = ground_y[pl_foot_r];
        if (ship_y + 11 >= pl_ground) {
            pl_pad = -1;
            for (pl_i = 0; pl_i < 3; pl_i++)
                if (pl_foot_l >= pad_x[pl_i] &&
                    pl_foot_r < pad_x[pl_i] + pad_w[pl_i] &&
                    pl_ground == pad_y[pl_i])
                    pl_pad = pl_i;
            if (pl_pad >= 0 && vel_y <= SAFE_VY &&
                vel_x <= SAFE_VX && vel_x >= -SAFE_VX) {
                end_attempt(1, pl_pad);
                return 1;
            }
            ship_y = pl_ground - 11;
            end_attempt(2, pl_pad);
            return 0;
        }

        /* desenho incremental: so quando muda de pixel/chama */
        if (ship_x != pl_prev_x || ship_y != pl_prev_y ||
            pl_thrust != pl_prev_fl || pl_jet != 0 ||
            (pl_thrust && (frame_no & 1))) {
            restore_under();
            save_under(ship_x, ship_y);
            draw_ship(ship_x, ship_y, pl_thrust, pl_jet);
            pl_prev_x = ship_x; pl_prev_y = ship_y;
            pl_prev_fl = pl_thrust;
        }
        draw_hud();
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    level_no = 1;
    gen_terrain();
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_scene();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "LUNAR", COL_YELLOW, 2);
    draw_text_c(12, "LANDER", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    draw_text_c(26, "POUSE DEVAGAR NA PLATAFORMA", COL_YELLOW, 1);
    draw_text_c(33, "X2 LARGA X3 MEDIA X5 ESTREITA", COL_GREEN, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    ship_x = 57; ship_y = 40;
#else
    rect_fast(0, 0, 128, 46, COL_BLUE);
    draw_text_c(3, "LUNAR", COL_YELLOW, 3);
    draw_text_c(21, "LANDER", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "POUSE DEVAGAR NA PLATAFORMA", COL_YELLOW, 1);
    draw_text_c(52, "X2 LARGA X3 MEDIA X5 ESTREITA", COL_GREEN, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "Q PROPULSOR O P LATERAIS", COL_GREEN, 1);
    ship_x = 57; ship_y = 92;
#endif
    save_under(ship_x, ship_y);
    draw_ship(ship_x, ship_y, 1, 0);
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 15) == 0) {     /* modulo pairando */
            restore_under();
#ifdef GR_MODE
            ship_y = 40 + ((frame_no >> 4) & 1);
#else
            ship_y = 92 + ((frame_no >> 4) & 1);
#endif
            save_under(ship_x, ship_y);
            draw_ship(ship_x, ship_y, 1, 0);
        }
        frame_wait();
        frame_no++;
    }
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef GR_MODE
    rect_fast(14, 10, 100, 46, COL_GREEN);
    rect_fast(16, 12, 96, 42, COL_BLUE);
    draw_text_c(15, "FIM DE JOGO", COL_YELLOW, 1);
    draw_text(30, 24, "PONTOS", COL_GREEN, 1);
    draw_num(58, 24, score, 5, COL_YELLOW);
    draw_text(30, 31, "RECORDE", COL_GREEN, 1);
    draw_num(58, 31, hi_score, 5, COL_YELLOW);
    draw_text(30, 38, "POUSOS", COL_GREEN, 1);
    draw_num(58, 38, landed, 2, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_text(30, 94, "PONTOS", COL_GREEN, 1);
    draw_num(58, 94, score, 5, COL_YELLOW);
    draw_text(30, 104, "RECORDE", COL_GREEN, 1);
    draw_num(58, 104, hi_score, 5, COL_YELLOW);
    draw_text(30, 114, "POUSOS", COL_GREEN, 1);
    draw_num(58, 114, landed, 2, COL_YELLOW);
    draw_text_c(124, "FOGO VOLTA", COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE))
            return;
        scr_prev = scr_input;
        frame_wait();
        frame_no++;
    }
}

/* ---------------- modo de jogo e partida ---------------- */
#define MC_PLAY    ((volatile unsigned char *)0x0104)
#define MC_PLAYMX  ((volatile unsigned char *)0x0105)
#define MC_HEAD    ((volatile unsigned char *)0x0106)
#define MC_RCRDPT  ((volatile unsigned int *)0x0109)
#define MC_RECORD  ((volatile unsigned char *)0x010B)
#define MC_KEY0    ((volatile unsigned char *)0x011B)
#define MC_JOB     ((volatile unsigned char *)0x0120)
#define MC_SHAPE0  ((volatile unsigned char *)0x0125)
#define MC_JOBM    ((volatile unsigned char *)0x0130)
#define MC_DSNAM   ((volatile unsigned int *)0x0163)
#define MC_DENAM   ((volatile unsigned int *)0x0165)

static int gm_i;
static volatile unsigned char *gm_page;

static void gaming_mode_init(void)
{
    gm_page = (volatile unsigned char *)0x0100;
    for (gm_i = 0; gm_i < 256; gm_i++)
        gm_page[gm_i] = 0xFF;       /* musica/shape/etc. desligados */
    *MC_PLAY = 0x01;
    *MC_PLAYMX = 0x01;
    *MC_HEAD = 0x00;
    *MC_RCRDPT = 0x010B;
    for (gm_i = 0; gm_i < 16; gm_i++)
        MC_RECORD[gm_i] = 0;
    for (gm_i = 0; gm_i < 4; gm_i++)
        MC_KEY0[gm_i] = 0xFF;
    *MC_JOB = 0xC9;                 /* RET */
    *MC_SCOREA = 0;
    *MC_SCOREB = 0;
    *MC_SHAPE0 = 0xFF;
    *MC_JOBM = 0xC9;                /* RET */
    gm_page[0x39] = 0;
    gm_page[0x42] = 0;
    gm_page[0x4B] = 0;
    gm_page[0x5E] = 0;
    *MC_DSNAM = 0x8000;
    *MC_DENAM = 0x8200;
}

int main(void)
{
    hi_score = 0;
    rng_state = 0xACE1U;
    __asm__("\tdi\n");
    gaming_mode_init();
    z80_outp(0x80, VIDEO_VAL);      /* MC6847 CG6/GR, CSS=0 */
    ay_init();
    *(unsigned char *)0x0038 = 0xC3;
    *(unsigned int *)0x0039 = (unsigned int)tick_isr;
    ticks = 0;
    next_frame = 0;
    __asm__("\tei\n");
    for (;;) {
        title_screen();
        rng_state ^= (unsigned int)ticks | 1U;
        score = 0;
        lives = 3;
        level_no = 1;
        landed = 0;
        crashed = 0;
        next_extra = 5000;
        mirror_score();
        while (lives > 0) {
            if (play_attempt())
                level_no++;
        }
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
