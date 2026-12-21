/*
 * ATTACK OF THE KILLER TOMATOES MC-1000 - conversao para o
 * CCE MC-1000
 * --------------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Attack of the Killer Tomatoes" do
 * catalogo de software do Dick Smith Electronics VZ-200 e
 * as regras genericas do tema -- tomates gigantes que
 * rolam e avancam em direcao a cidade, jogador que atira
 * para defende-la em ondas crescentes. A mecanica exata do
 * programa do VZ-200 e obscura para nos; esta e uma
 * implementacao original recriando o tema: codigo,
 * desenhos e sons sao originais, escritos do zero em C
 * (z88dk, alvo +mc1000); nenhum codigo ou grafico do
 * programa do VZ-200 foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: tomates, jogador e cidade
 *    achatados e velocidades verticais reescaladas.
 *    Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / VZ Invaders, testados
 * no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847 CG6/GR, 4 cores, VRAM direta em 0x8000,
 *    porta 0x80 = 0x98 (CG6) ou 0x88 (GR), CSS=0:
 *    0=verde (cabos, campo, HUD), 1=amarelo (jogador, tiro,
 *    casas, HUD), 2=azul (ceu/fundo), 3=vermelho (tomates,
 *    telhados, alertas). O CSS=1 nao tem azul de verdade.
 *  - Desenho incremental: fundo, cidade e HUD desenhados
 *    uma vez por onda; tomates so sao redesenhados no passo
 *    do rolamento, jogador/tiros/sementes apagam so o
 *    proprio retangulo e so quando se movem.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (esquerda=Y,
 *    direita=1, fogo=9; sobe=I e desce=Q nao sao usados).
 *    Quem comeca escolhe o modo: fogo = joystick;
 *    M/espaco = teclado (O/P movem, M/espaco atira).
 *    Nao misturar os dois no meio da partida.
 *
 * Regras (um jogador):
 *  - Tomates gigantes rolam de lado a lado descendo em
 *    direcao a cidade (4 casas na base). Cada tiro do
 *    pulverizador encolhe o tomate: gigante (3 tiros,
 *    30 pontos), medio (2 tiros, 50) e pequeno (1 tiro,
 *    80). Ate 2 tiros por vez.
 *  - Os tomates cospem sementes que caem; semente ou
 *    tomate encostando no jogador custa uma vida (3
 *    iniciais, extra a cada 5000 pontos).
 *  - Tomate que alcanca a cidade destroi uma casa e se
 *    espatifa. Sem casas, fim de jogo. Limpar a onda
 *    avanca: mais tomates, rolando e descendo mais rapido;
 *    a cada duas ondas uma casa e reconstruida.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* cabos, campo, HUD */
#define COL_YELLOW  1           /* jogador, tiro, casas, HUD */
#define COL_BLUE    2           /* ceu/fundo */
#define COL_RED     3           /* tomates, telhados, alertas */

#define MAX_TOM     8
#define MAX_BULLETS 2
#define MAX_SEEDS   3
#define HOUSES      4
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       12
#define VIDEO_VAL   0x88
#define SPAWN_Y     14
#define TOM_ROW_DY  12
#define CITY_Y      54
#define PLAYER_Y    46
#define PLAYER_H    6
#define GROUND_Y    60
#define BULLET_SPEED 4
#define SEED_SPEED  2
#define VY_EVERY    4
#define KNOCK_UP    5
#define BANNER_Y    24
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       14
#define VIDEO_VAL   0x98
#define SPAWN_Y     20
#define TOM_ROW_DY  22
#define CITY_Y      176
#define PLAYER_Y    166
#define PLAYER_H    9
#define GROUND_Y    184
#define BULLET_SPEED 6
#define SEED_SPEED  3
#define VY_EVERY    1
#define KNOCK_UP    14
#define BANNER_Y    92
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int player_x;
int score;
int lives;
int level_no;
int tomatoes_alive;
int tomatoes_killed;            /* acumulado da partida */
int shots_fired;
int player_hits;
int houses_alive;
int houses_destroyed;           /* acumulado da partida */
int tomato_steps;
int bullet_active[MAX_BULLETS], bullet_x[MAX_BULLETS],
    bullet_y[MAX_BULLETS];
int seed_active[MAX_SEEDS], seed_x[MAX_SEEDS], seed_y[MAX_SEEDS];
int tomato_active[MAX_TOM], tomato_x[MAX_TOM], tomato_y[MAX_TOM],
    tomato_hp[MAX_TOM];
int game_over;                  /* 1 quando a partida acabou */
int level_clears;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int tomato_vx[MAX_TOM];
static int tomato_timer;
static int tomato_frame;
static int seed_timer;
static int prev_input;
static int roll_phase;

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

/* ---------------- som (AY-3-8910) ----------------
 * Canal A: efeitos. Canal B: assobio das sementes.
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura
 * da matriz reescreve o mesmo valor, som e entrada nao
 * brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 acerto 3 explosao 4 bonus 5 rolamento */
static int march_phase;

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
    if (kind == 5 && sfx_frames > 0)
        return;                     /* rolamento nao interrompe */
    if (sfx_frames > 0 && sfx_kind == 3 && kind != 3)
        return;                     /* explosao tem prioridade */
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 8 : (kind == 2) ? 10 :
                 (kind == 3) ? 34 : (kind == 4) ? 36 : 5;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt)
{
    if (sfx_frames > 0) {
        sfx_period = 190; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* tiro: varredura descendo */
            sfx_period = 140 + (8 - sfx_frames) * 55;
        } else if (sfx_kind == 2) { /* acerto: estalo curto */
            sfx_period = 620 - (10 - sfx_frames) * 40; sfx_vol = 11;
        } else if (sfx_kind == 3) { /* explosao */
            sfx_period = 640 - sfx_frames * 14; sfx_vol = 12;
        } else if (sfx_kind == 4) { /* bonus: arpejo subindo */
            static const int n4[5] = { 255, 191, 152, 127, 95 };
            sfx_period = n4[(36 - sfx_frames) / 8]; sfx_vol = 11;
        } else {                    /* rolamento: tum alternado */
            sfx_period = march_phase ? 650 : 880; sfx_vol = 9;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 3 && sfx_frames > 0)
        ay_noise(7, 13);
    else
        ay_noise(16, 0);
    if (seed_active[0] || seed_active[1] || seed_active[2])
        ay_tone(1, (frame_no & 4) ? 300 : 450, 5);
    else
        ay_tone(1, 0, 0);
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
    if (ri_y1 & 0x04) ri_input |= MOVE_DOWN; /* joystick desce ou Q */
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
 * se passaram (1..3), para compensar o jogo pelo dt */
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


/* ---------------- desenhos originais ----------------
 * Tomate gigante (3 tiros) encolhe para medio (2) e
 * pequeno (1): corpo vermelho arredondado, cabinho verde,
 * olhos amarelos zangados e marcas de rolamento que
 * alternam a cada passo. Jogador e um pulverizador de
 * 12 de largura; a cidade sao 4 casas na base. */
static int tm_i, tm_j;

static int tom_w(int hp)
{
#ifdef GR_MODE
    return hp >= 3 ? 14 : (hp == 2 ? 11 : 9);
#else
    return hp >= 3 ? 16 : (hp == 2 ? 13 : 10);
#endif
}

static int tom_h(int hp)
{
#ifdef GR_MODE
    return hp >= 3 ? 10 : (hp == 2 ? 8 : 7);
#else
    return hp >= 3 ? 14 : (hp == 2 ? 11 : 9);
#endif
}

static void draw_tomato(int i)
{
    int x = tomato_x[i], y = tomato_y[i];
    int w = tom_w(tomato_hp[i]), h = tom_h(tomato_hp[i]);
    /* cabinho verde */
    rect_fast(x + w / 2 - 2, y, 5, 2, COL_GREEN);
    plot(x + w / 2, y - 1, COL_GREEN);
    /* corpo */
    rect_fast(x, y + 2, w, h - 2, COL_RED);
    plot(x, y + 2, COL_BLUE);                   /* cantos */
    plot(x + w - 1, y + 2, COL_BLUE);
    plot(x, y + h - 1, COL_BLUE);
    plot(x + w - 1, y + h - 1, COL_BLUE);
    /* olhos zangados e boca */
    plot(x + 3, y + h / 2, COL_YELLOW);
    plot(x + w - 4, y + h / 2, COL_YELLOW);
    rect_fast(x + w / 2 - 2, y + h - 3, 5, 1, COL_BLUE);
    /* marcas de rolamento */
    if (tomato_frame) {
        plot(x + 2, y + 4, COL_YELLOW);
        plot(x + w - 3, y + h - 5, COL_YELLOW);
    } else {
        plot(x + w - 3, y + 4, COL_YELLOW);
        plot(x + 2, y + h - 5, COL_YELLOW);
    }
}

static void erase_tomato(int i)
{
    rect_fast(tomato_x[i], tomato_y[i] - 1,
              tom_w(tomato_hp[i]), tom_h(tomato_hp[i]) + 1,
              COL_BLUE);
}

static void draw_all_tomatoes(void)
{
    for (tm_i = 0; tm_i < MAX_TOM; tm_i++)
        if (tomato_active[tm_i])
            draw_tomato(tm_i);
}

static void erase_all_tomatoes(void)
{
    for (tm_i = 0; tm_i < MAX_TOM; tm_i++)
        if (tomato_active[tm_i])
            erase_tomato(tm_i);
}

static void draw_player(int x)
{
#ifdef GR_MODE
    rect_fast(x + 5, PLAYER_Y, 2, 2, COL_YELLOW);       /* bico */
    rect_fast(x + 3, PLAYER_Y + 2, 6, 2, COL_GREEN);    /* tanque */
    rect_fast(x, PLAYER_Y + 4, 12, 2, COL_YELLOW);      /* base */
#else
    rect_fast(x + 5, PLAYER_Y, 2, 3, COL_YELLOW);       /* bico */
    plot(x + 3, PLAYER_Y + 2, COL_GREEN);               /* chapeu */
    rect_fast(x + 4, PLAYER_Y + 3, 4, 2, COL_YELLOW);   /* cabeca */
    rect_fast(x + 2, PLAYER_Y + 5, 8, 2, COL_GREEN);    /* tanque */
    rect_fast(x, PLAYER_Y + 7, 12, 2, COL_YELLOW);      /* base */
#endif
}

static void erase_player(int x)
{
    rect_fast(x, PLAYER_Y, 12, PLAYER_H, COL_BLUE);
}

static void draw_houses(void)
{
    int i, x;
    for (i = 0; i < HOUSES; i++) {
        x = 4 + i * 32;
        rect_fast(x, CITY_Y, 24, GROUND_Y - CITY_Y, COL_BLUE);
        if (i < houses_alive) {
#ifdef GR_MODE
            rect_fast(x + 2, CITY_Y, 20, 2, COL_RED);   /* telhado */
            rect_fast(x + 4, CITY_Y + 2, 16, 4, COL_YELLOW);
            plot(x + 11, CITY_Y + 4, COL_BLUE);         /* porta */
#else
            rect_fast(x + 4, CITY_Y, 16, 2, COL_RED);   /* telhado */
            rect_fast(x + 2, CITY_Y + 2, 20, 2, COL_RED);
            rect_fast(x + 4, CITY_Y + 4, 16, 4, COL_YELLOW);
            rect_fast(x + 10, CITY_Y + 5, 4, 3, COL_BLUE);
            plot(x + 6, CITY_Y + 5, COL_BLUE);          /* janela */
            plot(x + 17, CITY_Y + 5, COL_BLUE);
#endif
        } else {                        /* escombros */
            rect_fast(x + 3, GROUND_Y - 2, 18, 2, COL_GREEN);
            plot(x + 6, GROUND_Y - 3, COL_RED);
            plot(x + 14, GROUND_Y - 3, COL_YELLOW);
        }
    }
}

static void draw_ground(void)
{
    rect_fast(0, GROUND_Y, 128, SCREEN_H - GROUND_Y, COL_GREEN);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_level, hud_last_lives;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(54, 2, "ONDA", COL_YELLOW, 1);
    draw_text(86, 2, "VIDAS", COL_YELLOW, 1);
#else
    draw_text(2, 3, "PONTOS", COL_YELLOW, 1);
    draw_text(54, 3, "ONDA", COL_YELLOW, 1);
    draw_text(86, 3, "VIDAS", COL_YELLOW, 1);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
}

static void draw_hud(void)
{
#ifdef GR_MODE
    int hy = 2;
#else
    int hy = 3;
#endif
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, hy, 20, 5, COL_BLUE);
        draw_num(26, hy, score, 5, COL_YELLOW);
    }
    if (level_no != hud_last_level) {
        hud_last_level = level_no;
        rect_fast(70, hy, 8, 5, COL_BLUE);
        draw_num(70, hy, level_no, 2, COL_YELLOW);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(106, hy, 22, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(106 + hud_i * 5, hy + 1, 3, 3, COL_YELLOW);
            plot(107 + hud_i * 5, hy, COL_YELLOW);
        }
    }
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

/* ---------------- tiros e sementes ---------------- */
static int bt_i, bt_x;

static void erase_bullet(int i)
{
    if (bullet_active[i])
        rect_fast(bullet_x[i], bullet_y[i], 2, 5, COL_BLUE);
}

static void draw_bullet(int i)
{
    rect_fast(bullet_x[i], bullet_y[i], 2, 5, COL_YELLOW);
}

static void erase_seed(int i)
{
    if (seed_active[i])
        rect_fast(seed_x[i], seed_y[i], 2, 3, COL_BLUE);
}

static void draw_seed(int i)
{
    rect_fast(seed_x[i], seed_y[i], 2, 3, COL_RED);
    plot(seed_x[i], seed_y[i], COL_YELLOW);
}

static void clear_projectiles(void)
{
    for (bt_i = 0; bt_i < MAX_BULLETS; bt_i++) {
        erase_bullet(bt_i);
        bullet_active[bt_i] = 0;
    }
    for (bt_i = 0; bt_i < MAX_SEEDS; bt_i++) {
        erase_seed(bt_i);
        seed_active[bt_i] = 0;
    }
}

static int hit_points(int hp)
{
    return hp >= 3 ? 30 : (hp == 2 ? 50 : 80);
}

/* move os tiros; devolve 1 se limpou a onda */
static int update_bullets(void)
{
    int old_w, old_h;
    for (bt_i = 0; bt_i < MAX_BULLETS; bt_i++) {
        if (!bullet_active[bt_i])
            continue;
        erase_bullet(bt_i);
        bullet_y[bt_i] -= BULLET_SPEED;
        if (bullet_y[bt_i] < HUD_H) {
            bullet_active[bt_i] = 0;
            continue;
        }
        bt_x = bullet_x[bt_i] + 1;
        for (tm_j = 0; tm_j < MAX_TOM; tm_j++) {
            if (!tomato_active[tm_j])
                continue;
            if (bt_x < tomato_x[tm_j] ||
                bt_x >= tomato_x[tm_j] + tom_w(tomato_hp[tm_j]) ||
                bullet_y[bt_i] + 5 <= tomato_y[tm_j] ||
                bullet_y[bt_i] >=
                    tomato_y[tm_j] + tom_h(tomato_hp[tm_j]))
                continue;
            /* acerto: encolhe (ou espatifa) o tomate */
            add_score(hit_points(tomato_hp[tm_j]));
            old_w = tom_w(tomato_hp[tm_j]);
            old_h = tom_h(tomato_hp[tm_j]);
            erase_tomato(tm_j);
            tomato_hp[tm_j]--;
            bullet_active[bt_i] = 0;
            sfx_start(2);
            if (tomato_hp[tm_j] <= 0) {
                tomato_active[tm_j] = 0;
                tomatoes_alive--;
                tomatoes_killed++;
                /* respingo */
                plot(tomato_x[tm_j] + 1,
                     tomato_y[tm_j] + old_h - 2, COL_RED);
                plot(tomato_x[tm_j] + old_w - 2,
                     tomato_y[tm_j] + old_h - 2, COL_RED);
                plot(tomato_x[tm_j] + old_w / 2,
                     tomato_y[tm_j] + old_h - 1, COL_RED);
                if (tomatoes_alive <= 0)
                    return 1;
            } else {
                tomato_x[tm_j] +=
                    (old_w - tom_w(tomato_hp[tm_j])) / 2;
                tomato_y[tm_j] +=
                    old_h - tom_h(tomato_hp[tm_j]);
                draw_tomato(tm_j);
            }
            break;
        }
        if (bullet_active[bt_i])
            draw_bullet(bt_i);
    }
    return 0;
}

static void spawn_seed(void)
{
    int slot, tries, t;
    for (slot = 0; slot < MAX_SEEDS; slot++)
        if (!seed_active[slot])
            break;
    if (slot >= MAX_SEEDS)
        return;
    for (tries = 0; tries < 8; tries++) {
        t = rnd(MAX_TOM);
        if (!tomato_active[t])
            continue;
        seed_active[slot] = 1;
        seed_x[slot] = tomato_x[t] + tom_w(tomato_hp[t]) / 2 - 1;
        seed_y[slot] = tomato_y[t] + tom_h(tomato_hp[t]);
        draw_seed(slot);
        return;
    }
}

/* move as sementes; devolve 1 se acertou o jogador */
static int update_seeds(void)
{
    for (bt_i = 0; bt_i < MAX_SEEDS; bt_i++) {
        if (!seed_active[bt_i])
            continue;
        erase_seed(bt_i);
        seed_y[bt_i] += SEED_SPEED;
        if (seed_y[bt_i] + 3 >= CITY_Y) {
            seed_active[bt_i] = 0;
            draw_houses();
            continue;
        }
        if (seed_y[bt_i] + 3 > PLAYER_Y &&
            seed_y[bt_i] < PLAYER_Y + PLAYER_H &&
            seed_x[bt_i] + 1 >= player_x &&
            seed_x[bt_i] + 1 < player_x + 12) {
            seed_active[bt_i] = 0;
            return 1;
        }
        draw_seed(bt_i);
    }
    return 0;
}

/* ---------------- onda de tomates ---------------- */
static int move_interval(void)
{
    int iv = 5 - (level_no >> 1);
    return iv < 2 ? 2 : iv;
}

static int wave_count(void)
{
    int n = 4 + level_no;
    return n > MAX_TOM ? MAX_TOM : n;
}

/* um passo do rolamento de todos os tomates */
static void tomatoes_step(void)
{
    int w;
    tomato_steps++;
    tomato_frame ^= 1;
    erase_all_tomatoes();
    for (tm_i = 0; tm_i < MAX_TOM; tm_i++) {
        if (!tomato_active[tm_i])
            continue;
        w = tom_w(tomato_hp[tm_i]);
        tomato_x[tm_i] += tomato_vx[tm_i];
        if (tomato_x[tm_i] < 2) {
            tomato_x[tm_i] = 2;
            tomato_vx[tm_i] = -tomato_vx[tm_i];
        }
        if (tomato_x[tm_i] + w > 126) {
            tomato_x[tm_i] = 126 - w;
            tomato_vx[tm_i] = -tomato_vx[tm_i];
        }
        if ((tomato_steps % VY_EVERY) == 0)
            tomato_y[tm_i] += 1;
    }
    draw_all_tomatoes();
    if ((tomato_steps & 3) == 0) {      /* tum do rolamento */
        roll_phase ^= 1;
        march_phase = roll_phase;
        sfx_start(5);
    }
}

/* contatos tomate x cidade/jogador; devolve:
 * 0 nada, 1 jogador atingido, 2 cidade destruida (fim),
 * 3 onda limpa pelo espatifamento na cidade */
static int tomato_contacts(void)
{
    int result = 0;
    for (tm_i = 0; tm_i < MAX_TOM; tm_i++) {
        if (!tomato_active[tm_i])
            continue;
        if (tomato_y[tm_i] + tom_h(tomato_hp[tm_i]) >= CITY_Y) {
            erase_tomato(tm_i);
            tomato_active[tm_i] = 0;
            tomatoes_alive--;
            houses_alive--;
            houses_destroyed++;
            sfx_start(3);
            draw_houses();
            draw_ground();
            if (houses_alive <= 0)
                return 2;
            if (tomatoes_alive <= 0)
                result = 3;
            continue;
        }
        if (tomato_y[tm_i] + tom_h(tomato_hp[tm_i]) > PLAYER_Y &&
            tomato_y[tm_i] < PLAYER_Y + PLAYER_H &&
            tomato_x[tm_i] < player_x + 12 &&
            tomato_x[tm_i] + tom_w(tomato_hp[tm_i]) > player_x) {
            erase_tomato(tm_i);
            tomato_active[tm_i] = 0;
            tomatoes_alive--;
            tomatoes_killed++;
            return 1;
        }
    }
    return result;
}

/* ---------------- cena e ondas ---------------- */
static int sc_i;

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    draw_ground();
    draw_houses();
    draw_all_tomatoes();
    draw_player(player_x);
}

static void init_level(void)
{
    int n = wave_count();
    for (sc_i = 0; sc_i < MAX_TOM; sc_i++) {
        tomato_active[sc_i] = sc_i < n;
        tomato_hp[sc_i] = 3;
        tomato_x[sc_i] = 8 + (sc_i & 3) * 30;
        tomato_y[sc_i] = SPAWN_Y + (sc_i >> 2) * TOM_ROW_DY;
        /* mesmo sentido por fileira: mantem o espacamento */
        tomato_vx[sc_i] = (sc_i >> 2) ? -1 : 1;
        if (level_no >= 4 && (sc_i >> 2) == 0)
            tomato_vx[sc_i] = 2;
        if (level_no >= 6 && (sc_i >> 2) != 0)
            tomato_vx[sc_i] = -2;
    }
    tomatoes_alive = n;
    tomato_timer = move_interval();
    tomato_frame = 0;
    seed_timer = 60;
    for (sc_i = 0; sc_i < MAX_BULLETS; sc_i++)
        bullet_active[sc_i] = 0;
    for (sc_i = 0; sc_i < MAX_SEEDS; sc_i++)
        seed_active[sc_i] = 0;
    player_x = 58;
    draw_hud_frame();
    draw_scene();
    draw_hud();
}

static void wait_frames(int n)
{
    int i, dt;
    for (i = 0; i < n; i++) {
        dt = frame_wait();
        frame_no++;
        sfx_tick(dt);
        prev_input = read_input();
    }
}

static void explosion(int x, int y, int w, int h)
{
    rect_fast(x, y, w, h, COL_RED);
    rect_fast(x + 2, y + 1, w - 4, h - 2, COL_YELLOW);
    plot(x - 2, y + 1, COL_RED);
    plot(x + w + 1, y + 2, COL_RED);
    plot(x + w / 2, y - 2, COL_YELLOW);
}

/* jogador atingido; devolve 1 se a partida acabou */
static int handle_player_hit(void)
{
    player_hits++;
    lives--;
    clear_projectiles();
    explosion(player_x, PLAYER_Y, 12, PLAYER_H);
    sfx_start(3);
    draw_hud();
    wait_frames(40);
    sound_off();
    if (lives <= 0) {
        game_over = 1;
        return 1;
    }
    rect_fast(player_x - 3, PLAYER_Y - 3, 18, PLAYER_H + 3,
              COL_BLUE);
    draw_houses();
    draw_ground();
    /* respiro: tomates recuam um pouco */
    erase_all_tomatoes();
    for (sc_i = 0; sc_i < MAX_TOM; sc_i++)
        if (tomato_active[sc_i]) {
            tomato_y[sc_i] -= KNOCK_UP;
            if (tomato_y[sc_i] < HUD_H + 2)
                tomato_y[sc_i] = HUD_H + 2;
        }
    draw_all_tomatoes();
    player_x = 58;
    draw_player(player_x);
    prev_input = 0xFFFF;
    return 0;
}

/* onda limpa: faixa, reconstrucao a cada duas ondas */
static void wave_cleared_banner(void)
{
    int repaired = 0;
    level_clears++;
    clear_projectiles();
    if ((level_no & 1) == 0 && houses_alive < HOUSES) {
        houses_alive++;
        repaired = 1;
    }
    rect_fast(24, BANNER_Y, 80, 20, COL_GREEN);
    rect_fast(26, BANNER_Y + 2, 76, 16, COL_BLUE);
    draw_text_c(BANNER_Y + 4, "ONDA LIMPA!", COL_YELLOW, 1);
    if (repaired)
        draw_text_c(BANNER_Y + 11, "CASA RECONSTRUIDA", COL_GREEN, 1);
    else {
        draw_text(44, BANNER_Y + 11, "ONDA", COL_GREEN, 1);
        draw_num(64, BANNER_Y + 11, level_no + 1, 2, COL_YELLOW);
    }
    sfx_start(4);
    draw_hud();
    wait_frames(44);
    sound_off();
}

/* devolve 1 se limpou a onda, 0 se a partida acabou */
static int play_level(void)
{
    int input, dt, step, new_x, slot, contact;
    init_level();
    prev_input = 0xFFFF;
    for (;;) {
        dt = frame_wait();
        frame_no++;
        input = read_input();
        for (step = 0; step < dt; step++) {
            /* jogador */
            new_x = player_x;
            if (input & MOVE_LEFT) new_x -= 2;
            if (input & MOVE_RIGHT) new_x += 2;
            if (new_x < 2) new_x = 2;
            if (new_x > 114) new_x = 114;
            if (new_x != player_x) {
                erase_player(player_x);
                player_x = new_x;
                draw_player(player_x);
            }
            if ((input & MOVE_FIRE) && !(prev_input & MOVE_FIRE)) {
                for (slot = 0; slot < MAX_BULLETS; slot++)
                    if (!bullet_active[slot]) {
                        bullet_active[slot] = 1;
                        bullet_x[slot] = player_x + 5;
                        bullet_y[slot] = PLAYER_Y - 6;
                        shots_fired++;
                        draw_bullet(slot);
                        sfx_start(1);
                        break;
                    }
            }
            prev_input = input;

            if (update_bullets()) {         /* onda limpa */
                wave_cleared_banner();
                return 1;
            }
            if (update_seeds()) {           /* semente acertou */
                if (handle_player_hit())
                    return 0;
                break;
            }
            /* sementes dos tomates */
            if (--seed_timer <= 0) {
                int iv = 56 - level_no * 4;
                seed_timer = iv < 24 ? 24 : iv;
                spawn_seed();
            }
            /* rolamento dos tomates */
            if (--tomato_timer <= 0) {
                tomato_timer = move_interval();
                tomatoes_step();
                contact = tomato_contacts();
                if (contact == 1) {         /* tomate no jogador */
                    if (tomatoes_alive <= 0) {
                        wave_cleared_banner();
                        return 1;
                    }
                    if (handle_player_hit())
                        return 0;
                    break;
                }
                if (contact == 2) {         /* cidade destruida */
                    game_over = 1;
                    clear_projectiles();
                    explosion(52, CITY_Y - 4, 24,
                              GROUND_Y - CITY_Y + 4);
                    sfx_start(3);
                    wait_frames(40);
                    sound_off();
                    return 0;
                }
                if (contact == 3) {         /* ultimo espatifou */
                    wave_cleared_banner();
                    return 1;
                }
            }
        }
        sfx_tick(dt);
        draw_hud();
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    level_no = 1;
    houses_alive = HOUSES;
    player_x = 58;
    tomato_frame = 0;
    for (scr_i = 0; scr_i < MAX_TOM; scr_i++) {
        tomato_active[scr_i] = scr_i < 4;
        tomato_hp[scr_i] = scr_i == 3 ? 1 : (scr_i == 2 ? 2 : 3);
        tomato_x[scr_i] = 10 + scr_i * 30;
        tomato_vx[scr_i] = 1;
    }
    for (scr_i = 0; scr_i < MAX_BULLETS; scr_i++)
        bullet_active[scr_i] = 0;
    for (scr_i = 0; scr_i < MAX_SEEDS; scr_i++)
        seed_active[scr_i] = 0;
#ifdef GR_MODE
    for (scr_i = 0; scr_i < 4; scr_i++)
        tomato_y[scr_i] = 15;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(1, "KILLER TOMATOES", COL_RED, 2);
    rect_fast(0, 12, 128, 1, COL_GREEN);
    draw_all_tomatoes();
    draw_text_c(28, "OS TOMATES VEM AI!", COL_YELLOW, 1);
    draw_text_c(36, "O P MOVEM - M ATIRA", COL_GREEN, 1);
    draw_text_c(44, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_houses();
    draw_ground();
#else
    for (scr_i = 0; scr_i < 4; scr_i++)
        tomato_y[scr_i] = 104;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(6, "ATTACK OF THE", COL_YELLOW, 2);
    draw_text_c(22, "KILLER", COL_RED, 3);
    draw_text_c(40, "TOMATOES", COL_RED, 3);
    rect_fast(0, 58, 128, 1, COL_GREEN);
    draw_text_c(64, "OS TOMATES GIGANTES", COL_YELLOW, 1);
    draw_text_c(72, "ROLAM PARA A CIDADE!", COL_YELLOW, 1);
    draw_text_c(82, "GIGANTE 30 MEDIO 50 PEQUENO 80",
                COL_GREEN, 1);
    draw_text_c(90, "O P MOVEM - M ATIRA", COL_GREEN, 1);
    draw_all_tomatoes();
    draw_player(player_x);
    draw_houses();
    draw_ground();
    draw_text_c(186, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 15) == 0) {     /* tomates rolando */
            erase_all_tomatoes();
            tomato_frame ^= 1;
            draw_all_tomatoes();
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
    draw_text(30, 38, "ONDA", COL_GREEN, 1);
    draw_num(58, 38, level_no, 2, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_text(30, 94, "PONTOS", COL_GREEN, 1);
    draw_num(58, 94, score, 5, COL_YELLOW);
    draw_text(30, 104, "RECORDE", COL_GREEN, 1);
    draw_num(58, 104, hi_score, 5, COL_YELLOW);
    draw_text(30, 114, "ONDA", COL_GREEN, 1);
    draw_num(58, 114, level_no, 2, COL_YELLOW);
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
        tomatoes_killed = 0;
        shots_fired = 0;
        player_hits = 0;
        houses_alive = HOUSES;
        houses_destroyed = 0;
        tomato_steps = 0;
        level_clears = 0;
        game_over = 0;
        next_extra = 5000;
        mirror_score();
        while (play_level())
            level_no++;
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
