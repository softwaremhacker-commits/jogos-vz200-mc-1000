/*
 * MOUSETRAP MC-1000 - conversao para o CCE MC-1000
 * ---------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Mousetrap" do catalogo de software do
 * Dick Smith Electronics VZ-200 e as regras genericas do
 * genero labirinto (rato coletando queijo e fugindo dos gatos,
 * com portas que mudam o labirinto). Codigo, labirinto,
 * desenhos e sons sao originais, escritos do zero em C
 * (z88dk, alvo +mc1000); nenhum codigo ou grafico de nenhum
 * programa original foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Labirinto 16x12 casas nas duas; na GR cada casa
 *    tem 8x4 px (pixels altos na tela) e o HUD e compacto.
 *    Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Ghost
 * Hunter / Moon Patrol, ja no aparelho): modo de jogo do
 * MC-1000 (fita principal com -subtype=gaming, TLOAD, origem
 * 0x0100, entrada 0x0200, pagina 0x0100-0x01FF
 * reinicializada, placar espelhado em MC_SCOREA/MC_SCOREB,
 * IRQ da ROM nao encadeada, IRQ propria de 368 Hz so contando
 * ticks), MC6847 com VRAM direta em 0x8000 e CSS=0 (0=verde
 * paredes, 1=amarelo queijo/rato/HUD, 2=azul fundo,
 * 3=vermelho gatos/portas fechadas), desenho incremental
 * (labirinto desenhado uma vez; so as casas sob os bichos sao
 * repintadas a cada quadro), AY-3-8910 direto com reg7
 * reescrito a cada varredura da matriz, e joystick 1 em
 * paralelo a linha Y1 (sobe=I, desce=Q, esquerda=Y,
 * direita=1, fogo=9): quem comeca escolhe o modo -- fogo =
 * joystick, M/espaco = teclado (Q sobe, A desce, O/P lados,
 * M/espaco vira as portas). Sem isso Q (mesmo ponto do
 * "baixo" do joystick) brigaria com o "sobe" do teclado.
 *
 * Regras (um jogador):
 *  - O rato come os 87 queijos (10) e os 4 queijos grandes
 *    dos cantos (50) do labirinto 16x12; limpar tudo avanca
 *    de fase (bonus, gatos mais rapidos, queijo grande mais
 *    curto, portas virando mais seguido).
 *  - 3 gatos perseguem com personalidades (perseguidor,
 *    emboscador, timido) e periodos de dispersao para os
 *    cantos; a caca usa busca em largura no labirinto, ja
 *    contando as portas fechadas como parede.
 *  - As 3 PORTAS do labirinto abrem e fecham juntas de tempos
 *    em tempos (barra no HUD), mudando as rotas do rato e dos
 *    gatos; o fogo vira as portas na hora (com recarga curta).
 *    Porta ocupada adia a virada ate liberar. Com as portas
 *    fechadas todo o queijo continua alcancavel por outro
 *    caminho -- elas mudam a rota, nao trancam o jogo.
 *  - Queijo grande inverte a caca por alguns segundos: gatos
 *    fogem, mudam de cor e valem 200/400/800 em cadeia; gato
 *    comido renasce no centro. Tocar num gato fora disso
 *    perde uma vida (3 vidas, extra a cada 5000).
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define IN_UP     1
#define IN_DOWN   2
#define IN_LEFT   4
#define IN_RIGHT  8
#define IN_FIRE   16

#define COL_GREEN   0           /* paredes */
#define COL_YELLOW  1           /* queijo, rato, HUD */
#define COL_BLUE    2           /* fundo do labirinto */
#define COL_RED     3           /* gatos, portas fechadas */

#define COLS 16
#define ROWS 12
#define NCATS 3
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       12
#define MAZE_Y      12
#define CELL_H      4
#define VIDEO_VAL   0x88
#define HUD_Y       1
#define BANNER_Y    18
#define BANNER_H    30
#define BANNER_T1   24
#define BANNER_T2   33
#define BANNER_SCALE 1
#define GO_Y        10
#define GO_H        46
#define GO_T        15
#define GO_SCALE    1
#define GO_R1       24
#define GO_R2       31
#define GO_R3       38
#define GO_F        47
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       20
#define MAZE_Y      22
#define CELL_H      14
#define VIDEO_VAL   0x98
#define HUD_Y       2
#define BANNER_Y    74
#define BANNER_H    44
#define BANNER_T1   84
#define BANNER_T2   100
#define BANNER_SCALE 2
#define GO_Y        58
#define GO_H        76
#define GO_T        68
#define GO_SCALE    2
#define GO_R1       94
#define GO_R2       104
#define GO_R3       114
#define GO_F        124
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map); bicho 0 = rato,
 * 1..3 = gatos */
int ent_x[4], ent_y[4];         /* casa atual */
int ent_nx[4], ent_ny[4];       /* casa de destino */
int ent_dir[4], ent_prog[4];    /* direcao e avanco 0..15 */
int mouse_want_dir;
int score;
int lives;
int level;
int cheese_left;
int cheese_eaten;
int big_eaten;
int cats_eaten;
int deaths;
int doors_open;
int doors_toggled;
int door_timer;
int door_cooldown;
int fright_frames;
int scatter_mode;
int cat_active[NCATS];
int cat_release[NCATS];
int game_state;                 /* 0 titulo 1 jogo 2 morte 3 fim */
int control_joystick_mode;
unsigned char cheese[COLS * ROWS];  /* 0 nada 1 queijo 2 grande */

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int prev_input;
static int msg_timer;
static char msg_buf[20];
static int msg_i;
static unsigned char blocked[COLS * ROWS]; /* parede ou porta
    fechada; parede/porta/queijo inicial vem do mapa em ROM,
    sem arrays proprios (economia de RAM nos 16 KB) */
static int door_cx[3], door_cy[3];
static int mouse_sx, mouse_sy;
static int cat_sx[NCATS], cat_sy[NCATS];
static int drawn_px[4], drawn_py[4];
static int fright_chain;
static int mode_timer;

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
    {'V', 0x5B6A}, 
    {'-', 0x01C0}, {'!', 0x2482}, 
    
    {0, 0}
};

static int dt_x, dt_y, dt_r, dt_col, dt_scale, dt_i;
static unsigned int dt_mask;
static unsigned char dt_c;
static const char *dt_s;
static const struct glyph *dt_g;
static char dn_buf[8];
static int dn_i;

static int dt_cx, dt_cy, dt_run;
static unsigned int dt_m2;

static void draw_text(int x, int y, const char *str,
                      unsigned char c, int scale)
{
    dt_x = x; dt_y = y; dt_s = str; dt_c = c; dt_scale = scale;
    for (; *dt_s; dt_s++) {
        dt_g = font;
        while (dt_g->ch && dt_g->ch != *dt_s) dt_g++;
        dt_mask = 0x4000;
        dt_cy = dt_y;
        for (dt_r = 0; dt_r < 5; dt_r++, dt_cy += dt_scale) {
            dt_cx = dt_x;
            dt_col = 0;
            while (dt_col < 3) {
                if (dt_g->bits & dt_mask) {
                    dt_run = 1;
                    dt_m2 = dt_mask >> 1;
                    while (dt_col + dt_run < 3 &&
                           (dt_g->bits & dt_m2)) {
                        dt_run++;
                        dt_m2 >>= 1;
                        dt_mask >>= 1;
                    }
                    rect_fast(dt_cx, dt_cy,
                              dt_scale == 1 ? dt_run :
                              dt_run * dt_scale,
                              dt_scale, dt_c);
                    dt_col += dt_run;
                    dt_cx += dt_scale == 1 ? dt_run :
                             dt_run * dt_scale;
                } else {
                    dt_col++;
                    dt_cx += dt_scale;
                }
                dt_mask >>= 1;
            }
        }
        dt_x += dt_scale << 2;
    }
}

static void draw_text_c(int y, const char *str, unsigned char c,
                        int scale)
{
    dt_i = 0;
    while (str[dt_i])
        dt_i++;
    draw_text((128 - (dt_i * 4 * scale - scale)) >> 1,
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

static void plot(int x, int y, unsigned char c)
{
    if (x >= 0 && x < 128 && y >= 0 && y < SCREEN_H)
        rect_fast(x, y, 1, 1, c);
}

/* ---------------- som (AY-3-8910) ----------------
 * Canal A: efeitos. Ruido no canal C: morte. Mixer 0x5C:
 * IOA saida, IOB entrada, tom A ligado, ruido so no C; a
 * varredura da matriz reescreve o mesmo valor, som e entrada
 * nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind; /* 1 queijo 2 grande 3 gato 4 morte
                        5 porta 6 fanfarra */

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
    if (kind == 1 && sfx_frames > 0 && sfx_kind != 1)
        return;                     /* nao corta efeito maior */
    if (sfx_frames > 0 && sfx_kind == 4 && kind != 4)
        return;
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 3 : (kind == 2) ? 18 :
                 (kind == 3) ? 16 : (kind == 4) ? 40 :
                 (kind == 5) ? 8 : 44;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt)
{
    if (sfx_frames > 0) {
        sfx_period = 95; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* queijo: bip alternado */
            sfx_period = (cheese_eaten & 1) ? 190 : 143;
            sfx_vol = 7;
        } else if (sfx_kind == 2) { /* queijo grande: sobe */
            static const int n2[4] = { 255, 191, 152, 114 };
            sfx_period = n2[(18 - sfx_frames) >> 2 > 3 ? 3 :
                            (18 - sfx_frames) >> 2];
            sfx_vol = 11;
        } else if (sfx_kind == 3) { /* gato comido: varredura */
            sfx_period = 480 - (16 - sfx_frames) * 26;
            sfx_vol = 11;
        } else if (sfx_kind == 4) { /* morte: desce */
            sfx_period = 160 + (40 - sfx_frames) * 18;
            sfx_vol = 12;
        } else if (sfx_kind == 5) { /* porta: baque grave */
            sfx_period = 700 - (8 - sfx_frames) * 40;
            sfx_vol = 10;
        } else {                    /* fanfarra */
            static const int n6[6] = { 255, 191, 152, 127, 95, 95 };
            sfx_period = n6[(44 - sfx_frames) >> 3 > 5 ? 5 :
                            (44 - sfx_frames) >> 3];
            sfx_vol = 11;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 4 && sfx_frames > 0)
        ay_noise(9, 11);
    else
        ay_noise(16, 0);
}

/* ---------------- entrada: matriz direta pelo AY ----------------
 * Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08
 * Teclado: Q sobe, A desce, O esquerda, P direita, M/espaco
 * fogo (vira as portas). Joystick: direcoes e fogo. */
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
    fw_dt = (int)(fw_now - next_frame);
    fw_dt = fw_dt >= 54 ? 3 : fw_dt >= 36 ? 2 : 1;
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
    for (msg_i = 0; msg_i < (int)sizeof(msg_buf) - 1 && s[msg_i];
         msg_i++)
        msg_buf[msg_i] = s[msg_i];
    msg_buf[msg_i] = 0;
    msg_timer = 60;
}

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_extra) {
        next_extra += 5000;
        if (lives < 5) lives++;
        set_msg("VIDA EXTRA!");
        sfx_start(6);
    }
    mirror_score();
}

/* ---------------- labirinto (original) ----------------
 * # parede  . queijo  o queijo grande  D porta
 * S saida do rato  G saida dos gatos. Com as portas fechadas
 * todo o queijo segue alcancavel (conferido no smoke test
 * pela busca em largura do proprio jogo e fora dele). */
static const char *maze_map[ROWS] = {
    "################",
    "#o....#....#..o#",
    "#.##..#....#.#.#",
    "#..#..D.##...#.#",
    "##.#.##....#.#.#",
    "#....#..##.#...#",
    "#.##..GGG..##..#",
    "#..#.##..##.#..#",
    "#.D...#..#....D#",
    "#.####.#.##.##.#",
    "#o....S.......o#",
    "################"
};

static const signed char dir_dx[4] = { 0, 0, -1, 1 };
static const signed char dir_dy[4] = { -1, 1, 0, 0 };
#define DIR_UP 0
#define DIR_DOWN 1
#define DIR_LEFT 2
#define DIR_RIGHT 3

static int gm_x, gm_y, gm_i;
static int ndoors_found, ncats_found;

static void init_maze_data(void)
{
    ndoors_found = 0;
    ncats_found = 0;
    for (gm_y = 0; gm_y < ROWS; gm_y++)
        for (gm_x = 0; gm_x < COLS; gm_x++) {
            char c = maze_map[gm_y][gm_x];
            if (c == 'D' && ndoors_found < 3) {
                door_cx[ndoors_found] = gm_x;
                door_cy[ndoors_found] = gm_y;
                ndoors_found++;
            }
            if (c == 'S') { mouse_sx = gm_x; mouse_sy = gm_y; }
            if (c == 'G' && ncats_found < NCATS) {
                cat_sx[ncats_found] = gm_x;
                cat_sy[ncats_found] = gm_y;
                ncats_found++;
            }
        }
}

static void update_blocked(void)
{
    for (gm_y = 0; gm_y < ROWS; gm_y++)
        for (gm_x = 0; gm_x < COLS; gm_x++) {
            char c = maze_map[gm_y][gm_x];
            blocked[gm_y * COLS + gm_x] =
                (c == '#') || (c == 'D' && !doors_open);
        }
}

static int passable(int x, int y)
{
    if (x < 0 || x >= COLS || y < 0 || y >= ROWS)
        return 0;
    return !blocked[y * COLS + x];
}

/* ---------------- desenho das casas ---------------- */
static int dc_px, dc_py;

static void draw_cell(int cx, int cy)
{
    dc_px = cx << 3;
#ifdef GR_MODE
    dc_py = MAZE_Y + (cy << 2);
#else
    dc_py = MAZE_Y + (cy << 3) + (cy << 2) + (cy << 1);
#endif
    gm_i = cy * COLS + cx;
    if (maze_map[cy][cx] == '#') {
        rect_fast(dc_px, dc_py, 8, CELL_H, COL_GREEN);
#ifdef GR_MODE
        rect_fast(dc_px + 1, dc_py + 1, 6, 1, COL_BLUE);
        plot(dc_px + ((cx + cy) & 1 ? 2 : 5), dc_py + 3, COL_BLUE);
#else
        rect_fast(dc_px + 1, dc_py + 4, 6, 1, COL_BLUE);
        rect_fast(dc_px + ((cx + cy) & 1 ? 2 : 5), dc_py + 9,
                  1, 4, COL_BLUE);
#endif
        return;
    }
    rect_fast(dc_px, dc_py, 8, CELL_H, COL_BLUE);
    if (maze_map[cy][cx] == 'D') {
        if (doors_open) {           /* aberta: batentes */
            rect_fast(dc_px, dc_py, 1, CELL_H, COL_GREEN);
            rect_fast(dc_px + 7, dc_py, 1, CELL_H, COL_GREEN);
            rect_fast(dc_px + 2, dc_py, 4, 1, COL_YELLOW);
        } else {                    /* fechada: grade vermelha */
            rect_fast(dc_px, dc_py, 8, CELL_H, COL_RED);
#ifdef GR_MODE
            plot(dc_px + 2, dc_py + 1, COL_YELLOW);
            plot(dc_px + 5, dc_py + 1, COL_YELLOW);
            plot(dc_px + 2, dc_py + 3, COL_YELLOW);
            plot(dc_px + 5, dc_py + 3, COL_YELLOW);
#else
            rect_fast(dc_px + 2, dc_py + 1, 1, CELL_H - 2,
                      COL_YELLOW);
            rect_fast(dc_px + 5, dc_py + 1, 1, CELL_H - 2,
                      COL_YELLOW);
            rect_fast(dc_px, dc_py + 6, 8, 2, COL_YELLOW);
#endif
        }
        return;
    }
    if (cheese[gm_i] == 1) {
#ifdef GR_MODE
        rect_fast(dc_px + 3, dc_py + 1, 2, 2, COL_YELLOW);
#else
        rect_fast(dc_px + 3, dc_py + 6, 2, 3, COL_YELLOW);
#endif
    } else if (cheese[gm_i] == 2) { /* queijo grande: cunha */
#ifdef GR_MODE
        rect_fast(dc_px + 1, dc_py + 1, 6, 2, COL_YELLOW);
        plot(dc_px + 3, dc_py + 1, COL_BLUE);
        plot(dc_px + 5, dc_py + 2, COL_BLUE);
#else
        rect_fast(dc_px + 2, dc_py + 3, 4, 2, COL_YELLOW);
        rect_fast(dc_px + 1, dc_py + 5, 6, 5, COL_YELLOW);
        plot(dc_px + 3, dc_py + 6, COL_BLUE);
        plot(dc_px + 5, dc_py + 8, COL_BLUE);
        plot(dc_px + 2, dc_py + 8, COL_RED);
#endif
    }
}

static int mz_py;

static void draw_maze(void)
{
    rect_fast(0, MAZE_Y, 128, ROWS * CELL_H, COL_BLUE);
    mz_py = MAZE_Y;
    for (gm_y = 0; gm_y < ROWS; gm_y++, mz_py += CELL_H)
        for (gm_x = 0; gm_x < COLS; gm_x++) {
            gm_i = gm_y * COLS + gm_x;
            if (maze_map[gm_y][gm_x] == '#' ||
                maze_map[gm_y][gm_x] == 'D' ||
                cheese[gm_i] == 2)
                draw_cell(gm_x, gm_y);
            else if (cheese[gm_i] == 1)
#ifdef GR_MODE
                rect_fast((gm_x << 3) + 3, mz_py + 1,
                          2, 2, COL_YELLOW);
#else
                rect_fast((gm_x << 3) + 3, mz_py + 6,
                          2, 3, COL_YELLOW);
#endif
        }
}

/* ---------------- desenhos dos bichos (originais) ------- */
static void draw_mouse(int px, int py, int dir)
{
#ifdef GR_MODE
    rect_fast(px + 1, py + 1, 6, 2, COL_YELLOW);    /* corpo */
    plot(px + 2, py, COL_RED);                      /* orelha */
    plot(px + 5, py, COL_RED);
    plot(px + (dir == DIR_LEFT ? 1 : 6), py + 1, COL_BLUE);
    plot(px + (dir == DIR_RIGHT ? 0 : 7), py + 2, COL_RED);
#else
    if (dir == DIR_RIGHT)                           /* rabo */
        rect_fast(px - 2, py + 10, 3, 1, COL_RED);
    else if (dir == DIR_LEFT)
        rect_fast(px + 7, py + 10, 3, 1, COL_RED);
    else
        rect_fast(px + 3, py + 12, 1, 2, COL_RED);
    rect_fast(px + 2, py + 2, 2, 3, COL_RED);       /* orelhas */
    rect_fast(px + 5, py + 2, 2, 3, COL_RED);
    rect_fast(px + 1, py + 4, 6, 8, COL_YELLOW);    /* corpo */
    if (dir == DIR_LEFT) {                          /* focinho/olho */
        plot(px, py + 7, COL_RED);
        plot(px + 2, py + 6, COL_BLUE);
    } else if (dir == DIR_RIGHT) {
        plot(px + 7, py + 7, COL_RED);
        plot(px + 5, py + 6, COL_BLUE);
    } else {
        plot(px + 3, py + (dir == DIR_UP ? 3 : 10), COL_RED);
        plot(px + 2, py + 6, COL_BLUE);
        plot(px + 5, py + 6, COL_BLUE);
    }
#endif
}

static void draw_cat(int px, int py, int dir, int fright)
{
    unsigned char body = fright ?
        ((fright_frames < 40 && (frame_no & 4)) ?
         COL_YELLOW : COL_GREEN) : COL_RED;
#ifdef GR_MODE
    rect_fast(px + 1, py + 1, 6, 2, body);          /* corpo */
    plot(px + 1, py, body);                         /* orelhas */
    plot(px + 6, py, body);
    plot(px + 2, py + 1, COL_YELLOW);               /* olhos */
    plot(px + 5, py + 1, COL_YELLOW);
    plot(px + (dir == DIR_LEFT ? 7 : 0), py + 3, body);
#else
    rect_fast(px + 1, py + 1, 2, 3, body);          /* orelhas */
    rect_fast(px + 5, py + 1, 2, 3, body);
    rect_fast(px + 1, py + 4, 6, 9, body);          /* corpo */
    rect_fast(px + 2, py + 6, 1, 2, COL_YELLOW);    /* olhos */
    rect_fast(px + 5, py + 6, 1, 2, COL_YELLOW);
    rect_fast(px + 2, py + 10, 4, 1, COL_YELLOW);   /* focinho */
    if (dir == DIR_LEFT)                            /* rabo */
        rect_fast(px + 7, py + 8, 2, 1, body);
    else
        rect_fast(px - 1, py + 8, 2, 1, body);
#endif
}

static int ent_px(int e)
{
    return (ent_x[e] << 3) + dir_dx[ent_dir[e]] * (ent_prog[e] >> 1);
}

static int ent_py(int e)
{
#ifdef GR_MODE
    return MAZE_Y + (ent_y[e] << 2) +
           dir_dy[ent_dir[e]] * (ent_prog[e] >> 2);
#else
    return MAZE_Y + (ent_y[e] << 3) + (ent_y[e] << 2) +
           (ent_y[e] << 1) +
           dir_dy[ent_dir[e]] *
           ((ent_prog[e] << 3) + (ent_prog[e] << 2) +
            (ent_prog[e] << 1)) / 16;
#endif
}

/* apaga um bicho repintando as casas sob o desenho dele */
static int er_cx0, er_cx1, er_cy0, er_cy1, er_x, er_y;

static void erase_ent(int e)
{
    er_cx0 = (drawn_px[e] - 2) >> 3;
    er_cx1 = (drawn_px[e] + 9) >> 3;
#ifdef GR_MODE
    er_cy0 = (drawn_py[e] - MAZE_Y) >> 2;
    er_cy1 = (drawn_py[e] + CELL_H - 1 - MAZE_Y) >> 2;
#else
    er_cy0 = 0;
    er_x = drawn_py[e] - MAZE_Y;
    while (er_x >= CELL_H) {
        er_x -= CELL_H;
        er_cy0++;
    }
    er_cy1 = er_cy0 + (er_x > 0 ? 1 : 0);
#endif
    if (er_cx0 < 0) er_cx0 = 0;
    if (er_cx1 >= COLS) er_cx1 = COLS - 1;
    if (er_cy0 < 0) er_cy0 = 0;
    if (er_cy1 >= ROWS) er_cy1 = ROWS - 1;
    for (er_y = er_cy0; er_y <= er_cy1; er_y++)
        for (er_x = er_cx0; er_x <= er_cx1; er_x++)
            draw_cell(er_x, er_y);
}

static void draw_ents(void)
{
    for (gm_i = 1; gm_i <= NCATS; gm_i++) {
        drawn_px[gm_i] = ent_px(gm_i);
        drawn_py[gm_i] = ent_py(gm_i);
        draw_cat(drawn_px[gm_i], drawn_py[gm_i],
                     ent_dir[gm_i], fright_frames > 0);
    }
    drawn_px[0] = ent_px(0);
    drawn_py[0] = ent_py(0);
    draw_mouse(drawn_px[0], drawn_py[0], ent_dir[0]);
}

static int er_e;

static void erase_ents(void)
{
    /* variavel propria: draw_cell usa gm_i por dentro */
    for (er_e = 0; er_e <= NCATS; er_e++)
        erase_ent(er_e);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_msg, hud_last_doorw;

static int door_period(void)
{
    int p = 220 - level * 15;
    return p < 130 ? 130 : p;
}

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 1, "FASE", COL_YELLOW, 1);
    rect_fast(0, 62, 128, 2, COL_BLUE);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(58, 2, "FASE", COL_YELLOW, 1);
    draw_text(2, 11, "RECORDE", COL_GREEN, 1);
    draw_num(32, 11, hi_score, 5, COL_GREEN);
    draw_text(58, 11, "PORTA", COL_GREEN, 1);
    rect_fast(0, 190, 128, 2, COL_BLUE);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_msg = hud_last_doorw = -1;
}

static void draw_hud(void)
{
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, HUD_Y, 22, 5, COL_BLUE);
        draw_num(26, HUD_Y, score, 5, COL_YELLOW);
    }
    if (level != hud_last_level) {
        hud_last_level = level;
        rect_fast(76, HUD_Y, 10, 5, COL_BLUE);
        draw_num(76, HUD_Y, level, 2, COL_RED);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(94, HUD_Y, 32, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(94 + hud_i * 7, HUD_Y + 1, 5, 2,
                      COL_YELLOW);
            plot(95 + hud_i * 7, HUD_Y, COL_RED);
            plot(98 + hud_i * 7, HUD_Y, COL_RED);
        }
    }
    /* barra das portas: enche ate a proxima virada;
     * amarela = abertas, vermelha = fechadas */
    hud_i = hud_last_doorw;
    if ((frame_no & 7) == 0)
        hud_i = door_timer * 40 / door_period();
    if (hud_i != hud_last_doorw) {
        hud_last_doorw = hud_i;
#ifdef GR_MODE
        rect_fast(0, 62, 128, 2, COL_BLUE);
        rect_fast(0, 62, door_timer * 128 / door_period(), 2,
                  doors_open ? COL_YELLOW : COL_RED);
#else
        rect_fast(80, 11, 42, 5, COL_GREEN);
        rect_fast(80, 11, hud_i, 5,
                  doors_open ? COL_YELLOW : COL_RED);
#endif
    }
#ifndef GR_MODE
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(2, 11, 76, 5, COL_BLUE);
        if (hud_i)
            draw_text(2, 11, msg_buf, COL_YELLOW, 1);
        else {
            draw_text(2, 11, "RECORDE", COL_GREEN, 1);
            draw_num(32, 11, hi_score, 5, COL_GREEN);
            draw_text(58, 11, "PORTA", COL_GREEN, 1);
        }
    }
#endif
}

/* ---------------- busca em largura (caca dos gatos) ---- */
static unsigned char bfs_dist[COLS * ROWS];
static unsigned char bfs_q[104]; /* so transitaveis */
static int bfs_head, bfs_tail, bfs_cur, bfs_x, bfs_d;

static void bfs_from(int tx, int ty)
{
    for (bfs_cur = 0; bfs_cur < COLS * ROWS; bfs_cur++)
        bfs_dist[bfs_cur] = 255;
    if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS ||
        blocked[ty * COLS + tx]) {  /* alvo em parede: o rato */
        tx = ent_x[0];
        ty = ent_y[0];
    }
    bfs_head = bfs_tail = 0;
    bfs_q[bfs_tail++] = (unsigned char)(ty * COLS + tx);
    bfs_dist[ty * COLS + tx] = 0;
    while (bfs_head < bfs_tail) {
        bfs_cur = bfs_q[bfs_head++];
        bfs_x = bfs_cur & 15;
        bfs_d = bfs_dist[bfs_cur] + 1;
        if (bfs_cur >= COLS && !blocked[bfs_cur - COLS] &&
            bfs_dist[bfs_cur - COLS] == 255) {
            bfs_dist[bfs_cur - COLS] = (unsigned char)bfs_d;
            bfs_q[bfs_tail++] = (unsigned char)(bfs_cur - COLS);
        }
        if (bfs_cur < COLS * (ROWS - 1) &&
            !blocked[bfs_cur + COLS] &&
            bfs_dist[bfs_cur + COLS] == 255) {
            bfs_dist[bfs_cur + COLS] = (unsigned char)bfs_d;
            bfs_q[bfs_tail++] = (unsigned char)(bfs_cur + COLS);
        }
        if (bfs_x > 0 && !blocked[bfs_cur - 1] &&
            bfs_dist[bfs_cur - 1] == 255) {
            bfs_dist[bfs_cur - 1] = (unsigned char)bfs_d;
            bfs_q[bfs_tail++] = (unsigned char)(bfs_cur - 1);
        }
        if (bfs_x < COLS - 1 && !blocked[bfs_cur + 1] &&
            bfs_dist[bfs_cur + 1] == 255) {
            bfs_dist[bfs_cur + 1] = (unsigned char)bfs_d;
            bfs_q[bfs_tail++] = (unsigned char)(bfs_cur + 1);
        }
    }
}

/* ---------------- logica ---------------- */
static int pl_input, pl_dt, pl_step, pl_i, pl_j;
static int pl_dead, pl_level_done;
static int ch_x, ch_y, ch_best, ch_bestd, ch_d, ch_nx, ch_ny;
static int ch_tx, ch_ty, ch_rev;

static int door_occupied(void)
{
    for (pl_i = 0; pl_i < 3; pl_i++)
        for (pl_j = 0; pl_j <= NCATS; pl_j++)
            if ((ent_x[pl_j] == door_cx[pl_i] &&
                 ent_y[pl_j] == door_cy[pl_i]) ||
                (ent_prog[pl_j] > 0 &&
                 ent_nx[pl_j] == door_cx[pl_i] &&
                 ent_ny[pl_j] == door_cy[pl_i]))
                return 1;
    return 0;
}

static void toggle_doors(void)
{
    doors_open = !doors_open;
    update_blocked();
    doors_toggled++;
    door_timer = door_period();
    door_cooldown = 40;
    hud_last_doorw = -1;
    for (pl_i = 0; pl_i < 3; pl_i++)
        draw_cell(door_cx[pl_i], door_cy[pl_i]);
    set_msg(doors_open ? "PORTAS ABERTAS" : "PORTAS FECHADAS");
    sfx_start(5);
}

static void try_toggle_doors(void)
{
    if (door_occupied()) {
        door_timer = 10;            /* adia ate liberar a porta */
        return;
    }
    toggle_doors();
}

static void eat_at_mouse(void)
{
    gm_i = ent_y[0] * COLS + ent_x[0];
    if (cheese[gm_i] == 1) {
        cheese[gm_i] = 0;
        cheese_left--;
        cheese_eaten++;
        add_score(10);
        sfx_start(1);
    } else if (cheese[gm_i] == 2) {
        cheese[gm_i] = 0;
        cheese_left--;
        cheese_eaten++;
        big_eaten++;
        add_score(50);
        fright_frames = 140 - level * 12;
        if (fright_frames < 60) fright_frames = 60;
        fright_chain = 0;
        set_msg("QUEIJO GRANDE!");
        sfx_start(2);
        /* gatos invertem a direcao ao comecar a fuga */
        for (pl_i = 1; pl_i <= NCATS; pl_i++)
            if (cat_active[pl_i - 1] && ent_prog[pl_i] > 0) {
                pl_j = ent_x[pl_i];
                ent_x[pl_i] = ent_nx[pl_i];
                ent_nx[pl_i] = pl_j;
                pl_j = ent_y[pl_i];
                ent_y[pl_i] = ent_ny[pl_i];
                ent_ny[pl_i] = pl_j;
                ent_prog[pl_i] = 16 - ent_prog[pl_i];
                ent_dir[pl_i] ^= 1; /* inverte a direcao */
            }
    }
}

/* escolhe a proxima casa do gato c (0..2) */
static void cat_choose(int c)
{
    int e = c + 1;
    ch_x = ent_x[e];
    ch_y = ent_y[e];
    if (fright_frames > 0) {
        bfs_from(ent_x[0], ent_y[0]);   /* foge: maior distancia */
    } else if (scatter_mode) {
        static const signed char corner_x[3] = { 1, 14, 14 };
        static const signed char corner_y[3] = { 1, 1, 10 };
        bfs_from(corner_x[c], corner_y[c]);
    } else if (c == 0) {                /* perseguidor */
        bfs_from(ent_x[0], ent_y[0]);
    } else if (c == 1) {                /* emboscador */
        ch_tx = ent_x[0] + dir_dx[ent_dir[0]] * 3;
        ch_ty = ent_y[0] + dir_dy[ent_dir[0]] * 3;
        bfs_from(ch_tx, ch_ty);
    } else {                            /* timido */
        ch_tx = ent_x[0] - ch_x;
        ch_ty = ent_y[0] - ch_y;
        if (ch_tx * ch_tx + ch_ty * ch_ty > 25)
            bfs_from(ent_x[0], ent_y[0]);
        else
            bfs_from(1, 10);
    }
    ch_rev = ent_dir[e] ^ 1;    /* direcao oposta */
    ch_best = -1;
    ch_bestd = fright_frames > 0 ? -1 : 999;
    for (ch_d = 0; ch_d < 4; ch_d++) {
        if (ch_d == ch_rev)
            continue;
        ch_nx = ch_x + dir_dx[ch_d];
        ch_ny = ch_y + dir_dy[ch_d];
        if (!passable(ch_nx, ch_ny))
            continue;
        pl_j = bfs_dist[ch_ny * COLS + ch_nx];
        if (pl_j == 255)
            pl_j = 200;
        if (fright_frames > 0 ? (pl_j > ch_bestd) :
                                (pl_j < ch_bestd)) {
            ch_bestd = pl_j;
            ch_best = ch_d;
        }
    }
    if (ch_best < 0) {              /* beco sem saida: volta */
        ch_best = ch_rev;
        if (!passable(ch_x + dir_dx[ch_best],
                      ch_y + dir_dy[ch_best]))
            return;                 /* preso: fica parado */
    }
    rng_state = rng_state * 25173U + 13849U;
    if (fright_frames == 0 && ((rng_state >> 8) & 15) < 2) {
        /* toque de acaso nas encruzilhadas */
        ch_d = (rng_state >> 12) & 3;
        if (ch_d != ch_rev &&
            passable(ch_x + dir_dx[ch_d], ch_y + dir_dy[ch_d]))
            ch_best = ch_d;
    }
    ent_dir[e] = ch_best;
    ent_nx[e] = ch_x + dir_dx[ch_best];
    ent_ny[e] = ch_y + dir_dy[ch_best];
}

/* avanca um bicho um passo de logica (1/20 s) */
static void ent_step(int e, int speed)
{
    if (ent_prog[e] == 0) {
        ent_nx[e] = ent_x[e];
        ent_ny[e] = ent_y[e];
        if (e == 0) {
            if (passable(ent_x[0] + dir_dx[mouse_want_dir],
                         ent_y[0] + dir_dy[mouse_want_dir]))
                ent_dir[0] = mouse_want_dir;
            if (!passable(ent_x[0] + dir_dx[ent_dir[0]],
                          ent_y[0] + dir_dy[ent_dir[0]]))
                return;             /* parede: parado */
            ent_nx[0] = ent_x[0] + dir_dx[ent_dir[0]];
            ent_ny[0] = ent_y[0] + dir_dy[ent_dir[0]];
        } else {
            if (!cat_active[e - 1] || cat_release[e - 1] > 0)
                return;
            cat_choose(e - 1);
            if (ent_nx[e] == ent_x[e] && ent_ny[e] == ent_y[e])
                return;
        }
    }
    ent_prog[e] += speed;
    if (ent_prog[e] >= 16) {
        ent_prog[e] -= 16;
        ent_x[e] = ent_nx[e];
        ent_y[e] = ent_ny[e];
        if (e == 0)
            eat_at_mouse();
        /* o resto do avanco continua no proximo passo, ja
         * com a nova direcao escolhida na chegada */
        if (ent_prog[e] > 0) {
            int keep = ent_prog[e];
            ent_prog[e] = 0;
            ent_step(e, keep);
        }
    }
}

static int sub_x(int e)
{
    return ent_x[e] * 16 + dir_dx[ent_dir[e]] * ent_prog[e];
}

static int sub_y(int e)
{
    return ent_y[e] * 16 + dir_dy[ent_dir[e]] * ent_prog[e];
}

static void check_collisions(void)
{
    for (pl_i = 0; pl_i < NCATS; pl_i++) {
        if (!cat_active[pl_i] || cat_release[pl_i] > 0)
            continue;
        pl_j = sub_x(0) - sub_x(pl_i + 1);
        if (pl_j < 0) pl_j = -pl_j;
        if (pl_j > 9)
            continue;
        pl_j = sub_y(0) - sub_y(pl_i + 1);
        if (pl_j < 0) pl_j = -pl_j;
        if (pl_j > 9)
            continue;
        if (fright_frames > 0) {
            cats_eaten++;
            add_score(200 << fright_chain);
            if (fright_chain < 2) fright_chain++;
            set_msg("GATO COMIDO!");
            sfx_start(3);
            cat_active[pl_i] = 0;
            cat_release[pl_i] = 70;
            ent_x[pl_i + 1] = cat_sx[pl_i];
            ent_y[pl_i + 1] = cat_sy[pl_i];
            ent_nx[pl_i + 1] = cat_sx[pl_i];
            ent_ny[pl_i + 1] = cat_sy[pl_i];
            ent_prog[pl_i + 1] = 0;
        } else {
            pl_dead = 1;
        }
    }
}

/* um passo de logica; poe pl_dead / pl_level_done */
static void update_logic(void)
{
    if (msg_timer > 0) msg_timer--;
    if (door_cooldown > 0) door_cooldown--;
    if (--door_timer <= 0)
        try_toggle_doors();
    if (fright_frames > 0)
        fright_frames--;
    if (--mode_timer <= 0) {
        scatter_mode = !scatter_mode;
        mode_timer = scatter_mode ? 80 : 280;
    }
    for (pl_i = 0; pl_i < NCATS; pl_i++)
        if (cat_release[pl_i] > 0) {
            cat_release[pl_i]--;
            if (cat_release[pl_i] == 0)
                cat_active[pl_i] = 1;
        }
    /* rato: virar para tras no meio da casa */
    if (ent_prog[0] > 0 &&
        (mouse_want_dir ^ ent_dir[0]) == 1) {
        pl_j = ent_x[0];
        ent_x[0] = ent_nx[0];
        ent_nx[0] = pl_j;
        pl_j = ent_y[0];
        ent_y[0] = ent_ny[0];
        ent_ny[0] = pl_j;
        ent_prog[0] = 16 - ent_prog[0];
        ent_dir[0] = mouse_want_dir;
    }
    ent_step(0, 4);
    pl_j = 3 + (level > 2 ? 1 : 0) + (level > 5 ? 1 : 0);
    if (fright_frames > 0)
        pl_j = 2;
    for (pl_i = 1; pl_i <= NCATS; pl_i++)
        ent_step(pl_i, pl_j);
    check_collisions();
    if (cheese_left <= 0)
        pl_level_done = 1;
}

static void reset_positions(void)
{
    ent_x[0] = ent_nx[0] = mouse_sx;
    ent_y[0] = ent_ny[0] = mouse_sy;
    ent_dir[0] = DIR_RIGHT;
    mouse_want_dir = DIR_RIGHT;
    ent_prog[0] = 0;
    for (pl_i = 0; pl_i < NCATS; pl_i++) {
        ent_x[pl_i + 1] = ent_nx[pl_i + 1] = cat_sx[pl_i];
        ent_y[pl_i + 1] = ent_ny[pl_i + 1] = cat_sy[pl_i];
        ent_dir[pl_i + 1] = pl_i == 0 ? DIR_LEFT :
                            pl_i == 1 ? DIR_UP : DIR_RIGHT;
        ent_prog[pl_i + 1] = 0;
        cat_active[pl_i] = (pl_i == 0);
        cat_release[pl_i] = pl_i * 55;
    }
    fright_frames = 0;
    fright_chain = 0;
    scatter_mode = 0;
    mode_timer = 280;
    doors_open = 1;
    update_blocked();
    door_timer = door_period();
    door_cooldown = 0;
    prev_input = 0xFFFF;
    draw_hud_frame();
    draw_maze();
    draw_ents();
    draw_hud();
}

static void setup_level(void)
{
    cheese_left = 0;
    for (gm_y = 0; gm_y < ROWS; gm_y++)
        for (gm_x = 0; gm_x < COLS; gm_x++) {
            char c = maze_map[gm_y][gm_x];
            gm_i = gm_y * COLS + gm_x;
            cheese[gm_i] = (c == '.') ? 1 : (c == 'o') ? 2 : 0;
            if (cheese[gm_i])
                cheese_left++;
        }
    reset_positions();
}

static void banner(const char *line1, const char *line2)
{
    rect_fast(14, BANNER_Y, 100, BANNER_H, COL_GREEN);
    rect_fast(16, BANNER_Y + 2, 96, BANNER_H - 4, COL_BLUE);
    draw_text_c(BANNER_T1, line1, COL_YELLOW, BANNER_SCALE);
    draw_text_c(BANNER_T2, line2, COL_GREEN, 1);
}

static void pause_frames(int n)
{
    for (pl_i = 0; pl_i < n; pl_i++) {
        pl_dt = frame_wait();
        frame_no++;
        sfx_tick(pl_dt);
        (void)read_input();
    }
    prev_input = 0xFFFF;
}

/* partida inteira; devolve quando acabam as vidas */
static void play_game(void)
{
    score = 0;
    lives = 3;
    level = 1;
    cheese_eaten = 0;
    big_eaten = 0;
    cats_eaten = 0;
    deaths = 0;
    doors_toggled = 0;
    next_extra = 5000;
    msg_timer = 0;
    mirror_score();
    game_state = 1;
    setup_level();
    set_msg("COMA O QUEIJO!");
    banner("PREPARE-SE", "COMA O QUEIJO");
    pause_frames(36);
    draw_maze();
    draw_ents();

    while (lives > 0) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        if (pl_input & IN_UP) mouse_want_dir = DIR_UP;
        if (pl_input & IN_DOWN) mouse_want_dir = DIR_DOWN;
        if (pl_input & IN_LEFT) mouse_want_dir = DIR_LEFT;
        if (pl_input & IN_RIGHT) mouse_want_dir = DIR_RIGHT;
        if ((pl_input & IN_FIRE) && !(prev_input & IN_FIRE) &&
            door_cooldown == 0)
            try_toggle_doors();
        prev_input = pl_input;

        erase_ents();
        pl_dead = 0;
        pl_level_done = 0;
        for (pl_step = 0; pl_step < pl_dt &&
             !pl_dead && !pl_level_done; pl_step++)
            update_logic();
        draw_ents();
        draw_hud();
        sfx_tick(pl_dt);

        if (pl_dead) {
            game_state = 2;
            deaths++;
            lives--;
            /* explosaozinha no rato */
            erase_ent(0);
            rect_fast(drawn_px[0], drawn_py[0], 8, CELL_H,
                      COL_RED);
            rect_fast(drawn_px[0] + 2, drawn_py[0] + 1, 4,
                      CELL_H - 2, COL_YELLOW);
            sfx_start(4);
            draw_hud();
            pause_frames(50);
            sound_off();
            if (lives > 0) {
                game_state = 1;
                reset_positions();
                banner("PREPARE-SE", "FUJA DOS GATOS");
                pause_frames(30);
                draw_maze();
                draw_ents();
            }
            continue;
        }
        if (pl_level_done) {
            add_score(250 + level * 50);
            sfx_start(6);
            banner("FASE COMPLETA!", "BONUS DE FASE");
            pause_frames(60);
            level++;
            setup_level();
            banner("PREPARE-SE", "GATOS MAIS RAPIDOS");
            pause_frames(30);
            draw_maze();
            draw_ents();
        }
    }
    game_state = 3;
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    game_state = 0;
    level = 1;
    score = 0;
    lives = 3;
    setup_level();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "MOUSETRAP", COL_YELLOW, 2);
    draw_text_c(13, "RATO QUEIJO E GATOS", COL_GREEN, 1);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    rect_fast(0, 56, 128, 8, COL_BLUE);
    draw_text_c(57, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, 52, COL_BLUE);
    draw_text_c(4, "MOUSETRAP", COL_YELLOW, 3);
    draw_text_c(24, "RATO QUEIJO E GATOS", COL_GREEN, 1);
    rect_fast(0, 42, 128, 1, COL_GREEN);
    draw_text_c(45, "Q A O P ANDA - M VIRA PORTAS", COL_YELLOW, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(181, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#endif
    scr_i = 0;
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if (++scr_i >= 44) {        /* portas de enfeite */
            scr_i = 0;
            doors_open = !doors_open;
            update_blocked();
            for (pl_i = 0; pl_i < 3; pl_i++)
                draw_cell(door_cx[pl_i], door_cy[pl_i]);
        }
        frame_wait();
        frame_no++;
    }
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
    rect_fast(14, GO_Y, 100, GO_H, COL_GREEN);
    rect_fast(16, GO_Y + 2, 96, GO_H - 4, COL_BLUE);
    draw_text_c(GO_T, "FIM DE JOGO", COL_YELLOW, GO_SCALE);
    draw_text(30, GO_R1, "PONTOS", COL_GREEN, 1);
    draw_num(58, GO_R1, score, 5, COL_YELLOW);
    draw_text(30, GO_R2, "RECORDE", COL_GREEN, 1);
    draw_num(58, GO_R2, hi_score, 5, COL_YELLOW);
    draw_text(30, GO_R3, "FASE", COL_GREEN, 1);
    draw_num(58, GO_R3, level, 2, COL_YELLOW);
    draw_text_c(GO_F, "FOGO VOLTA", COL_GREEN, 1);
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

static int gmode_i;
static volatile unsigned char *gm_page;

static void gaming_mode_init(void)
{
    gm_page = (volatile unsigned char *)0x0100;
    for (gmode_i = 0; gmode_i < 256; gmode_i++)
        gm_page[gmode_i] = 0xFF;       /* musica/shape/etc. desligados */
    *MC_PLAY = 0x01;
    *MC_PLAYMX = 0x01;
    *MC_HEAD = 0x00;
    *MC_RCRDPT = 0x010B;
    for (gmode_i = 0; gmode_i < 16; gmode_i++)
        MC_RECORD[gmode_i] = 0;
    for (gmode_i = 0; gmode_i < 4; gmode_i++)
        MC_KEY0[gmode_i] = 0xFF;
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
    init_maze_data();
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
