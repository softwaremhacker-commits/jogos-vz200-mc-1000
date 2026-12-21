/*
 * ACE OF ACES MC-1000 - conversao para o CCE MC-1000
 * --------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Ace of Aces", metade da fita "Duel"
 * do catalogo de software do VZ-200, e as regras genericas
 * do duelo aereo (dogfight) da epoca: dois biplanos se
 * enfrentando de lado na tela, subindo, descendo, virando
 * e atirando um no outro, com o solo como perigo. Codigo,
 * desenhos, cenario e sons sao originais, escritos do zero
 * em C (z88dk, alvo +mc1000); nenhum codigo ou grafico de
 * nenhum programa original foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: avioes, nuvens, solo e HUD
 *    reescalados. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / Moon Patrol, ja no aparelho): modo de jogo
 * do MC-1000 (fita principal com -subtype=gaming, TLOAD,
 * origem 0x0100, entrada 0x0200, pagina 0x0100-0x01FF
 * reinicializada, placar espelhado em MC_SCOREA/MC_SCOREB,
 * IRQ da ROM nao encadeada, IRQ propria de 368 Hz so
 * contando ticks), MC6847 com VRAM direta em 0x8000 e
 * CSS=0 (0=verde solo/colinas, 1=amarelo jogador/nuvens/
 * HUD, 2=azul ceu, 3=vermelho inimigo/alertas), desenho
 * incremental (cenario desenhado uma vez; so os objetos
 * moveis sao apagados pelo fundo procedural e redesenhados
 * quando mudam de pixel), AY-3-8910 direto com reg7
 * reescrito a cada varredura da matriz, e joystick 1 em
 * paralelo a linha Y1 (sobe=I, desce=Q, esquerda=Y,
 * direita=1, fogo=9): quem comeca escolhe o modo -- fogo =
 * joystick (direcionais + fogo), M/espaco = teclado
 * (Q sobe, A desce, O/P viram, M/espaco atira). Sem isso
 * Q (mesmo ponto do "baixo" do joystick) brigaria com a
 * subida.
 *
 * Regras (um jogador contra o computador):
 *  - O biplano voa sempre para a frente; esquerda/direita
 *    viram o aviao (segurar no sentido do voo acelera),
 *    cima/baixo sobem e descem. Bater no solo ou ser
 *    abatido custa um aviao; colidir com o inimigo derruba
 *    os dois.
 *  - Abater o inimigo vale +100. A cada 3 abates sobe a
 *    onda (+50): o inimigo voa mais rapido, persegue a
 *    altitude do jogador com mais agilidade e atira com
 *    mais frequencia. 3 avioes, extra a cada 2000 pontos.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define IN_LEFT   1
#define IN_RIGHT  2
#define IN_UP     4
#define IN_DOWN   8
#define IN_FIRE   16

#define COL_GREEN   0           /* solo, colinas */
#define COL_YELLOW  1           /* jogador, nuvens, HUD */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* inimigo, alertas */

#define PLANE_W     18
#define MAXBUL      4
#define MAXEBUL     3
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define GROUND_Y    54
#define PLANE_H     8
#define CLIMB_VY    26          /* 1/16 px por quadro */
#define SUN_X       108
#define SUN_Y       16
#define CLOUD_TOP   17
#define CLOUD_RND   18
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define GROUND_Y    170
#define PLANE_H     11
#define CLIMB_VY    38
#define SUN_X       104
#define SUN_Y       32
#define CLOUD_TOP   30
#define CLOUD_RND   95
#endif
#define CEIL_Y      (HUD_H + 2)
#define FLOOR_Y     (GROUND_Y - PLANE_H)

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int player_x, player_y;         /* canto superior esquerdo */
int player_x16, player_y16;
int player_vy;
int facing;                     /* 1 direita, -1 esquerda */
int boost;                      /* segurando no sentido do voo */
int enemy_x, enemy_y;
int enemy_x16, enemy_y16;
int enemy_facing;
int enemy_active;
int enemy_respawn;              /* quadros ate o proximo inimigo */
int enemy_fire_cool;
int score;
int lives;
int wave;
int kills;
int shots_fired;
int player_downs;
int bul_active[MAXBUL], bul_x[MAXBUL], bul_y[MAXBUL];
int bul_vx[MAXBUL];
int ebul_active[MAXEBUL], ebul_x[MAXEBUL], ebul_y[MAXEBUL];
int ebul_vx[MAXEBUL];
int invuln_frames;
int game_state;                 /* 0 titulo 1 jogo 2 queda 3 fim */
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int fire_cool;
static int prev_input;
static int flash_x, flash_y, flash_timer, flash_drawn;

volatile unsigned int ticks;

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
 * Canal A: efeitos. Canal B: motor do biplano (periodo pela
 * velocidade/subida). Ruido no canal C: explosao. Mixer
 * 0x5C: IOA saida, IOB entrada, tons A/B ligados, ruido so
 * no C; a varredura da matriz reescreve o mesmo valor, som
 * e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind; /* 1 tiro 2 explosao 3 abate 4 fanfarra
                        5 tiro inimigo 6 virada */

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
    sfx_frames = (kind == 1) ? 6 : (kind == 2) ? 38 :
                 (kind == 3) ? 16 : (kind == 4) ? 44 :
                 (kind == 5) ? 6 : 8;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt, int engine)
{
    if (sfx_frames > 0) {
        sfx_period = 95; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* tiro: rajada curta */
            sfx_period = 70 + (6 - sfx_frames) * 40; sfx_vol = 9;
        } else if (sfx_kind == 2) { /* explosao */
            sfx_period = 640 - sfx_frames * 13; sfx_vol = 12;
        } else if (sfx_kind == 3) { /* abate: tres notas */
            static const int n3[3] = { 191, 152, 95 };
            sfx_period = n3[(16 - sfx_frames) / 6]; sfx_vol = 11;
        } else if (sfx_kind == 4) { /* fanfarra da onda */
            static const int n4[6] = { 255, 191, 152, 127, 95, 95 };
            sfx_period = n4[(44 - sfx_frames) >> 3]; sfx_vol = 11;
        } else if (sfx_kind == 5) { /* tiro inimigo: mais grave */
            sfx_period = 130 + (6 - sfx_frames) * 40; sfx_vol = 7;
        } else {                    /* virada: varredura */
            sfx_period = 300 - (8 - sfx_frames) * 22; sfx_vol = 6;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 2 && sfx_frames > 0)
        ay_noise(7, 13);
    else
        ay_noise(16, 0);
    if (engine && !(sfx_kind == 2 && sfx_frames > 0))
        ay_tone(1, 300 - boost * 70 + (player_vy >> 2), 3);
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
    if (ri_y1 & 0x02) ri_input |= IN_UP;     /* joystick sobe ou I */
    if (ri_y1 & 0x04)                /* Q = desce do joystick */
        ri_input |= control_joystick_mode ? IN_DOWN : IN_UP;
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

static int msg_timer;
static char msg_buf[20];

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
        next_extra += 2000;
        if (lives < 5) lives++;
        set_msg("AVIAO EXTRA!");
        sfx_start(4);
    }
    mirror_score();
}

/* ---------------- cenario: nuvens, colinas, campos ------
 * Fundo procedural: ceu azul, sol amarelo, nuvens amarelas
 * derivando devagar, colinas verdes sobre a linha do solo,
 * campos verdes com faixas e arvorezinhas vermelhas.
 * Desenho original. */
#define NCLOUD 5
#define NHILL  4
#define NTREE  7
static int cloud_x[NCLOUD], cloud_y[NCLOUD], cloud_w[NCLOUD];
static int hill_x[NHILL], hill_w[NHILL], hill_h[NHILL];
static int tree_x[NTREE];
static int bg_i;

static void init_background(void)
{
    for (bg_i = 0; bg_i < NCLOUD; bg_i++) {
        cloud_x[bg_i] = bg_i * 28 + rnd(14);
        cloud_y[bg_i] = CLOUD_TOP + rnd(CLOUD_RND);
        cloud_w[bg_i] = 14 + rnd(12);
    }
    for (bg_i = 0; bg_i < NHILL; bg_i++) {
        hill_x[bg_i] = bg_i * 34 + rnd(8);
        hill_w[bg_i] = 24 + rnd(16);
#ifdef GR_MODE
        hill_h[bg_i] = 2 + rnd(3);
#else
        hill_h[bg_i] = 4 + rnd(6);
#endif
    }
    for (bg_i = 0; bg_i < NTREE; bg_i++)
        tree_x[bg_i] = 6 + bg_i * 18 + rnd(9);
}

static void draw_sun(void)
{
#ifdef GR_MODE
    rect_fast(SUN_X + 2, SUN_Y, 8, 2, COL_YELLOW);
    rect_fast(SUN_X, SUN_Y + 2, 12, 3, COL_YELLOW);
    rect_fast(SUN_X + 2, SUN_Y + 5, 8, 2, COL_YELLOW);
    plot(SUN_X + 5, SUN_Y + 3, COL_RED);
#else
    rect_fast(SUN_X + 3, SUN_Y, 10, 4, COL_YELLOW);
    rect_fast(SUN_X, SUN_Y + 4, 16, 8, COL_YELLOW);
    rect_fast(SUN_X + 3, SUN_Y + 12, 10, 4, COL_YELLOW);
    rect_fast(SUN_X + 6, SUN_Y + 6, 4, 4, COL_RED);
#endif
}

static void draw_cloud(int i)
{
    rect_fast(cloud_x[i] + 3, cloud_y[i], cloud_w[i] - 6, 2,
              COL_YELLOW);
    rect_fast(cloud_x[i], cloud_y[i] + 2, cloud_w[i], 2,
              COL_YELLOW);
    rect_fast(cloud_x[i] + 4, cloud_y[i] + 4, cloud_w[i] - 8, 1,
              COL_YELLOW);
}

static void draw_tree(int x)
{
#ifdef GR_MODE
    rect_fast(x, GROUND_Y + 2, 3, 2, COL_RED);
    plot(x + 1, GROUND_Y + 4, COL_YELLOW);
#else
    rect_fast(x, GROUND_Y + 3, 5, 4, COL_RED);
    rect_fast(x + 1, GROUND_Y + 1, 3, 2, COL_RED);
    rect_fast(x + 2, GROUND_Y + 7, 1, 4, COL_YELLOW);
#endif
}

static int eb_x, eb_y, eb_w, eb_h, eb_x2, eb_y2, eb_i;
static int eb_ix, eb_iy, eb_iw, eb_ih;

/* apaga um retangulo repintando o fundo procedural (ceu,
 * solo, linha do horizonte, sol, nuvens, colinas e arvores
 * dentro dele) */
static void erase_bg(int x, int y, int w, int h)
{
    eb_x = x; eb_y = y; eb_w = w; eb_h = h;
    if (eb_y < HUD_H) { eb_h -= HUD_H - eb_y; eb_y = HUD_H; }
    if (eb_y + eb_h > SCREEN_H) eb_h = SCREEN_H - eb_y;
    if (eb_h <= 0 || eb_w <= 0)
        return;
    eb_x2 = eb_x + eb_w;
    eb_y2 = eb_y + eb_h;
    if (eb_y < GROUND_Y)
        rect_fast(eb_x, eb_y, eb_w,
                  (eb_y2 < GROUND_Y ? eb_y2 : GROUND_Y) - eb_y,
                  COL_BLUE);
    if (eb_y2 > GROUND_Y)
        rect_fast(eb_x, eb_y > GROUND_Y ? eb_y : GROUND_Y, eb_w,
                  eb_y2 - (eb_y > GROUND_Y ? eb_y : GROUND_Y),
                  COL_GREEN);
    if (eb_y <= GROUND_Y && eb_y2 > GROUND_Y)
        rect_fast(eb_x, GROUND_Y, eb_w, 1, COL_YELLOW);
    if (eb_x2 > SUN_X && eb_x < SUN_X + 16 &&
        eb_y2 > SUN_Y && eb_y < SUN_Y + 16)
        draw_sun();
    for (eb_i = 0; eb_i < NCLOUD; eb_i++)
        if (cloud_x[eb_i] + cloud_w[eb_i] > eb_x &&
            cloud_x[eb_i] < eb_x2 &&
            cloud_y[eb_i] + 5 > eb_y && cloud_y[eb_i] < eb_y2)
            draw_cloud(eb_i);
    if (eb_y2 > GROUND_Y - 16 && eb_y < GROUND_Y)
    for (eb_i = 0; eb_i < NHILL; eb_i++) {  /* colinas dentro */
        if (hill_x[eb_i] + hill_w[eb_i] <= eb_x ||
            hill_x[eb_i] >= eb_x2)
            continue;
        eb_ix = hill_x[eb_i] > eb_x ? hill_x[eb_i] : eb_x;
        eb_iy = GROUND_Y - hill_h[eb_i] > eb_y ?
                GROUND_Y - hill_h[eb_i] : eb_y;
        eb_iw = (hill_x[eb_i] + hill_w[eb_i] < eb_x2 ?
                 hill_x[eb_i] + hill_w[eb_i] : eb_x2) - eb_ix;
        eb_ih = (GROUND_Y < eb_y2 ? GROUND_Y : eb_y2) - eb_iy;
        if (eb_iw > 0 && eb_ih > 0)
            rect_fast(eb_ix, eb_iy, eb_iw, eb_ih, COL_GREEN);
    }
    if (eb_y2 > GROUND_Y)
        for (eb_i = 0; eb_i < NTREE; eb_i++)
            if (tree_x[eb_i] + 5 > eb_x && tree_x[eb_i] < eb_x2)
                draw_tree(tree_x[eb_i]);
}

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    draw_sun();
    for (bg_i = 0; bg_i < NCLOUD; bg_i++)
        draw_cloud(bg_i);
    for (bg_i = 0; bg_i < NHILL; bg_i++)
        rect_fast(hill_x[bg_i], GROUND_Y - hill_h[bg_i],
                  hill_w[bg_i], hill_h[bg_i], COL_GREEN);
    rect_fast(0, GROUND_Y, 128, SCREEN_H - GROUND_Y, COL_GREEN);
    rect_fast(0, GROUND_Y, 128, 1, COL_YELLOW);
    /* faixas dos campos */
    for (bg_i = 0; bg_i < 6; bg_i++)
        rect_fast(bg_i * 22 + 4, GROUND_Y + 3, 12, 1, COL_YELLOW);
    for (bg_i = 0; bg_i < NTREE; bg_i++)
        draw_tree(tree_x[bg_i]);
}

/* nuvens derivam 1 px a cada 4 quadros, apagando pelo fundo */
static void drift_clouds(void)
{
    if ((frame_no & 3) != 0)
        return;
    for (bg_i = 0; bg_i < NCLOUD; bg_i++) {
        erase_bg(cloud_x[bg_i] - 1, cloud_y[bg_i] - 1,
                 cloud_w[bg_i] + 2, 7);
        cloud_x[bg_i]--;
        if (cloud_x[bg_i] + cloud_w[bg_i] < 0) {
            cloud_x[bg_i] = 128;
            cloud_y[bg_i] = CLOUD_TOP + rnd(CLOUD_RND);
            cloud_w[bg_i] = 14 + rnd(12);
        }
        draw_cloud(bg_i);
    }
}

/* ---------------- desenhos dos avioes (originais) -------- */
/* biplano de lado, 18 px de envergadura de fuselagem;
 * dir=1 aponta para a direita, dir=-1 espelha. */
static int dr_x, dr_y, dr_dir;
static unsigned char dr_c, dr_a;

static void plane_rect(int off, int dy, int w, int h,
                       unsigned char c)
{
    if (dr_dir > 0)
        rect_fast(dr_x + off, dr_y + dy, w, h, c);
    else
        rect_fast(dr_x + PLANE_W - off - w, dr_y + dy, w, h, c);
}

static void draw_plane(int x, int y, int dir, unsigned char c,
                       unsigned char accent)
{
    dr_x = x; dr_y = y; dr_dir = dir; dr_c = c; dr_a = accent;
#ifdef GR_MODE
    plane_rect(8, 0, 7, 1, dr_c);           /* asa de cima */
    plane_rect(10, 1, 1, 2, dr_a);          /* montantes */
    plane_rect(13, 1, 1, 2, dr_a);
    plane_rect(2, 3, 14, 2, dr_c);          /* fuselagem */
    plane_rect(5, 2, 3, 1, dr_a);          /* cabine */
    plane_rect(8, 5, 7, 1, dr_c);           /* asa de baixo */
    plane_rect(0, 1, 3, 2, dr_a);           /* cauda */
    plane_rect(0, 5, 3, 1, dr_a);
    plane_rect(16, 2, 1, 4, dr_a);          /* helice */
    plot(dr_dir > 0 ? dr_x + 17 : dr_x, dr_y + 3 +
         ((frame_no >> 1) & 1), dr_c);
    plane_rect(9, 6, 1, 1, dr_a);           /* trem de pouso */
    plane_rect(8, 7, 3, 1, dr_a);          /* roda */
#else
    plane_rect(8, 0, 8, 2, dr_c);           /* asa de cima */
    plane_rect(10, 2, 1, 3, dr_a);          /* montantes */
    plane_rect(14, 2, 1, 3, dr_a);
    plane_rect(2, 5, 14, 3, dr_c);          /* fuselagem */
    plane_rect(5, 3, 4, 2, dr_a);           /* cabine */
    plane_rect(8, 8, 8, 1, dr_c);           /* asa de baixo */
    plane_rect(0, 2, 3, 3, dr_a);           /* cauda */
    plane_rect(0, 8, 3, 1, dr_a);
    plane_rect(16, 3, 1, 6, dr_a);          /* helice */
    plot(dr_dir > 0 ? dr_x + 17 : dr_x, dr_y + 4 +
         ((frame_no >> 1) & 1) * 2, dr_c);
    plane_rect(9, 9, 1, 1, dr_a);           /* trem de pouso */
    plane_rect(8, 10, 3, 1, dr_a);          /* roda */
#endif
}

static void explosion(int x, int y)
{
    static const int sparks[12] = {
        -6, -4, -3, -7, 0, -8, 4, -6, 7, -3, 8, 1
    };
    int i;
    rect_fast(x + 2, y + 1, 14, PLANE_H - 2, COL_RED);
    rect_fast(x + 6, y, 6, PLANE_H, COL_YELLOW);
    for (i = 0; i < 6; i++)
        plot(x + 9 + sparks[i * 2], y + 4 + sparks[i * 2 + 1],
             COL_RED);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_wave, hud_last_lives;
static int hud_last_kills, hud_last_msg;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 1, "ONDA", COL_YELLOW, 1);
    draw_text(2, 8, "ABATES", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 2, "ONDA", COL_YELLOW, 1);
    draw_text(2, 11, "ABATES", COL_YELLOW, 1);
    draw_text(58, 11, "RECORDE", COL_GREEN, 1);
    draw_num(88, 11, hi_score, 5, COL_GREEN);
#endif
    hud_last_score = hud_last_wave = hud_last_lives = -1;
    hud_last_kills = hud_last_msg = -1;
}

static void draw_hud(void)
{
#ifdef GR_MODE
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 1, 22, 5, COL_BLUE);
        draw_num(26, 1, score, 5, COL_YELLOW);
    }
    if (wave != hud_last_wave) {
        hud_last_wave = wave;
        rect_fast(74, 1, 10, 5, COL_BLUE);
        draw_num(74, 1, wave, 2, COL_RED);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(96, 1, 30, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(96 + hud_i * 6, 2, 5, 1, COL_YELLOW);
            rect_fast(98 + hud_i * 6, 1, 1, 4, COL_RED);
            rect_fast(96 + hud_i * 6, 4, 2, 1, COL_RED);
        }
    }
    if (kills != hud_last_kills) {
        hud_last_kills = kills;
        rect_fast(26, 8, 14, 5, COL_BLUE);
        draw_num(26, 8, kills, 3, COL_YELLOW);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(44, 8, 82, 5, COL_BLUE);
        if (hud_i)
            draw_text(44, 8, msg_buf, COL_GREEN, 1);
    }
#else
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, 2, 22, 5, COL_BLUE);
        draw_num(26, 2, score, 5, COL_YELLOW);
    }
    if (wave != hud_last_wave) {
        hud_last_wave = wave;
        rect_fast(74, 2, 10, 5, COL_BLUE);
        draw_num(74, 2, wave, 2, COL_RED);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(96, 2, 30, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(96 + hud_i * 6, 3, 5, 1, COL_YELLOW);
            rect_fast(98 + hud_i * 6, 2, 1, 4, COL_RED);
            rect_fast(96 + hud_i * 6, 5, 2, 1, COL_RED);
        }
    }
    if (kills != hud_last_kills) {
        hud_last_kills = kills;
        rect_fast(26, 11, 14, 5, COL_BLUE);
        draw_num(26, 11, kills, 3, COL_YELLOW);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(2, 18, 100, 5, COL_BLUE);
        if (hud_i)
            draw_text(2, 18, msg_buf, COL_GREEN, 1);
    }
#endif
}

/* ---------------- logica do jogo ---------------- */
static int pl_input, pl_dt, pl_step, pl_i, pl_j;
static int pl_crash;
static int drawn_px, drawn_py, drawn_ex, drawn_ey;

static void spawn_enemy(void)
{
    enemy_active = 1;
    if (player_x < 64) {
        enemy_x16 = 104 << 4;
        enemy_facing = -1;
    } else {
        enemy_x16 = 6 << 4;
        enemy_facing = 1;
    }
    enemy_y16 = (CEIL_Y + 4 + rnd(FLOOR_Y - CEIL_Y - 12)) << 4;
    enemy_x = enemy_x16 >> 4;
    enemy_y = enemy_y16 >> 4;
    enemy_fire_cool = 60;
    drawn_ex = enemy_x;
    drawn_ey = enemy_y;
}

static void fire_bullet(void)
{
    if (fire_cool > 0)
        return;
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (!bul_active[pl_i]) {
            fire_cool = 8;
            shots_fired++;
            bul_active[pl_i] = 1;
            bul_vx[pl_i] = facing * 6;
            bul_x[pl_i] = facing > 0 ? player_x + PLANE_W :
                                       player_x - 4;
            bul_y[pl_i] = player_y + (PLANE_H >> 1);
            sfx_start(1);
            return;
        }
}

static void enemy_fire(void)
{
    for (pl_i = 0; pl_i < MAXEBUL; pl_i++)
        if (!ebul_active[pl_i]) {
            ebul_active[pl_i] = 1;
            ebul_vx[pl_i] = enemy_facing * 6;
            ebul_x[pl_i] = enemy_facing > 0 ?
                           enemy_x + PLANE_W : enemy_x - 4;
            ebul_y[pl_i] = enemy_y + (PLANE_H >> 1);
            enemy_fire_cool = 78 - wave * 7;
            if (enemy_fire_cool < 34) enemy_fire_cool = 34;
            enemy_fire_cool += rnd(30);
            sfx_start(5);
            return;
        }
    enemy_fire_cool = 20;
}

static void kill_enemy(void)
{
    enemy_active = 0;
    enemy_respawn = 55;
    flash_x = enemy_x;
    flash_y = enemy_y;
    flash_timer = 10;
    kills++;
    add_score(100);
    sfx_start(3);
    if (kills % 3 == 0) {
        wave++;
        add_score(50);
        strcpy(msg_buf, "ONDA ");
        msg_buf[5] = (char)('0' + (wave / 10) % 10);
        msg_buf[6] = (char)('0' + wave % 10);
        msg_buf[7] = '!';
        msg_buf[8] = 0;
        msg_timer = 70;
        hud_last_msg = -1;
        sfx_start(4);
    } else {
        set_msg("ABATIDO! +100");
        hud_last_msg = -1;
    }
}

/* um passo de fisica/mundo; poe pl_crash se o jogador caiu */
static void update_world(void)
{
    if (fire_cool > 0) fire_cool--;
    if (invuln_frames > 0) invuln_frames--;
    if (msg_timer > 0) msg_timer--;

    /* jogador: vira com esquerda/direita, sobe/desce */
    if ((pl_input & IN_LEFT) && facing > 0) {
        facing = -1;
        sfx_start(6);
    }
    if ((pl_input & IN_RIGHT) && facing < 0) {
        facing = 1;
        sfx_start(6);
    }
    boost = (facing > 0 && (pl_input & IN_RIGHT)) ||
            (facing < 0 && (pl_input & IN_LEFT));
    if (pl_input & IN_UP)
        player_vy = -CLIMB_VY;
    else if (pl_input & IN_DOWN)
        player_vy = CLIMB_VY;
    else if (player_vy > 0) {
        player_vy -= 8;
        if (player_vy < 0) player_vy = 0;
    } else if (player_vy < 0) {
        player_vy += 8;
        if (player_vy > 0) player_vy = 0;
    }
    player_x16 += facing * (boost ? 34 : 20);
    player_y16 += player_vy;
    if (player_x16 > 128 << 4)
        player_x16 = -PLANE_W << 4;     /* atravessa a tela */
    if (player_x16 < -PLANE_W << 4)
        player_x16 = 128 << 4;
    if (player_y16 < CEIL_Y << 4) {
        player_y16 = CEIL_Y << 4;
        player_vy = 0;
    }
    player_x = player_x16 >> 4;
    player_y = player_y16 >> 4;
    if (player_y >= FLOOR_Y)
        pl_crash = 1;                   /* bateu no solo */

    /* inimigo: persegue a altitude, vira nas bordas, atira */
    if (!enemy_active) {
        if (--enemy_respawn <= 0)
            spawn_enemy();
    } else {
        pl_j = 16 + wave * 2;           /* velocidade 1/16 px */
        if (pl_j > 30) pl_j = 30;
        enemy_x16 += enemy_facing * pl_j;
        pl_j = (CLIMB_VY >> 1) + wave * 3;
        if (pl_j > CLIMB_VY) pl_j = CLIMB_VY;
        if (enemy_y < player_y - 2)
            enemy_y16 += pl_j;
        else if (enemy_y > player_y + 2)
            enemy_y16 -= pl_j;
        if (enemy_y16 < CEIL_Y << 4)
            enemy_y16 = CEIL_Y << 4;
        if (enemy_y16 > (FLOOR_Y - 4) << 4)
            enemy_y16 = (FLOOR_Y - 4) << 4;
        enemy_x = enemy_x16 >> 4;
        enemy_y = enemy_y16 >> 4;
        if (enemy_x <= 2)
            enemy_facing = 1;
        if (enemy_x >= 128 - PLANE_W - 2)
            enemy_facing = -1;
        if (enemy_fire_cool > 0)
            enemy_fire_cool--;
        else if (invuln_frames == 0 &&
                 enemy_y - player_y < (PLANE_H >> 1) + 2 &&
                 player_y - enemy_y < (PLANE_H >> 1) + 2 &&
                 ((enemy_facing > 0 && player_x > enemy_x &&
                   player_x - enemy_x < 95) ||
                  (enemy_facing < 0 && player_x < enemy_x &&
                   enemy_x - player_x < 95)))
            enemy_fire();
        /* colisao entre os avioes: caem os dois */
        if (!pl_crash && invuln_frames == 0 &&
            player_x + PLANE_W - 3 > enemy_x &&
            enemy_x + PLANE_W - 3 > player_x &&
            player_y + PLANE_H - 2 > enemy_y &&
            enemy_y + PLANE_H - 2 > player_y) {
            enemy_active = 0;
            enemy_respawn = 55;
            flash_x = enemy_x;
            flash_y = enemy_y;
            flash_timer = 10;
            pl_crash = 1;
        }
    }

    /* tiros do jogador */
    for (pl_i = 0; pl_i < MAXBUL; pl_i++) {
        if (!bul_active[pl_i])
            continue;
        bul_x[pl_i] += bul_vx[pl_i];
        if (bul_x[pl_i] < -4 || bul_x[pl_i] > 128) {
            bul_active[pl_i] = 0;
            continue;
        }
        if (enemy_active &&
            bul_x[pl_i] + 4 > enemy_x &&
            bul_x[pl_i] < enemy_x + PLANE_W &&
            bul_y[pl_i] >= enemy_y &&
            bul_y[pl_i] < enemy_y + PLANE_H) {
            bul_active[pl_i] = 0;
            kill_enemy();
        }
    }
    /* tiros do inimigo */
    for (pl_i = 0; pl_i < MAXEBUL; pl_i++) {
        if (!ebul_active[pl_i])
            continue;
        ebul_x[pl_i] += ebul_vx[pl_i];
        if (ebul_x[pl_i] < -4 || ebul_x[pl_i] > 128) {
            ebul_active[pl_i] = 0;
            continue;
        }
        if (!pl_crash && invuln_frames == 0 &&
            ebul_x[pl_i] + 4 > player_x &&
            ebul_x[pl_i] < player_x + PLANE_W &&
            ebul_y[pl_i] >= player_y &&
            ebul_y[pl_i] < player_y + PLANE_H) {
            ebul_active[pl_i] = 0;
            pl_crash = 1;
        }
    }
}

/* apaga os objetos moveis nas posicoes desenhadas */
static void erase_objects(void)
{
    erase_bg(drawn_px - 2, drawn_py - 2, PLANE_W + 4, PLANE_H + 4);
    if (enemy_active)
        erase_bg(drawn_ex - 2, drawn_ey - 2, PLANE_W + 4,
                 PLANE_H + 4);
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (bul_active[pl_i])
            erase_bg(bul_x[pl_i] - 1, bul_y[pl_i] - 1, 7, 3);
    for (pl_i = 0; pl_i < MAXEBUL; pl_i++)
        if (ebul_active[pl_i])
            erase_bg(ebul_x[pl_i] - 1, ebul_y[pl_i] - 1, 7, 3);
    if (flash_drawn) {
        erase_bg(flash_x - 7, flash_y - 8, PLANE_W + 14,
                 PLANE_H + 10);
        flash_drawn = 0;
    }
}

static void draw_objects(void)
{
    if (flash_timer > 0) {
        explosion(flash_x, flash_y);
        flash_timer--;
        flash_drawn = 1;
    }
    if (enemy_active) {
        draw_plane(enemy_x, enemy_y, enemy_facing, COL_RED,
                   COL_YELLOW);
        drawn_ex = enemy_x;
        drawn_ey = enemy_y;
    }
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (bul_active[pl_i]) {
            rect_fast(bul_x[pl_i], bul_y[pl_i], 4, 1, COL_YELLOW);
            plot(bul_vx[pl_i] > 0 ? bul_x[pl_i] + 4 :
                 bul_x[pl_i] - 1, bul_y[pl_i], COL_RED);
        }
    for (pl_i = 0; pl_i < MAXEBUL; pl_i++)
        if (ebul_active[pl_i]) {
            rect_fast(ebul_x[pl_i], ebul_y[pl_i], 4, 1, COL_RED);
            plot(ebul_vx[pl_i] > 0 ? ebul_x[pl_i] + 4 :
                 ebul_x[pl_i] - 1, ebul_y[pl_i], COL_YELLOW);
        }
    /* invulneravel apos renascer: pisca */
    if (invuln_frames == 0 || (frame_no & 4))
        draw_plane(player_x, player_y, facing, COL_YELLOW,
                   COL_RED);
    drawn_px = player_x;
    drawn_py = player_y;
}

static void reset_run(int fresh)
{
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        bul_active[pl_i] = 0;
    for (pl_i = 0; pl_i < MAXEBUL; pl_i++)
        ebul_active[pl_i] = 0;
    flash_timer = 0;
    flash_drawn = 0;
    player_x16 = 18 << 4;
#ifdef GR_MODE
    player_y16 = 30 << 4;
#else
    player_y16 = 96 << 4;
#endif
    player_x = player_x16 >> 4;
    player_y = player_y16 >> 4;
    player_vy = 0;
    facing = 1;
    boost = 0;
    fire_cool = 0;
    enemy_respawn = 0;
    invuln_frames = fresh ? 0 : 70;
    prev_input = 0xFFFF;
    drawn_px = player_x;
    drawn_py = player_y;
    spawn_enemy();
    draw_hud_frame();
    draw_scene();
    draw_objects();
    draw_hud();
}

/* partida inteira; devolve quando acabam os avioes */
static void play_game(void)
{
    score = 0;
    lives = 3;
    wave = 1;
    kills = 0;
    shots_fired = 0;
    player_downs = 0;
    next_extra = 2000;
    msg_timer = 0;
    mirror_score();
    game_state = 1;
    reset_run(1);
    set_msg("BOA CACADA, ACE!");
    hud_last_msg = -1;

    while (lives > 0) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        if (pl_input & IN_FIRE)
            fire_bullet();
        prev_input = pl_input;

        erase_objects();
        pl_crash = 0;
        for (pl_step = 0; pl_step < pl_dt && !pl_crash; pl_step++)
            update_world();
        drift_clouds();
        if (pl_crash) {
            game_state = 2;
            player_downs++;
            lives--;
            draw_objects();
            erase_bg(player_x - 2, player_y - 2, PLANE_W + 4,
                     PLANE_H + 4);
            explosion(player_x, player_y);
            sfx_start(2);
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
                reset_run(0);
                set_msg("PREPARE-SE!");
                hud_last_msg = -1;
            }
            continue;
        }
        draw_objects();
        draw_hud();
        sfx_tick(pl_dt, 1);
    }
    game_state = 3;
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev;
static int scr_ex, scr_px, scr_py, scr_ey;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    game_state = 0;
    init_background();
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_scene();
    scr_px = 16;
#ifdef GR_MODE
    scr_py = 42;
    scr_ey = 35;
#else
    scr_py = 128;
    scr_ey = 92;
#endif
    player_y = scr_py;
    player_vy = 0;
    boost = 0;
    draw_plane(scr_px, scr_py, 1, COL_YELLOW, COL_RED);
    scr_ex = 96;
    draw_plane(scr_ex, scr_ey, -1, COL_RED, COL_YELLOW);
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "ACE OF", COL_YELLOW, 2);
    draw_text_c(12, "ACES", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    rect_fast(0, 25, 128, 7, COL_BLUE);
    draw_text_c(26, "Q A SOBE DESCE O P VIRA M ATIRA",
                COL_GREEN, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, 52, COL_BLUE);
    draw_text_c(3, "ACE OF", COL_YELLOW, 3);
    draw_text_c(21, "ACES", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "DUELO AEREO - ABATA O INIMIGO",
                COL_YELLOW, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "Q A SOBE DESCE O P VIRA M ATIRA",
                COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 1) == 0) {      /* inimigo cruzando */
            erase_bg(scr_ex - 2, scr_ey - 2, PLANE_W + 4,
                     PLANE_H + 4);
            scr_ex -= 2;
            if (scr_ex < -PLANE_W)
                scr_ex = 128;
            draw_plane(scr_ex, scr_ey, -1, COL_RED, COL_YELLOW);
        }
        if ((frame_no & 7) == 0) {      /* helice do jogador */
            erase_bg(scr_px - 2, scr_py - 2, PLANE_W + 4,
                     PLANE_H + 4);
            draw_plane(scr_px, scr_py, 1, COL_YELLOW, COL_RED);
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
    draw_text(30, 38, "ABATES", COL_GREEN, 1);
    draw_num(58, 38, kills, 3, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_text(30, 94, "PONTOS", COL_GREEN, 1);
    draw_num(58, 94, score, 5, COL_YELLOW);
    draw_text(30, 104, "RECORDE", COL_GREEN, 1);
    draw_num(58, 104, hi_score, 5, COL_YELLOW);
    draw_text(30, 114, "ABATES", COL_GREEN, 1);
    draw_num(58, 114, kills, 3, COL_YELLOW);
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
    boost = 0;
    player_vy = 0;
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
