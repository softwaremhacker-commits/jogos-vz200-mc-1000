/*
 * ASTRO SAVE MC-1000 - conversao para o CCE MC-1000
 * --------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Astro Save", jogo do catalogo do
 * VZ-200. Como a mecanica exata do original e obscura,
 * esta versao recria um arcade generico de resgate
 * espacial: uma nave recolhe astronautas e capsulas a
 * deriva desviando de asteroides, com o combustivel
 * caindo sem parar. Codigo, desenhos, cenario e sons sao
 * originais, escritos do zero em C (z88dk, alvo +mc1000);
 * nenhum codigo ou grafico de nenhum programa original
 * foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: nave, asteroides, capsulas e
 *    HUD reescalados. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Moon
 * Patrol / Alien Escape, ja no aparelho): modo de jogo do
 * MC-1000 (fita principal com -subtype=gaming, TLOAD,
 * origem 0x0100, entrada 0x0200, pagina 0x0100-0x01FF
 * reinicializada, placar espelhado em MC_SCOREA/MC_SCOREB,
 * IRQ da ROM nao encadeada, IRQ propria de 368 Hz so
 * contando ticks), MC6847 com VRAM direta em 0x8000 e
 * CSS=0 (0=verde nave/resgate/solo, 1=amarelo HUD/
 * estrelas/combustivel, 2=azul espaco, 3=vermelho
 * asteroides/alertas), desenho incremental (cenario
 * desenhado uma vez; so os objetos moveis sao apagados
 * pelo fundo procedural e redesenhados quando mudam de
 * pixel; estrelas e solo rolam em parallax), AY-3-8910
 * direto com reg7 reescrito a cada varredura da matriz,
 * e joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 * esquerda=Y, direita=1, fogo=9): quem comeca escolhe o
 * modo -- fogo = joystick, M/espaco = teclado (Q sobe,
 * A desce, O/P esquerda/direita, M/espaco atira). Sem
 * isso Q (mesmo ponto do "baixo" do joystick) brigaria
 * com a subida.
 *
 * Regras (um jogador):
 *  - A nave voa livre pela tela; astronautas e capsulas
 *    derivam em direcao a ela, ondulando devagar.
 *    Recolher astronauta vale +200, capsula +150.
 *  - Cada nivel pede uma cota de salvamentos
 *    (2 + nivel, no maximo 8): cumprir a cota rende
 *    bonus, enche um pouco o tanque e deixa o campo mais
 *    povoado e rapido.
 *  - Asteroides grandes e pequenos derivam de frente:
 *    atirar vale +100/+50, bater perde uma nave. O tiro
 *    nao atinge astronautas nem capsulas.
 *  - O combustivel cai sem parar: pegar o galao amarelo
 *    enche +30 e vale +50. Sem combustivel, perde a nave.
 *  - 3 naves, extra a cada 5000 pontos.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define IN_LEFT   1
#define IN_RIGHT  2
#define IN_JUMP   4             /* sobe */
#define IN_DOWN   8
#define IN_FIRE   16

#define COL_GREEN   0           /* nave, resgate, solo, planeta */
#define COL_YELLOW  1           /* HUD, estrelas, combustivel */
#define COL_BLUE    2           /* espaco */
#define COL_RED     3           /* asteroides, alertas */

#define MAXENT      8
#define MAXBUL      4
#define MAXEBUL     4
/* cota de salvamentos do nivel: 2 + nivel, maximo 8 */
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define SURF_H      5
#define SHIP_W      16
#define SHIP_H      7
#define BIG_W     14
#define BIG_H     6
#define ROCK_W      9
#define ROCK_H      7
#define POD_W       8
#define POD_H       7
#define WAVE_AMP    3
#define PLANET_X    104
#define PLANET_Y    17
#define BANNER_Y    20
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define SURF_H      14
#define SHIP_W      18
#define SHIP_H      11
#define BIG_W     16
#define BIG_H     9
#define ROCK_W      11
#define ROCK_H      10
#define POD_W       9
#define POD_H       11
#define WAVE_AMP    6
#define PLANET_X    100
#define PLANET_Y    34
#define BANNER_Y    78
#endif
#define PLAY_TOP    HUD_H
#define PLAY_BOT    (SCREEN_H - SURF_H)

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;
int ship_x16, ship_y16;
int scroll_dx;                  /* p/ o ronco do motor no AY */
int score;
int lives;
int level;
int level_dist;
int fuel;                       /* 0..100 */
int crashed;
int big_shot;
int rocks_shot;
int fuel_taken;
int rescues;
int capsules;
int rescues_level;  /* salvamentos no nivel atual */
int quota;          /* cota do nivel atual */
int shots_fired;
int spawn_in;
int ent_type[MAXENT];           /* 0 livre 1 asteroide grande
                                   2 asteroide 3 combustivel
                                   4 astronauta 5 capsula */
int ent_x[MAXENT], ent_y[MAXENT];
int ent_x16[MAXENT], ent_base_y[MAXENT];
int bul_active[MAXBUL], bul_x[MAXBUL], bul_y[MAXBUL];
int bul_x16[MAXBUL];
int ebul_active[MAXEBUL], ebul_x[MAXEBUL], ebul_y[MAXEBUL];
int ebul_x16[MAXEBUL], ebul_y16[MAXEBUL];
int invuln_frames;
int game_state;                 /* 0 titulo 1 jogo 2 explosao 3 fim */
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int fire_cool;
static int fuel_acc;
static int msg_timer;
static char msg_buf[20];
int ent_vx[MAXENT];             /* 1/16 px por quadro, negativo */
int ent_fired[MAXENT];
static int ent_phase[MAXENT];
int ebul_vy[MAXEBUL];
int ebul_cool;
static int crash_timer;
static int crash_x, crash_y;
static int lowfuel_beep;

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
 * Canal A: efeitos. Canal B: motor da nave.
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida, IOB
 * entrada, tons A/B ligados, ruido so no C; a varredura da
 * matriz reescreve o mesmo valor, som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind; /* 1 tiro 2 explosao 3 coleta 4 fanfarra
                        5 acerto 6 alerta */

#define ay_write(reg, val) \
    do { z80_outp(0x20, (reg)); z80_outp(0x60, (val)); } while (0)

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
    sfx_frames = (kind == 1) ? 7 : (kind == 2) ? 36 :
                 (kind == 3) ? 12 : (kind == 4) ? 44 :
                 (kind == 5) ? 14 : 6;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt, int engine)
{
    if (sfx_frames > 0) {
        sfx_period = 95; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* tiro: zap descendente */
            sfx_period = 90 + (7 - sfx_frames) * 55; sfx_vol = 9;
        } else if (sfx_kind == 2) { /* explosao */
            sfx_period = 640 - sfx_frames * 13; sfx_vol = 12;
        } else if (sfx_kind == 3) { /* coleta: sobe */
            sfx_period = 420 - (12 - sfx_frames) * 26; sfx_vol = 8;
        } else if (sfx_kind == 4) { /* fanfarra (nivel/resgate) */
            static const int n4[6] = { 255, 191, 152, 127, 95, 95 };
            sfx_period = n4[(44 - sfx_frames) >> 3]; sfx_vol = 11;
        } else if (sfx_kind == 5) { /* acerto em asteroide */
            static const int n5[3] = { 152, 114, 76 };
            sfx_period = n5[(14 - sfx_frames) / 5]; sfx_vol = 10;
        } else {                    /* alerta: baque grave */
            sfx_period = 480; sfx_vol = 7;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 2 && sfx_frames > 0)
        ay_noise(7, 13);
    else
        ay_noise(16, 0);
    if (engine && !(sfx_kind == 2 && sfx_frames > 0))
        ay_tone(1, 380 - scroll_dx * 80, 3);    /* motor */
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

static int input_fire_joy;
static int input_fire_key;
static int ri_input;
static unsigned char ri_y1;
static const unsigned char *ri_kp;

static int read_input(void)
{
    static const unsigned char keys[12] = {
        0x7F, 0x02, IN_LEFT,        /* O */
        0xFE, 0x04, IN_RIGHT,       /* P */
        0xDF, 0x02, IN_FIRE,        /* M */
        0xEF, 0x08, IN_FIRE         /* espaco */
    };
    ri_input = 0;
    ri_y1 = scan_line(0xFD);
    if (ri_y1 & 0x02) ri_input |= IN_JUMP;   /* joystick sobe ou I */
    if (ri_y1 & 0x04)                /* Q = desce do joystick */
        ri_input |= control_joystick_mode ? IN_DOWN : IN_JUMP;
    if (ri_y1 & 0x01) ri_input |= IN_DOWN;   /* A */
    if (ri_y1 & 0x08) ri_input |= IN_LEFT;   /* joystick esq ou Y */
    if (ri_y1 & 0x10) ri_input |= IN_RIGHT;  /* joystick dir ou 1 */
    input_fire_joy = (ri_y1 & 0x20) != 0;   /* fogo ou 9 */
    if (input_fire_joy) ri_input |= IN_FIRE;
    input_fire_key = 0;
    for (ri_kp = keys; ri_kp < keys + 12; ri_kp += 3)
        if (scan_line(ri_kp[0]) & ri_kp[1]) {
            ri_input |= ri_kp[2];
            if (ri_kp[2] == IN_FIRE)
                input_fire_key = 1;
        }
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

static void set_msg(const char *s)
{
    strncpy(msg_buf, s, sizeof(msg_buf) - 1);
    msg_buf[sizeof(msg_buf) - 1] = 0;
    msg_timer = 55;
}

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_extra) {
        next_extra += 5000;
        if (lives < 5) lives++;
        set_msg("VIDA EXTRA!");
        sfx_start(4);
    }
    mirror_score();
}

/* ---------------- cenario: estrelas, planeta, solo -------
 * Fundo procedural em parallax: estrelas rolam devagar, o
 * solo do planeta embaixo rola rapido, um planeta verde fica
 * ao longe. Tudo desenho original. */
#define NSTAR 24
#define NPEB  12
static unsigned char star_x[NSTAR], star_y[NSTAR];
static signed char peb_x[NPEB];
static unsigned char peb_y[NPEB];
static int bg_i;

static void draw_planet(void)
{
#ifdef GR_MODE
    rect_fast(PLANET_X + 3, PLANET_Y, 14, 2, COL_GREEN);
    rect_fast(PLANET_X, PLANET_Y + 2, 20, 3, COL_GREEN);
    rect_fast(PLANET_X + 3, PLANET_Y + 5, 14, 2, COL_GREEN);
    rect_fast(PLANET_X + 5, PLANET_Y + 2, 5, 2, COL_YELLOW);
    plot(PLANET_X + 14, PLANET_Y + 4, COL_BLUE);
#else
    rect_fast(PLANET_X + 4, PLANET_Y, 16, 4, COL_GREEN);
    rect_fast(PLANET_X, PLANET_Y + 4, 24, 10, COL_GREEN);
    rect_fast(PLANET_X + 4, PLANET_Y + 14, 16, 4, COL_GREEN);
    rect_fast(PLANET_X + 6, PLANET_Y + 5, 7, 4, COL_YELLOW);
    rect_fast(PLANET_X + 16, PLANET_Y + 10, 4, 3, COL_BLUE);
    plot(PLANET_X + 10, PLANET_Y + 12, COL_RED);
#endif
}

static void init_background(void)
{
    for (bg_i = 0; bg_i < NSTAR; bg_i++) {
        star_x[bg_i] = rnd(128);
        star_y[bg_i] = PLAY_TOP + 2 +
                       rnd(PLAY_BOT - PLAY_TOP - 4);
    }
    for (bg_i = 0; bg_i < NPEB; bg_i++) {
        peb_x[bg_i] = rnd(128);
        peb_y[bg_i] = PLAY_BOT + 2 + rnd(SURF_H - 3);
    }
}

static int eb_x, eb_y, eb_w, eb_h, eb_x2, eb_y2, eb_i;

/* apaga um retangulo repintando o fundo procedural (espaco,
 * solo, linha da superficie, estrelas e pedrinhas dentro
 * dele; o planeta e redesenhado inteiro se o retangulo o
 * alcanca) */
static void erase_bg(int x, int y, int w, int h)
{
    eb_x = x; eb_y = y; eb_w = w; eb_h = h;
    if (eb_y < HUD_H) { eb_h -= HUD_H - eb_y; eb_y = HUD_H; }
    if (eb_y + eb_h > SCREEN_H) eb_h = SCREEN_H - eb_y;
    if (eb_h <= 0 || eb_w <= 0)
        return;
    eb_x2 = eb_x + eb_w;
    eb_y2 = eb_y + eb_h;
    if (eb_y < PLAY_BOT)
        rect_fast(eb_x, eb_y, eb_w,
                  (eb_y2 < PLAY_BOT ? eb_y2 : PLAY_BOT) - eb_y,
                  COL_BLUE);
    if (eb_y2 > PLAY_BOT)
        rect_fast(eb_x, eb_y > PLAY_BOT ? eb_y : PLAY_BOT, eb_w,
                  eb_y2 - (eb_y > PLAY_BOT ? eb_y : PLAY_BOT),
                  COL_GREEN);
    if (eb_y <= PLAY_BOT && eb_y2 > PLAY_BOT)
        rect_fast(eb_x, PLAY_BOT, eb_w, 1, COL_YELLOW);
    if (eb_x2 > PLANET_X && eb_x < PLANET_X + 24 &&
        eb_y2 > PLANET_Y && eb_y < PLANET_Y + 20)
        draw_planet();
    if (eb_y < PLAY_BOT)
    for (eb_i = 0; eb_i < NSTAR; eb_i++)
        if (star_x[eb_i] >= eb_x && star_x[eb_i] < eb_x2 &&
            star_y[eb_i] >= eb_y && star_y[eb_i] < eb_y2)
            plot(star_x[eb_i], star_y[eb_i], COL_YELLOW);
    if (eb_y2 > PLAY_BOT)
    for (eb_i = 0; eb_i < NPEB; eb_i++)
        if (peb_x[eb_i] >= eb_x && peb_x[eb_i] < eb_x2 &&
            peb_y[eb_i] >= eb_y && peb_y[eb_i] < eb_y2)
            rect_fast(peb_x[eb_i], peb_y[eb_i], 2, 1, COL_YELLOW);
}

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    for (bg_i = 0; bg_i < NSTAR; bg_i++)
        plot(star_x[bg_i], star_y[bg_i], COL_YELLOW);
    draw_planet();
    rect_fast(0, PLAY_BOT, 128, SURF_H, COL_GREEN);
    rect_fast(0, PLAY_BOT, 128, 1, COL_YELLOW);
    for (bg_i = 0; bg_i < NPEB; bg_i++)
        rect_fast(peb_x[bg_i], peb_y[bg_i], 2, 1, COL_YELLOW);
}

static int star_phase, peb_phase;

/* rola o fundo em parallax; chamado depois de apagar os
 * objetos moveis e antes de redesenha-los */
static void scroll_background(void)
{
    if (++star_phase >= 4) star_phase = 0;
    peb_phase ^= 1;
    for (bg_i = star_phase; bg_i < NSTAR; bg_i += 4) {
        plot(star_x[bg_i], star_y[bg_i], COL_BLUE);
        if (star_x[bg_i] == 0) {
            star_x[bg_i] = 127;
            star_y[bg_i] = PLAY_TOP + 2 +
                           rnd(PLAY_BOT - PLAY_TOP - 4);
        } else
            star_x[bg_i]--;
        plot(star_x[bg_i], star_y[bg_i], COL_YELLOW);
    }
    for (bg_i = peb_phase; bg_i < NPEB; bg_i += 2) {
        rect_fast(peb_x[bg_i], peb_y[bg_i], 2, 1, COL_GREEN);
        peb_x[bg_i] -= 3;
        if (peb_x[bg_i] < -2) {
            peb_x[bg_i] = 124 + rnd(3);
            peb_y[bg_i] = PLAY_BOT + 2 + rnd(SURF_H - 3);
        }
        rect_fast(peb_x[bg_i], peb_y[bg_i], 2, 1, COL_YELLOW);
    }
}

/* ---------------- desenhos dos objetos (originais) ------- */
static int dr_i;

static void draw_ship(int x, int y)
{
#ifdef GR_MODE
    rect_fast(x + 3, y + 2, 9, 3, COL_GREEN);       /* fuselagem */
    rect_fast(x + 12, y + 3, 4, 1, COL_GREEN);      /* bico */
    rect_fast(x + 6, y + 1, 4, 1, COL_YELLOW);      /* cabine */
    rect_fast(x + 1, y, 4, 2, COL_RED);             /* asa cima */
    rect_fast(x + 1, y + 5, 4, 2, COL_RED);         /* asa baixo */
    plot(x, y + 3, (frame_no & 2) ? COL_YELLOW : COL_RED);
#else
    rect_fast(x + 3, y + 4, 10, 3, COL_GREEN);      /* fuselagem */
    rect_fast(x + 13, y + 5, 5, 1, COL_GREEN);      /* bico */
    rect_fast(x + 6, y + 2, 5, 2, COL_YELLOW);      /* cabine */
    rect_fast(x + 8, y + 3, 2, 1, COL_BLUE);        /* janela */
    rect_fast(x + 1, y, 5, 4, COL_RED);             /* asa cima */
    rect_fast(x + 1, y + 7, 5, 4, COL_RED);         /* asa baixo */
    rect_fast(x + 3, y + 1, 2, 1, COL_YELLOW);
    rect_fast(x + 3, y + 9, 2, 1, COL_YELLOW);
    plot(x, y + 5, (frame_no & 2) ? COL_YELLOW : COL_RED);
    plot(x + 1, y + 5, COL_YELLOW);                 /* chama */
#endif
}

static void draw_bigrock(int x, int y, int phase)
{
    /* asteroide grande, girando devagar (crateras andam) */
#ifdef GR_MODE
    rect_fast(x + 3, y, 8, 1, COL_RED);
    rect_fast(x, y + 1, 14, 4, COL_RED);
    rect_fast(x + 3, y + 5, 8, 1, COL_RED);
    plot(x + 3 + (phase & 3), y + 2, COL_YELLOW);
    plot(x + 10 - (phase & 3), y + 3, COL_BLUE);
    plot(x + 6, y + 4, COL_BLUE);
#else
    rect_fast(x + 4, y, 8, 2, COL_RED);
    rect_fast(x + 1, y + 2, 14, 5, COL_RED);
    rect_fast(x + 4, y + 7, 8, 2, COL_RED);
    rect_fast(x + 3 + (phase & 3), y + 3, 2, 2, COL_YELLOW);
    plot(x + 11 - (phase & 3), y + 5, COL_BLUE);
    plot(x + 7, y + 4, COL_BLUE);
    plot(x + 5, y + 6, COL_YELLOW);
#endif
}

static void draw_rock(int x, int y, int phase)
{
#ifdef GR_MODE
    rect_fast(x + 2, y, 5, 1, COL_RED);
    rect_fast(x, y + 1, 9, 5, COL_RED);
    rect_fast(x + 2, y + 6, 5, 1, COL_RED);
    plot(x + 2 + (phase & 3), y + 2, COL_YELLOW);
    plot(x + 6 - (phase & 3), y + 4, COL_BLUE);
#else
    rect_fast(x + 3, y, 5, 2, COL_RED);
    rect_fast(x, y + 2, 11, 6, COL_RED);
    rect_fast(x + 3, y + 8, 5, 2, COL_RED);
    rect_fast(x + 2 + (phase & 3), y + 3, 2, 2, COL_YELLOW);
    plot(x + 8 - (phase & 3), y + 6, COL_BLUE);
    plot(x + 5, y + 5, COL_BLUE);
#endif
}

static void draw_fuel(int x, int y)
{
#ifdef GR_MODE
    rect_fast(x + 1, y + 1, 6, 6, COL_YELLOW);      /* galao */
    rect_fast(x + 3, y, 2, 1, COL_RED);             /* tampa */
    rect_fast(x + 3, y + 3, 2, 2, COL_RED);         /* marca */
#else
    rect_fast(x + 1, y + 2, 7, 9, COL_YELLOW);      /* galao */
    rect_fast(x + 3, y, 3, 2, COL_RED);             /* tampa */
    rect_fast(x + 3, y + 5, 3, 3, COL_RED);         /* marca */
    rect_fast(x + 1, y + 2, 7, 1, COL_GREEN);
#endif
}

static void draw_rescue(int x, int y)
{
    /* astronauta a deriva: capacete amarelo, corpo verde;
     * pisca a luz vermelha do peito */
#ifdef GR_MODE
    rect_fast(x + 2, y, 4, 3, COL_YELLOW);
    rect_fast(x + 3, y + 1, 2, 1, COL_BLUE);
    rect_fast(x + 2, y + 3, 4, 3, COL_GREEN);
    plot(x + 3, y + 4, (frame_no & 4) ? COL_RED : COL_YELLOW);
    plot(x + 1, y + 4, COL_GREEN);
    plot(x + 6, y + 4, COL_GREEN);
    plot(x + 2, y + 6, COL_GREEN);
    plot(x + 5, y + 6, COL_GREEN);
#else
    rect_fast(x + 2, y, 5, 4, COL_YELLOW);
    rect_fast(x + 3, y + 1, 3, 2, COL_BLUE);
    rect_fast(x + 2, y + 4, 5, 4, COL_GREEN);
    plot(x + 4, y + 5, (frame_no & 4) ? COL_RED : COL_YELLOW);
    rect_fast(x, y + 5, 2, 1, COL_GREEN);
    rect_fast(x + 7, y + 5, 2, 1, COL_GREEN);
    rect_fast(x + 2, y + 8, 2, 3, COL_GREEN);
    rect_fast(x + 5, y + 8, 2, 3, COL_GREEN);
#endif
}

static void draw_capsule(int x, int y)
{
    /* capsula a deriva: casco verde, janela amarela,
     * luz vermelha piscando na ponta */
#ifdef GR_MODE
    rect_fast(x + 2, y, 4, 1, COL_GREEN);
    rect_fast(x + 1, y + 1, 6, 5, COL_GREEN);
    rect_fast(x + 3, y + 2, 2, 2, COL_YELLOW);
    plot(x + 3, y + 5, (frame_no & 4) ? COL_RED : COL_YELLOW);
    plot(x + 1, y + 6, COL_RED);
    plot(x + 6, y + 6, COL_RED);
#else
    rect_fast(x + 2, y, 5, 2, COL_GREEN);
    rect_fast(x + 1, y + 2, 7, 6, COL_GREEN);
    rect_fast(x + 3, y + 3, 3, 2, COL_YELLOW);
    plot(x + 4, y + 6, (frame_no & 4) ? COL_RED : COL_YELLOW);
    rect_fast(x + 1, y + 8, 2, 3, COL_RED);
    rect_fast(x + 6, y + 8, 2, 3, COL_RED);
#endif
}

static int ent_w(int type)
{
    return type == 1 ? BIG_W : type == 2 ? ROCK_W : POD_W;
}

static int ent_h(int type)
{
    return type == 1 ? BIG_H : type == 2 ? ROCK_H : POD_H;
}

static void draw_ent(int i)
{
    if (ent_type[i] == 1)
        draw_bigrock(ent_x[i], ent_y[i], ent_phase[i] >> 3);
    else if (ent_type[i] == 2)
        draw_rock(ent_x[i], ent_y[i], ent_phase[i] >> 2);
    else if (ent_type[i] == 3)
        draw_fuel(ent_x[i], ent_y[i]);
    else if (ent_type[i] == 4)
        draw_rescue(ent_x[i], ent_y[i]);
    else if (ent_type[i] == 5)
        draw_capsule(ent_x[i], ent_y[i]);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_fuel, hud_last_msg;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 1, "NIVEL", COL_YELLOW, 1);
    draw_text(2, 8, "COMB", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 2, "NIVEL", COL_YELLOW, 1);
    draw_text(2, 11, "COMB", COL_YELLOW, 1);
    draw_text(82, 11, "RECORDE", COL_GREEN, 1);
    draw_num(112, 11, hi_score, 5, COL_GREEN);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_fuel = hud_last_msg = -1;
}

static void draw_hud(void)
{
#ifdef GR_MODE
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 1, 22, 5, COL_BLUE);
        draw_num(26, 1, score, 5, COL_YELLOW);
    }
    if (level != hud_last_level) {
        hud_last_level = level;
        rect_fast(80, 1, 10, 5, COL_BLUE);
        draw_num(80, 1, level, 2, COL_RED);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(96, 1, 30, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(96 + hud_i * 6, 2, 5, 2, COL_GREEN);
            plot(101 + hud_i * 6, 2, COL_YELLOW);
        }
    }
    if (fuel != hud_last_fuel) {
        hud_last_fuel = fuel;
        rect_fast(18, 8, 42, 5, COL_GREEN);
        if (fuel > 0)
            rect_fast(18, 8, fuel * 42 / 100, 5,
                      fuel <= 20 ? COL_RED : COL_YELLOW);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(64, 8, 64, 5, COL_BLUE);
        if (hud_i)
            draw_text(64, 8, msg_buf, COL_GREEN, 1);
    }
#else
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 2, 22, 5, COL_BLUE);
        draw_num(26, 2, score, 5, COL_YELLOW);
    }
    if (level != hud_last_level) {
        hud_last_level = level;
        rect_fast(80, 2, 10, 5, COL_BLUE);
        draw_num(80, 2, level, 2, COL_RED);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(96, 2, 30, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(96 + hud_i * 6, 3, 5, 2, COL_GREEN);
            plot(101 + hud_i * 6, 3, COL_YELLOW);
        }
    }
    if (fuel != hud_last_fuel) {
        hud_last_fuel = fuel;
        rect_fast(18, 11, 42, 5, COL_GREEN);
        if (fuel > 0)
            rect_fast(18, 11, fuel * 42 / 100, 5,
                      fuel <= 20 ? COL_RED : COL_YELLOW);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(2, 18, 110, 5, COL_BLUE);
        if (hud_i)
            draw_text(2, 18, msg_buf, COL_GREEN, 1);
    }
#endif
}

/* ---------------- logica do jogo ---------------- */
static int gi, gj, gdt, ginput, gprev;
static int wave_tab[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };

static int overlap(int ax, int ay, int aw, int ah,
                   int bx, int by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw &&
           ay < by + bh && by < ay + ah;
}

static int level_quota(void)
{
    int q = 2 + level;
    if (q > 8)
        q = 8;
    return q;
}

/* mensagem "SALVO n/cota +pts" montada a mao (sem stdio) */
static void set_msg_rescue(int pts)
{
    char *m = msg_buf;
    const char *t = "SALVO ";
    while (*t)
        *m++ = *t++;
    *m++ = (char)('0' + rescues_level);
    *m++ = '/';
    *m++ = (char)('0' + quota);
    *m++ = ' ';
    *m++ = '+';
    *m++ = (char)('0' + pts / 100);
    *m++ = (char)('0' + (pts / 10) % 10);
    *m++ = '0';
    *m = 0;
    msg_timer = 55;
}

/* salvamento recolhido: pontua e, se a cota do nivel foi
 * cumprida, avanca o nivel com bonus e um pouco de tanque */
static void saved_one(int pts)
{
    rescues_level++;
    add_score(pts);
    set_msg_rescue(pts);
    sfx_start(4);
    if (rescues_level >= quota) {
        level++;
        quota = level_quota();
        rescues_level = 0;
        level_dist = 0;
        scroll_dx = level > 3 ? 3 : level;
        fuel += 20;
        if (fuel > 100)
            fuel = 100;
        add_score(200 + level * 50);
        set_msg("NIVEL COMPLETO!");
        sfx_start(4);
    }
}

static void spawn_ent(void)
{
    int r, type, any_fuel, lv;
    lv = level > 6 ? 6 : level;
    for (gi = 0; gi < MAXENT; gi++)
        if (!ent_type[gi])
            break;
    if (gi >= MAXENT)
        return;
    any_fuel = 0;
    for (gj = 0; gj < MAXENT; gj++)
        if (ent_type[gj] == 3)
            any_fuel = 1;
    r = rnd(100);
    if (fuel < 35 && !any_fuel)
        type = 3;               /* socorro: galao garantido */
    else if (r < 28 + lv * 2)
        type = 1;               /* asteroide grande */
    else if (r < 56 + lv * 2)
        type = 2;               /* asteroide */
    else if (r < 72)
        type = 4;               /* astronauta */
    else if (r < 85)
        type = 5;               /* capsula */
    else
        type = 3;               /* galao */
    ent_type[gi] = type;
    ent_x16[gi] = 128 << 4;
    ent_x[gi] = 128;
    ent_base_y[gi] = PLAY_TOP + 2 +
        rnd(PLAY_BOT - PLAY_TOP - ent_h(type) - 4);
    ent_y[gi] = ent_base_y[gi];
    ent_phase[gi] = rnd(32);
    ent_fired[gi] = 0;
    if (type == 1)
        ent_vx[gi] = -(15 + lv * 2 + rnd(8));
    else if (type == 2)
        ent_vx[gi] = -(12 + lv * 2 + rnd(8));
    else
        ent_vx[gi] = -14;       /* deriva lenta do resgate */
}

static void clear_field(void)
{
    for (gi = 0; gi < MAXENT; gi++)
        ent_type[gi] = 0;
    for (gi = 0; gi < MAXBUL; gi++)
        bul_active[gi] = 0;
    for (gi = 0; gi < MAXEBUL; gi++)
        ebul_active[gi] = 0;
}

static void reset_ship(void)
{
    ship_x16 = 14 << 4;
    ship_y16 = ((PLAY_TOP + PLAY_BOT - SHIP_H) >> 1) << 4;
    ship_x = ship_x16 >> 4;
    ship_y = ship_y16 >> 4;
    invuln_frames = 70;
}

static void start_crash(const char *why)
{
    crashed++;
    lives--;
    game_state = 2;
    crash_timer = 42;
    crash_x = ship_x;
    crash_y = ship_y;
    set_msg(why);
    sfx_start(2);
}

static void erase_movers(void)
{
    erase_bg(ship_x - 1, ship_y - 1, SHIP_W + 2, SHIP_H + 2);
    for (gi = 0; gi < MAXENT; gi++)
        if (ent_type[gi])
            erase_bg(ent_x[gi] - 1, ent_y[gi] - 1,
                     ent_w(ent_type[gi]) + 2,
                     ent_h(ent_type[gi]) + 2);
    for (gi = 0; gi < MAXBUL; gi++)
        if (bul_active[gi])
            erase_bg(bul_x[gi] - 1, bul_y[gi] - 1, 6, 3);
    for (gi = 0; gi < MAXEBUL; gi++)
        if (ebul_active[gi])
            erase_bg(ebul_x[gi] - 1, ebul_y[gi] - 1, 5, 3);
}

static void draw_movers(void)
{
    for (gi = 0; gi < MAXENT; gi++)
        if (ent_type[gi])
            draw_ent(gi);
    for (gi = 0; gi < MAXBUL; gi++)
        if (bul_active[gi])
            rect_fast(bul_x[gi], bul_y[gi], 4, 1, COL_YELLOW);
    for (gi = 0; gi < MAXEBUL; gi++)
        if (ebul_active[gi])
            rect_fast(ebul_x[gi], ebul_y[gi], 3, 1, COL_RED);
    if (game_state == 1 &&
        !(invuln_frames > 0 && (frame_no & 4)))
        draw_ship(ship_x, ship_y);
    if (game_state == 2) {      /* explosao */
        int r = 4 + (42 - crash_timer) / 3;
        rect_fast(crash_x + 4, crash_y - r, 8, 2, COL_RED);
        rect_fast(crash_x + 4, crash_y + SHIP_H + r - 2, 8, 2,
                  COL_RED);
        rect_fast(crash_x - r, crash_y + 2, 3, SHIP_H - 4,
                  COL_YELLOW);
        rect_fast(crash_x + SHIP_W + r - 3, crash_y + 2, 3,
                  SHIP_H - 4, COL_YELLOW);
        rect_fast(crash_x + 3, crash_y + 2, SHIP_W - 6,
                  SHIP_H - 4, (frame_no & 2) ? COL_RED : COL_YELLOW);
    }
}

static void play_game(void)
{
    score = 0;
    lives = 3;
    level = 1;
    level_dist = 0;
    fuel = 100;
    crashed = 0;
    big_shot = rocks_shot = fuel_taken = rescues = 0;
    capsules = 0;
    rescues_level = 0;
    quota = level_quota();
    shots_fired = 0;
    next_extra = 5000;
    fire_cool = 0;
    ebul_cool = 90;
    fuel_acc = 0;
    msg_timer = 0;
    msg_buf[0] = 0;
    spawn_in = 20;
    scroll_dx = 1;
    game_state = 1;
    clear_field();
    reset_ship();
    invuln_frames = 0;
    init_background();
    draw_hud_frame();
    draw_scene();
    draw_ship(ship_x, ship_y);
    draw_hud();
    mirror_score();
    gprev = 0xFFFF;
    for (;;) {
        gdt = frame_wait();
        frame_no++;
        ginput = read_input();
        if (msg_timer > 0)
            msg_timer -= gdt;
        erase_movers();
        scroll_background();

        if (game_state == 2) {  /* explosao, depois renasce */
            crash_timer -= gdt;
            if (crash_timer <= 0) {
                if (lives <= 0) {
                    game_state = 3;
                    sound_off();
                    return;
                }
                clear_field();
                if (fuel < 55)
                    fuel = 55;
                reset_ship();
                spawn_in = 40;
                game_state = 1;
                erase_bg(0, HUD_H, 128, SCREEN_H - HUD_H);
                draw_scene();
            }
            draw_movers();
            draw_hud();
            sfx_tick(gdt, 0);
            gprev = ginput;
            continue;
        }

        /* nave: voo livre */
        if (ginput & IN_JUMP) ship_y16 -= 34 * gdt;
        if (ginput & IN_DOWN) ship_y16 += 34 * gdt;
        if (ginput & IN_LEFT) ship_x16 -= 32 * gdt;
        if (ginput & IN_RIGHT) ship_x16 += 32 * gdt;
        if (ship_x16 < (2 << 4)) ship_x16 = 2 << 4;
        if (ship_x16 > (112 - SHIP_W) << 4)
            ship_x16 = (112 - SHIP_W) << 4;
        if (ship_y16 < (PLAY_TOP + 1) << 4)
            ship_y16 = (PLAY_TOP + 1) << 4;
        if (ship_y16 > (PLAY_BOT - SHIP_H - 1) << 4)
            ship_y16 = (PLAY_BOT - SHIP_H - 1) << 4;
        ship_x = ship_x16 >> 4;
        ship_y = ship_y16 >> 4;
        if (invuln_frames > 0)
            invuln_frames -= gdt;

        /* tiro */
        if (fire_cool > 0)
            fire_cool -= gdt;
        if ((ginput & IN_FIRE) && fire_cool <= 0) {
            for (gi = 0; gi < MAXBUL; gi++)
                if (!bul_active[gi])
                    break;
            if (gi < MAXBUL) {
                bul_active[gi] = 1;
                bul_x16[gi] = (ship_x + SHIP_W) << 4;
                bul_x[gi] = ship_x + SHIP_W;
                bul_y[gi] = ship_y + (SHIP_H >> 1);
                shots_fired++;
                fire_cool = 7;
                sfx_start(1);
            }
        }
        for (gi = 0; gi < MAXBUL; gi++)
            if (bul_active[gi]) {
                bul_x16[gi] += 96 * gdt;
                bul_x[gi] = bul_x16[gi] >> 4;
                if (bul_x[gi] > 127)
                    bul_active[gi] = 0;
            }

        /* nascimento de entidades */
        spawn_in -= gdt;
        if (spawn_in <= 0) {
            spawn_ent();
            spawn_in = 44 - level * 3;
            if (spawn_in < 17)
                spawn_in = 17;
            spawn_in += rnd(16);
        }

        /* entidades: movimento, plasma (sem uso), colisoes */
        if (ebul_cool > 0)
            ebul_cool -= gdt;
        for (gi = 0; gi < MAXENT; gi++) {
            if (!ent_type[gi])
                continue;
            ent_x16[gi] += ent_vx[gi] * gdt;
            ent_x[gi] = ent_x16[gi] >> 4;
            ent_phase[gi] += gdt;
            if (ent_type[gi] >= 4)
                ent_y[gi] = ent_base_y[gi] +
                    wave_tab[(ent_phase[gi] >> 3) & 7] *
                    (WAVE_AMP >> 1);
            if (ent_x[gi] < -20) {
                ent_type[gi] = 0;
                continue;
            }
            /* tiro da nave x entidade */
            for (gj = 0; gj < MAXBUL; gj++) {
                if (!bul_active[gj] || ent_type[gi] > 2)
                    continue;
                if (overlap(bul_x[gj], bul_y[gj], 4, 1,
                            ent_x[gi], ent_y[gi],
                            ent_w(ent_type[gi]),
                            ent_h(ent_type[gi]))) {
                    bul_active[gj] = 0;
                    if (ent_type[gi] == 1) {
                        big_shot++;
                        add_score(100);
                        set_msg("ASTEROIDE +100");
                    } else {
                        rocks_shot++;
                        add_score(50);
                        set_msg("ASTEROIDE +50");
                    }
                    ent_type[gi] = 0;
                    sfx_start(5);
                    break;
                }
            }
            if (!ent_type[gi])
                continue;
            /* nave x entidade */
            if (overlap(ship_x + 2, ship_y + 1, SHIP_W - 4,
                        SHIP_H - 2, ent_x[gi] + 1, ent_y[gi] + 1,
                        ent_w(ent_type[gi]) - 2,
                        ent_h(ent_type[gi]) - 2)) {
                if (ent_type[gi] == 3) {
                    fuel_taken++;
                    fuel += 30;
                    if (fuel > 100)
                        fuel = 100;
                    add_score(50);
                    set_msg("COMBUSTIVEL +30");
                    sfx_start(3);
                    ent_type[gi] = 0;
                } else if (ent_type[gi] == 4) {
                    rescues++;
                    ent_type[gi] = 0;
                    saved_one(200);
                } else if (ent_type[gi] == 5) {
                    capsules++;
                    ent_type[gi] = 0;
                    saved_one(150);
                } else if (invuln_frames <= 0) {
                    start_crash("BATIDA NO ASTEROIDE!");
                    break;
                }
            }
        }

        /* sem tiros inimigos neste jogo */
        if (game_state == 1)
        for (gi = 0; gi < MAXEBUL; gi++) {
            if (!ebul_active[gi])
                continue;
            ebul_x16[gi] -= 58 * gdt;
            ebul_y16[gi] += ebul_vy[gi] * gdt;
            ebul_x[gi] = ebul_x16[gi] >> 4;
            ebul_y[gi] = ebul_y16[gi] >> 4;
            if (ebul_x[gi] < -4 || ebul_y[gi] < PLAY_TOP ||
                ebul_y[gi] > PLAY_BOT) {
                ebul_active[gi] = 0;
                continue;
            }
            if (invuln_frames <= 0 &&
                overlap(ebul_x[gi], ebul_y[gi], 3, 1,
                        ship_x + 2, ship_y + 1, SHIP_W - 4,
                        SHIP_H - 2)) {
                ebul_active[gi] = 0;
                start_crash("BATIDA!");
                break;
            }
        }

        if (game_state == 1) {
            /* combustivel cai sem parar */
            fuel_acc += gdt;
            if (fuel_acc >= 19) {
                fuel_acc = 0;
                if (fuel > 0)
                    fuel--;
                if (fuel == 20)
                    set_msg("COMBUSTIVEL BAIXO!");
                if (fuel <= 0)
                    start_crash("SEM COMBUSTIVEL!");
            }
            if (fuel <= 20 && fuel > 0) {
                lowfuel_beep -= gdt;
                if (lowfuel_beep <= 0) {
                    lowfuel_beep = 36;
                    sfx_start(6);
                }
            }
            level_dist += gdt;
        }

        draw_movers();
        draw_hud();
        sfx_tick(gdt, game_state == 1);
        gprev = ginput;
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev;
static int scr_rock_x, scr_rock_y;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    game_state = 0;
    init_background();
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_scene();
#ifdef GR_MODE
    rect_fast(96, 14, 32, 24, COL_BLUE);  /* planeta sob o banner */
    ship_y = 48;
    scr_rock_y = 38;
#else
    ship_y = BANNER_Y + (SCREEN_H >> 3);
    scr_rock_y = BANNER_Y;
#endif
    ship_x = 18;
    draw_ship(ship_x, ship_y);
    draw_rescue(50, ship_y);
    draw_capsule(64, ship_y);
    draw_fuel(78, ship_y);
    draw_rock(92, ship_y, 1);
    scr_rock_x = 100;
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "ASTRO", COL_YELLOW, 2);
    draw_text_c(12, "SAVE", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    rect_fast(0, 25, 128, 7, COL_BLUE);
    draw_text_c(26, "Q A O P MOVE M ATIRA", COL_GREEN, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, 52, COL_BLUE);
    draw_text_c(3, "ASTRO", COL_YELLOW, 3);
    draw_text_c(21, "SAVE", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "RESGATE ASTRONAUTAS E CAPSULAS",
                COL_YELLOW, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "Q A O P MOVE M ATIRA", COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 1) == 0) {      /* asteroide cruzando */
            erase_bg(scr_rock_x - 1, scr_rock_y - 1,
                     BIG_W + 2, BIG_H + 2);
            scr_rock_x--;
            if (scr_rock_x < -18)
                scr_rock_x = 130;
            draw_bigrock(scr_rock_x, scr_rock_y, frame_no >> 3);
        }
        if ((frame_no & 7) == 0) {      /* chama da nave */
            erase_bg(ship_x - 1, ship_y - 1,
                     SHIP_W + 2, SHIP_H + 2);
            draw_ship(ship_x, ship_y);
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
    draw_text(30, 38, "SALVOS", COL_GREEN, 1);
    draw_num(58, 38, rescues + capsules, 2, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_text(30, 94, "PONTOS", COL_GREEN, 1);
    draw_num(58, 94, score, 5, COL_YELLOW);
    draw_text(30, 104, "RECORDE", COL_GREEN, 1);
    draw_num(58, 104, hi_score, 5, COL_YELLOW);
    draw_text(30, 114, "NIVEL", COL_GREEN, 1);
    draw_num(58, 114, level, 2, COL_YELLOW);
    draw_text(30, 122, "SALVOS", COL_GREEN, 1);
    draw_num(58, 122, rescues + capsules, 2, COL_YELLOW);
    draw_text_c(130, "FOGO VOLTA", COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE))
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
    scroll_dx = 2;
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
        play_game();
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
