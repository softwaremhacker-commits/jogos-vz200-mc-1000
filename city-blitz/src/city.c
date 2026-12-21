/*
 * CITY BLITZ MC-1000 - conversao para o CCE MC-1000
 * --------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "City Blitz" do catalogo de software
 * do Dick Smith Electronics VZ-200 e as regras genericas do
 * genero (aviao cruzando a cidade cada vez mais baixo,
 * soltando bombas para achatar os predios, abrir uma pista
 * e pousar antes de acabar o combustivel). Codigo,
 * desenhos, cenario e sons sao originais, escritos do zero
 * em C (z88dk, alvo +mc1000); nenhum codigo ou grafico de
 * nenhum programa original foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: predios, aviao e HUD
 *    reescalados. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Moon
 * Patrol, ja no aparelho): modo de jogo do MC-1000 (fita
 * principal com -subtype=gaming, TLOAD, origem 0x0100,
 * entrada 0x0200, pagina 0x0100-0x01FF reinicializada,
 * placar espelhado em MC_SCOREA/MC_SCOREB, IRQ da ROM nao
 * encadeada, IRQ propria de 368 Hz so contando ticks),
 * MC6847 com VRAM direta em 0x8000 e CSS=0 (0=verde solo,
 * 1=amarelo aviao/HUD, 2=azul ceu, 3=vermelho predios e
 * alertas), desenho incremental (cidade desenhada uma vez;
 * so aviao, bomba e explosao sao apagados pelo fundo
 * procedural e redesenhados quando mudam de pixel), AY-3-8910
 * direto com reg7 reescrito a cada varredura da matriz, e
 * joystick 1 em paralelo a linha Y1 (esquerda=Y, direita=1,
 * fogo=9): quem comeca escolhe o modo -- fogo = joystick,
 * M/espaco = teclado (M/espaco solta a bomba, O/P ajusta a
 * velocidade). Nao misture os dois no meio da partida.
 *
 * Regras (um jogador):
 *  - O aviao cruza a cidade da esquerda para a direita e
 *    desce um andar a cada passagem. O combustivel cai sem
 *    parar: voar devagar da mais tempo de bombardeio por
 *    passagem, mas gasta mais combustivel nela.
 *  - A bomba destroi ate 2 andares do predio atingido e 1
 *    andar de cada vizinho (+10 por andar, +20 ao arrasar
 *    um predio). Uma bomba por vez.
 *  - Abrindo 4 colunas seguidas totalmente achatadas, a
 *    pista fica livre: na passagem seguinte o aviao pousa
 *    nela e a cidade rende bonus pelo combustivel restante.
 *    Cidades seguintes tem predios mais altos e menos
 *    combustivel.
 *  - Bater num predio (ou ficar sem combustivel) perde um
 *    aviao; os estragos na cidade ficam. 3 avioes, extra a
 *    cada 3000 pontos.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define IN_LEFT   1
#define IN_RIGHT  2
#define IN_JUMP   4
#define IN_DOWN   8
#define IN_FIRE   16

#define COL_GREEN   0           /* solo */
#define COL_YELLOW  1           /* aviao, HUD, janelas */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* predios, alertas */

#define NCOL        16          /* colunas de predios, 8 px */
#define RUNWAY_COLS 4           /* colunas planas p/ pousar */
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define GROUND_Y    56
#define BLOCK_H     3           /* altura de um andar */
#define TOP_Y       16          /* altitude da 1a passagem */
#define PLANE_H     6
#define BOMB_GRAV   7
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define GROUND_Y    178
#define BLOCK_H     12
#define TOP_Y       30
#define PLANE_H     9
#define BOMB_GRAV   10
#endif
#define PLANE_W     18

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int plane_x, plane_y;           /* canto superior esquerdo */
int plane_speed;                /* 1 lento 2 medio 3 rapido */
int alt_level;                  /* passagens ja descidas */
int pass_no;
int fuel, fuel_max;
int score;
int lives;
int level;                      /* cidade atual, 1.. */
int building_h[NCOL];           /* andares de cada predio */
int bomb_active, bomb_x, bomb_y;
int bombs_dropped;
int blocks_destroyed;
int buildings_razed;
int cities_cleared;
int runway_ready, runway_start; /* pista de 4 colunas planas */
int landing;                    /* 0 voando 1 aproximacao 2 rolando */
int crashed;
int game_state;                 /* 0 titulo 1 jogo 2 batida 3 fim */
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int prev_input;
static int fire_cool;
static int bomb_vy16;
static int flash_x, flash_y, flash_timer, flash_drawn;
static int fuel_warned;
static int roll_timer;
static char msg_buf[22];
static int msg_timer;
static int sfx_frames;
static int sfx_kind; /* 1 bomba 2 explosao 3 acerto 4 fanfarra
                        5 pouso 6 combustivel baixo */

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
 * Canal A: efeitos. Canal B: motor (periodo pela velocidade).
 * Ruido no canal C: explosao e acerto. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura
 * da matriz reescreve o mesmo valor. */
#define AY_MIXER 0x5C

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
    sfx_frames = (kind == 1) ? 16 : (kind == 2) ? 36 :
                 (kind == 3) ? 12 : (kind == 4) ? 48 :
                 (kind == 5) ? 20 : 8;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt, int engine)
{
    if (sfx_frames > 0) {
        sfx_period = 200; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* bomba caindo: apito */
            sfx_period = 160 + (16 - sfx_frames) * 34;
            sfx_vol = 7;
        } else if (sfx_kind == 2) { /* explosao */
            sfx_period = 640 - sfx_frames * 13; sfx_vol = 12;
        } else if (sfx_kind == 3) { /* predio atingido */
            static const int n3[3] = { 190, 143, 95 };
            sfx_period = n3[(12 - sfx_frames) / 4]; sfx_vol = 10;
        } else if (sfx_kind == 4) { /* fanfarra da cidade */
            static const int n4[6] = { 255, 191, 152, 127, 95, 76 };
            sfx_period = n4[(48 - sfx_frames) >> 3]; sfx_vol = 11;
        } else if (sfx_kind == 5) { /* rolando na pista */
            sfx_period = 520 - (20 - sfx_frames) * 9; sfx_vol = 6;
        } else {                    /* combustivel baixo */
            sfx_period = 114; sfx_vol = 9;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if ((sfx_kind == 2 || sfx_kind == 3) && sfx_frames > 0)
        ay_noise(sfx_kind == 2 ? 7 : 12,
                 sfx_kind == 2 ? 13 : 8);
    else
        ay_noise(16, 0);
    if (engine && !(sfx_kind == 2 && sfx_frames > 0))
        ay_tone(1, 330 - plane_speed * 45, 3);  /* motor */
    else
        ay_tone(1, 0, 0);
}

/* ---------------- entrada: matriz direta pelo AY ---------
 * Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08
 * Neste jogo: esquerda/direita = velocidade, fogo = bomba. */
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
    msg_timer = 70;
}

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_extra) {
        next_extra += 3000;
        if (lives < 5) lives++;
        set_msg("AVIAO EXTRA!");
        sfx_start(4);
    }
    mirror_score();
}

/* ---------------- cenario: ceu, predios, solo ------------
 * Fundo procedural: estrelas fixas e a lua; os predios sao
 * colunas de 8 px com janelas acesas num padrao fixo por
 * coluna/andar, para o apagar/redesenhar ser exato. */
#define NSTAR 22
static unsigned char star_x[NSTAR], star_y[NSTAR];
static int bg_i, bg_j;

static void init_stars(void)
{
    for (bg_i = 0; bg_i < NSTAR; bg_i++) {
        star_x[bg_i] = rnd(128);
#ifdef GR_MODE
        star_y[bg_i] = HUD_H + 1 + rnd(16);
#else
        star_y[bg_i] = HUD_H + 2 + rnd(52);
#endif
    }
}

static int building_top(int col)
{
    return GROUND_Y - building_h[col] * BLOCK_H;
}

/* desenha o trecho do predio da coluna dentro de [y0,y1) */
static int db_x, db_top, db_y, db_row;
static void draw_building_clip(int col, int y0, int y1)
{
    if (building_h[col] <= 0)
        return;
    db_x = col << 3;
    db_top = building_top(col);
    if (y0 < db_top) y0 = db_top;
    if (y1 > GROUND_Y) y1 = GROUND_Y;
    if (y1 <= y0)
        return;
    rect_fast(db_x + 1, y0, 6, y1 - y0, COL_RED);
    if (y0 <= db_top)               /* telhado */
        rect_fast(db_x, db_top, 8, 1, COL_YELLOW);
    for (db_row = 0; db_row < building_h[col]; db_row++) {
        db_y = GROUND_Y - (db_row + 1) * BLOCK_H +
               (BLOCK_H > 4 ? 4 : 1);
        if (db_y < y0 || db_y >= y1)
            continue;
        if ((col + db_row) & 1)
            plot(db_x + 2, db_y, COL_YELLOW);
        if ((col * 3 + db_row) & 2)
            plot(db_x + 5, db_y, COL_YELLOW);
        if (BLOCK_H > 4 && db_y + 3 < y1) {
            if ((col + db_row * 2) & 2)
                plot(db_x + 2, db_y + 3, COL_YELLOW);
            if ((col * 5 + db_row) & 1)
                plot(db_x + 5, db_y + 3, COL_YELLOW);
        }
    }
}

static void draw_runway_marks(void)
{
    if (!runway_ready)
        return;
    for (bg_i = 0; bg_i < RUNWAY_COLS; bg_i++)
        rect_fast((runway_start + bg_i) * 8 + 1, GROUND_Y + 2,
                  5, 1, COL_YELLOW);
}

static void draw_city(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    for (bg_i = 0; bg_i < NSTAR; bg_i++)
        plot(star_x[bg_i], star_y[bg_i], COL_YELLOW);
    /* lua, desenho proprio */
#ifdef GR_MODE
    rect_fast(112, 16, 8, 2, COL_YELLOW);
    rect_fast(110, 18, 12, 2, COL_YELLOW);
    rect_fast(112, 20, 8, 1, COL_YELLOW);
    plot(114, 18, COL_BLUE);
#else
    rect_fast(108, 32, 12, 3, COL_YELLOW);
    rect_fast(105, 35, 18, 6, COL_YELLOW);
    rect_fast(108, 41, 12, 3, COL_YELLOW);
    plot(111, 37, COL_BLUE);
    plot(117, 39, COL_BLUE);
#endif
    rect_fast(0, GROUND_Y, 128, SCREEN_H - GROUND_Y, COL_GREEN);
    rect_fast(0, GROUND_Y, 128, 1, COL_YELLOW);
    for (bg_i = 0; bg_i < NCOL; bg_i++)
        draw_building_clip(bg_i, HUD_H, GROUND_Y);
    draw_runway_marks();
}

static int eb_x, eb_y, eb_w, eb_h, eb_x2, eb_y2, eb_i;
static int eb_c0, eb_c1;

/* apaga um retangulo repintando o fundo procedural (ceu,
 * estrelas, predios e solo dentro dele) */
static void erase_bg(int x, int y, int w, int h)
{
    eb_x = x; eb_y = y; eb_w = w; eb_h = h;
    if (eb_y < HUD_H) { eb_h -= HUD_H - eb_y; eb_y = HUD_H; }
    if (eb_y + eb_h > SCREEN_H) eb_h = SCREEN_H - eb_y;
    if (eb_x < 0) { eb_w += eb_x; eb_x = 0; }
    if (eb_x + eb_w > 128) eb_w = 128 - eb_x;
    if (eb_h <= 0 || eb_w <= 0)
        return;
    eb_x2 = eb_x + eb_w;
    eb_y2 = eb_y + eb_h;
    if (eb_y < GROUND_Y)
        rect_fast(eb_x, eb_y, eb_w,
                  (eb_y2 < GROUND_Y ? eb_y2 : GROUND_Y) - eb_y,
                  COL_BLUE);
    if (eb_y2 > GROUND_Y) {
        rect_fast(eb_x, eb_y > GROUND_Y ? eb_y : GROUND_Y, eb_w,
                  eb_y2 - (eb_y > GROUND_Y ? eb_y : GROUND_Y),
                  COL_GREEN);
        if (eb_y <= GROUND_Y)
            rect_fast(eb_x, GROUND_Y, eb_w, 1, COL_YELLOW);
        draw_runway_marks();
    }
    for (eb_i = 0; eb_i < NSTAR; eb_i++)
        if (star_x[eb_i] >= eb_x && star_x[eb_i] < eb_x2 &&
            star_y[eb_i] >= eb_y && star_y[eb_i] < eb_y2)
            plot(star_x[eb_i], star_y[eb_i], COL_YELLOW);
    eb_c0 = eb_x >> 3;
    eb_c1 = (eb_x2 - 1) >> 3;
    for (eb_i = eb_c0; eb_i <= eb_c1; eb_i++)
        draw_building_clip(eb_i, eb_y, eb_y2);
}

/* ---------------- desenhos dos objetos (originais) ------- */
static void draw_plane(int x, int y)
{
#ifdef GR_MODE
    rect_fast(x + 1, y + 2, 14, 2, COL_YELLOW);     /* fuselagem */
    rect_fast(x + 13, y + 1, 3, 3, COL_YELLOW);     /* nariz */
    rect_fast(x, y, 3, 3, COL_RED);                 /* cauda */
    rect_fast(x + 6, y, 5, 2, COL_BLUE);            /* cabine */
    rect_fast(x + 6, y + 4, 6, 2, COL_RED);         /* asa */
    plot(x + 16, y + (frame_no & 2 ? 0 : 4), COL_RED); /* helice */
#else
    rect_fast(x + 1, y + 3, 15, 3, COL_YELLOW);     /* fuselagem */
    rect_fast(x + 14, y + 2, 3, 5, COL_YELLOW);     /* nariz */
    rect_fast(x, y, 3, 4, COL_RED);                 /* cauda */
    rect_fast(x + 6, y + 1, 6, 2, COL_BLUE);        /* cabine */
    rect_fast(x + 6, y + 6, 7, 3, COL_RED);         /* asa */
    rect_fast(x + 1, y + 5, 15, 1, COL_RED);        /* faixa */
    plot(x + 17, y + (frame_no & 2 ? 0 : 7), COL_RED); /* helice */
    plot(x + 17, y + 3, COL_YELLOW);
#endif
}

static void draw_bomb(void)
{
    rect_fast(bomb_x, bomb_y, 2, 4, COL_RED);
    plot(bomb_x, bomb_y - 1, COL_YELLOW);
    plot(bomb_x + 1, bomb_y - 1, COL_YELLOW);
}

static void explosion(int x, int y)
{
    static const int sparks[12] = {
        -6, -4, -3, -7, 0, -8, 4, -6, 7, -3, 8, 1
    };
    rect_fast(x + 2, y + 1, 14, PLANE_H - 2, COL_RED);
    rect_fast(x + 6, y - 1, 7, PLANE_H + 1, COL_YELLOW);
    for (bg_i = 0; bg_i < 6; bg_i++)
        plot(x + 9 + sparks[bg_i * 2],
             y + 4 + sparks[bg_i * 2 + 1], COL_RED);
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
    draw_text(56, 1, "CIDADE", COL_YELLOW, 1);
    draw_text(2, 8, "COMB", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(56, 2, "CIDADE", COL_YELLOW, 1);
    draw_text(2, 11, "COMB", COL_YELLOW, 1);
    draw_text(76, 11, "RECORDE", COL_GREEN, 1);
    draw_num(104, 11, hi_score, 5, COL_GREEN);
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
            rect_fast(96 + hud_i * 6, 2, 5, 2, COL_YELLOW);
            plot(96 + hud_i * 6, 1, COL_RED);
        }
    }
    hud_i = fuel_max > 0 ? ((fuel >> 5) * 36) / (fuel_max >> 5) : 0;
    if (hud_i != hud_last_fuel) {
        hud_last_fuel = hud_i;
        rect_fast(18, 8, 36, 5, COL_GREEN);
        if (hud_i > 0)
            rect_fast(18, 8, hud_i, 5,
                      fuel < 300 ? COL_RED : COL_YELLOW);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(58, 8, 70, 5, COL_BLUE);
        if (hud_i)
            draw_text(58, 8, msg_buf, COL_GREEN, 1);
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
            rect_fast(96 + hud_i * 6, 3, 5, 2, COL_YELLOW);
            plot(96 + hud_i * 6, 2, COL_RED);
        }
    }
    hud_i = fuel_max > 0 ? ((fuel >> 5) * 44) / (fuel_max >> 5) : 0;
    if (hud_i != hud_last_fuel) {
        hud_last_fuel = hud_i;
        rect_fast(18, 11, 44, 5, COL_GREEN);
        if (hud_i > 0)
            rect_fast(18, 11, hud_i, 5,
                      fuel < 300 ? COL_RED : COL_YELLOW);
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
static int pl_input, pl_dt, pl_step, pl_i, pl_j;
static int pl_crash;            /* 1 predio 2 sem combustivel */
static int pl_landed;
static int drawn_plane_x, drawn_plane_y;
static int drawn_bomb_x, drawn_bomb_y;

static void check_runway(void)
{
    int run = 0;
    for (pl_i = 0; pl_i < NCOL; pl_i++) {
        if (building_h[pl_i] == 0) {
            run++;
            if (run >= RUNWAY_COLS && !runway_ready) {
                runway_ready = 1;
                runway_start = pl_i - RUNWAY_COLS + 1;
                set_msg("PISTA LIVRE!");
                sfx_start(4);
                draw_runway_marks();
                return;
            }
        } else
            run = 0;
    }
}

static void destroy_blocks(int col, int n)
{
    while (n-- > 0 && building_h[col] > 0) {
        building_h[col]--;
        blocks_destroyed++;
        add_score(10);
        if (building_h[col] == 0)
            buildings_razed++;
    }
}

static void bomb_hit(int col)
{
    flash_x = bomb_x;
    flash_y = bomb_y;
    flash_timer = 7;
    bomb_active = 0;
    pl_j = building_h[col];
    destroy_blocks(col, 2);
    if (pl_j > 0 && building_h[col] == 0)
        add_score(20);              /* predio arrasado */
    if (col > 0)
        destroy_blocks(col - 1, 1);
    if (col < NCOL - 1)
        destroy_blocks(col + 1, 1);
    for (pl_i = col - 1; pl_i <= col + 1; pl_i++)
        if (pl_i >= 0 && pl_i < NCOL)
            erase_bg(pl_i << 3, HUD_H, 8, GROUND_Y - HUD_H);
    sfx_start(3);
    check_runway();
}

static void drop_bomb(void)
{
    if (bomb_active || landing || fire_cool > 0 ||
        plane_x < 0 || plane_x > 112)
        return;
    bomb_active = 1;
    bomb_x = plane_x + 8;
    bomb_y = plane_y + PLANE_H;
    bomb_vy16 = 0;
    bombs_dropped++;
    fire_cool = 8;
    sfx_start(1);
}

/* um passo de fisica/mundo; poe pl_crash ou pl_landed */
static void update_world(void)
{
    if (fire_cool > 0) fire_cool--;
    if (msg_timer > 0) msg_timer--;
    if (!runway_ready)
        check_runway();

    if (!landing) {
        fuel--;
        if (fuel <= 300 && !fuel_warned) {
            fuel_warned = 1;
            set_msg("COMB BAIXO!");
            sfx_start(6);
        } else if (fuel > 0 && fuel < 150 && fuel % 50 == 0)
            sfx_start(6);
        if (fuel <= 0) {
            fuel = 0;
            pl_crash = 2;
            return;
        }
    }

    /* aviao avanca; ao sair da tela, desce um andar */
    if (landing == 2) {             /* rolando na pista */
        if (++roll_timer >= 14) {
            roll_timer = 0;
            if (plane_speed > 0)
                plane_speed--;
        }
        plane_x += plane_speed;
        if (plane_speed == 0)
            pl_landed = 1;
    } else {
        plane_x += plane_speed;
        if (plane_x > 130) {
            plane_x = -20;
            if (runway_ready && !landing) {
                landing = 1;        /* aproximacao final */
                plane_y = GROUND_Y - PLANE_H;
                plane_speed = 2;
                set_msg("POUSANDO...");
                sfx_start(5);
            } else {
                alt_level++;
                pass_no++;
                plane_y = TOP_Y + alt_level * BLOCK_H;
                if (plane_y > GROUND_Y - PLANE_H)
                    plane_y = GROUND_Y - PLANE_H;
            }
        }
        if (landing == 1 &&
            plane_x + 12 >= (runway_start << 3)) {
            landing = 2;            /* toque na pista */
            roll_timer = 0;
            plane_speed = 2;
            set_msg("TOQUE!");
            sfx_start(5);
        }
    }

    /* bomba cai com a velocidade do aviao */
    if (bomb_active) {
        bomb_vy16 += BOMB_GRAV;
        bomb_y += bomb_vy16 >> 4;
        bomb_x += 2;
        pl_i = bomb_x >> 3;
        if (pl_i < 0) pl_i = 0;
        if (pl_i >= NCOL) pl_i = NCOL - 1;
        if (bomb_y + 4 >= building_top(pl_i) ||
            bomb_y + 4 >= GROUND_Y)
            bomb_hit(pl_i);
    }

    /* batida em predio ou no solo */
    if (!landing && plane_x > -10 && plane_x < 124) {
        if (plane_y + PLANE_H >= GROUND_Y) {
            pl_crash = 1;
            return;
        }
        for (pl_i = 0; pl_i < NCOL; pl_i++)
            if (building_h[pl_i] > 0 &&
                plane_x + 15 >= (pl_i << 3) &&
                plane_x + 2 < (pl_i << 3) + 8 &&
                plane_y + PLANE_H > building_top(pl_i)) {
                pl_crash = 1;
                return;
            }
    }
}

static void erase_objects(void)
{
    erase_bg(drawn_plane_x - 1, drawn_plane_y - 1,
             PLANE_W + 2, PLANE_H + 2);
    if (bomb_active || drawn_bomb_x > -20)
        erase_bg(drawn_bomb_x - 1, drawn_bomb_y - 2, 4, 7);
    if (flash_drawn) {
        erase_bg(flash_x - 6, flash_y - 6, 15, 13);
        flash_drawn = 0;
    }
}

static void draw_objects(void)
{
    if (flash_timer > 0) {          /* explosao da bomba */
        rect_fast(flash_x - 4, flash_y - 3, 11, 7, COL_RED);
        rect_fast(flash_x - 1, flash_y - 5, 5, 11, COL_YELLOW);
        flash_timer--;
        flash_drawn = 1;
    }
    if (bomb_active) {
        draw_bomb();
        drawn_bomb_x = bomb_x;
        drawn_bomb_y = bomb_y;
    } else
        drawn_bomb_x = -20;
    draw_plane(plane_x, plane_y);
    drawn_plane_x = plane_x;
    drawn_plane_y = plane_y;
}

static void gen_city(void)
{
    pl_j = 4 + level;               /* andares: 2..(3+level) */
    if (pl_j > 7) pl_j = 7;
    for (pl_i = 0; pl_i < NCOL; pl_i++)
        building_h[pl_i] = 2 + rnd(pl_j - 1);
    runway_ready = 0;
    runway_start = 0;
    fuel_max = 1450 - (level - 1) * 70;
    if (fuel_max < 950) fuel_max = 950;
}

static void reset_attempt(void)
{
    plane_x = -20;
    plane_y = TOP_Y;
    plane_speed = 2;
    alt_level = 0;
    pass_no = 1;
    landing = 0;
    bomb_active = 0;
    flash_timer = 0;
    flash_drawn = 0;
    fuel = fuel_max;
    fuel_warned = 0;
    fire_cool = 0;
    prev_input = 0xFFFF;
    drawn_plane_x = plane_x;
    drawn_plane_y = plane_y;
    drawn_bomb_x = -20;
    drawn_bomb_y = HUD_H;
    draw_hud_frame();
    draw_city();
    draw_objects();
    draw_hud();
}

static void city_banner(int bonus)
{
#ifdef GR_MODE
    rect_fast(14, 12, 100, 34, COL_GREEN);
    rect_fast(16, 14, 96, 30, COL_BLUE);
    draw_text_c(18, "CIDADE LIVRE!", COL_YELLOW, 1);
    draw_text(38, 27, "BONUS", COL_GREEN, 1);
    draw_num(62, 27, bonus, 4, COL_YELLOW);
    draw_text_c(36, "POUSO PERFEITO", COL_GREEN, 1);
#else
    rect_fast(14, 64, 100, 52, COL_GREEN);
    rect_fast(16, 66, 96, 48, COL_BLUE);
    draw_text_c(74, "CIDADE LIVRE!", COL_YELLOW, 2);
    draw_text(38, 94, "BONUS", COL_GREEN, 1);
    draw_num(62, 94, bonus, 4, COL_YELLOW);
    draw_text_c(104, "POUSO PERFEITO", COL_GREEN, 1);
#endif
}

/* partida inteira; devolve quando acabam os avioes */
static void play_game(void)
{
    score = 0;
    lives = 3;
    level = 1;
    crashed = 0;
    bombs_dropped = 0;
    blocks_destroyed = 0;
    buildings_razed = 0;
    cities_cleared = 0;
    next_extra = 3000;
    msg_timer = 0;
    mirror_score();
    game_state = 1;
    init_stars();
    gen_city();
    reset_attempt();
    set_msg("ACHATE 4 E POUSE!");
    hud_last_msg = -1;

    while (lives > 0) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        if (!landing)
            plane_speed = (pl_input & IN_LEFT) ? 1 :
                          (pl_input & IN_RIGHT) ? 3 : 2;
        if ((pl_input & IN_FIRE) && !(prev_input & IN_FIRE))
            drop_bomb();
        prev_input = pl_input;

        erase_objects();
        pl_crash = 0;
        pl_landed = 0;
        for (pl_step = 0; pl_step < pl_dt &&
             !pl_crash && !pl_landed; pl_step++)
            update_world();
        if (pl_crash) {
            game_state = 2;
            crashed++;
            lives--;
            draw_objects();
            erase_bg(plane_x - 1, plane_y - 1,
                     PLANE_W + 2, PLANE_H + 2);
            explosion(plane_x, plane_y);
            sfx_start(2);
            set_msg(pl_crash == 2 ? "SEM COMBUSTIVEL!" :
                    "BATEU NO PREDIO!");
            hud_last_msg = -1;
            draw_hud();
            for (pl_i = 0; pl_i < 46; pl_i++) {
                pl_dt = frame_wait();
                frame_no++;
                sfx_tick(pl_dt, 0);
                (void)read_input();
            }
            sound_off();
            if (lives > 0) {
                game_state = 1;
                reset_attempt();
                set_msg("TENTE DE NOVO!");
                hud_last_msg = -1;
            }
            continue;
        }
        draw_objects();
        draw_hud();
        sfx_tick(pl_dt, 1);
        if (pl_landed) {
            pl_j = 100 + fuel / 10; /* bonus da cidade */
            cities_cleared++;
            add_score(pl_j);
            sfx_start(4);
            city_banner(pl_j);
            draw_hud();
            for (pl_i = 0; pl_i < 60; pl_i++) {
                pl_dt = frame_wait();
                frame_no++;
                sfx_tick(pl_dt, 0);
                (void)read_input();
            }
            sound_off();
            level++;
            gen_city();
            reset_attempt();
            strcpy(msg_buf, "CIDADE ");
            msg_buf[7] = (char)('0' + (level / 10) % 10);
            msg_buf[8] = (char)('0' + level % 10);
            msg_buf[9] = 0;
            msg_timer = 70;
            hud_last_msg = -1;
        }
    }
    game_state = 3;
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;
static int scr_plane_x, scr_plane_y;

static void title_screen(void)
{
    static const int skyline[NCOL] = {
        3, 5, 2, 6, 4, 7, 3, 5, 2, 4, 6, 3, 5, 2, 4, 3
    };
    scr_prev = 0xFFFF;
    game_state = 0;
    runway_ready = 0;
    for (scr_i = 0; scr_i < NCOL; scr_i++)
        building_h[scr_i] = skyline[scr_i];
    init_stars();
    draw_city();
    scr_plane_x = 16;
#ifdef GR_MODE
    scr_plane_y = 25;
    rect_fast(0, 0, 128, 23, COL_BLUE);
    draw_text_c(2, "CITY BLITZ", COL_YELLOW, 2);
    rect_fast(0, 15, 128, 1, COL_GREEN);
    draw_text_c(17, "ACHATE 4 PREDIOS E POUSE", COL_GREEN, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M COMECA O P VELOCIDADE", COL_YELLOW, 1);
#else
    scr_plane_y = 64;
    rect_fast(0, 0, 128, 52, COL_BLUE);
    draw_text_c(4, "CITY", COL_YELLOW, 3);
    draw_text_c(22, "BLITZ", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "ACHATE 4 PREDIOS E POUSE", COL_YELLOW, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "M BOMBA O P VELOCIDADE", COL_GREEN, 1);
#endif
    draw_plane(scr_plane_x, scr_plane_y);
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 1) == 0) {  /* aviao cruzando o titulo */
            erase_bg(scr_plane_x - 1, scr_plane_y - 1,
                     PLANE_W + 2, PLANE_H + 2);
            scr_plane_x += 2;
            if (scr_plane_x > 130)
                scr_plane_x = -20;
            draw_plane(scr_plane_x, scr_plane_y);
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
    draw_num(62, 24, score, 5, COL_YELLOW);
    draw_text(30, 31, "RECORDE", COL_GREEN, 1);
    draw_num(62, 31, hi_score, 5, COL_YELLOW);
    draw_text(30, 38, "CIDADE", COL_GREEN, 1);
    draw_num(62, 38, level, 2, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_text(30, 94, "PONTOS", COL_GREEN, 1);
    draw_num(62, 94, score, 5, COL_YELLOW);
    draw_text(30, 104, "RECORDE", COL_GREEN, 1);
    draw_num(62, 104, hi_score, 5, COL_YELLOW);
    draw_text(30, 114, "CIDADE", COL_GREEN, 1);
    draw_num(62, 114, level, 2, COL_YELLOW);
    draw_text_c(124, "FOGO VOLTA", COL_GREEN, 1);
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
    plane_speed = 2;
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
