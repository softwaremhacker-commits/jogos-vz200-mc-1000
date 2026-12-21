/*
 * SUPER SNAKE MC-1000 - conversao para o CCE MC-1000
 * --------------------------------------------------
 * Base: titulo "Super Snake" do catalogo Dick Smith Electronics
 * do VZ-200 e as regras genericas do genero cobrinha (snake):
 * guiar a cobra pela arena, comer para crescer e pontuar, nao
 * bater nas paredes nem no proprio corpo, acelerar a cada nivel.
 * Implementacao original, escrita do zero em C (z88dk, alvo
 * +mc1000): nenhum codigo, grafico ou som do original foi
 * copiado; desenhos e sons sao proprios, feitos para o MC-1000.
 *
 * Motor no padrao dos portes do Marcelo (Freeway/HERO/River Raid):
 *  - Modo de jogo do MC-1000: fita principal com -subtype=gaming
 *    (TLOAD, origem 0x0100, entrada 0x0200), pagina de variaveis
 *    0x0100-0x01FF reinicializada na partida (musica/shape
 *    desligados com 0xFF, MC_JOB/MC_JOBM = RET, placar espelhado
 *    em MC_SCOREA/MC_SCOREB) e IRQ da ROM NAO encadeada.
 *  - Duas versoes de video do mesmo fonte (regra do conjunto
 *    MC 1000 - VZ200): CG6 (padrao) e GR (compilar com
 *    -DSNAKE_GR). CG6: 128x192, 4 cores, 2 bits por pixel, VRAM
 *    direta em 0x8000 (32 bytes por linha, 6 KB), porta
 *    0x80 = 0x98. GR: o modo do comando GR do BASIC (CG2 do
 *    MC6847): 128x64, 4 cores, 2 bpp, mesma VRAM em 0x8000
 *    (32 bytes por linha, 2 KB), porta 0x80 = 0x88 (GM=010).
 *    (64x64 seria o CG1, de 1 KB, que nao e o GR do BASIC.)
 *    Nas duas, CSS=0: 0=verde (parede, escamas), 1=amarelo
 *    (cobra, HUD), 2=azul (fundo da arena), 3=vermelho (comida,
 *    olhos). CSS=0 escolhido para ter verde e vermelho vivos
 *    sobre o fundo azul; o CSS=1 nao tem verde nem vermelho de
 *    verdade. So mudam geometria da arena, escala dos desenhos
 *    e layout de HUD/titulo/fim; regras, som, entrada e ritmo
 *    sao os mesmos.
 *  - Desenho incremental: a arena e desenhada uma vez; a cada
 *    passo so a cauda e apagada, a cabeca antiga vira corpo e a
 *    cabeca nova e desenhada (mais comida/bonus quando mudam).
 *    Nada de apagar e redesenhar a cena a cada quadro.
 *  - AY-3-8910 direto (0x20 endereco, 0x40 leitura, 0x60
 *    escrita), reg7 reescrito a cada varredura da matriz
 *    (IOA saida = seletor de linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo do joystick = modo joystick (Q e o "baixo");
 *    M/espaco = modo teclado (Q sobe, A desce, O/P lados).
 *    Sem isso Q geraria sobe+desce e cancelaria.
 *  - IRQ propria de 368 Hz so contando ticks; quadro de 9 ticks
 *    (~41 fps) e passo da cobra a cada N quadros conforme o
 *    nivel, para a velocidade nao depender da taxa de quadros.
 *
 * Regras desta versao (um jogador):
 *  - Arena CG6 de 30x40 celulas de 4x4 px; arena GR de 40x26
 *    celulas de 3x2 px (celula quase quadrada na TV, porque o
 *    pixel do GR e mais alto que largo). Cobra comeca com 5
 *    segmentos andando para a direita; nao pode inverter o
 *    sentido de uma vez (fila de ate 3 curvas).
 *  - Comida (vermelha): +10 pontos e +1 segmento. A cada 5
 *    comidas sobe o nivel e a cobra acelera.
 *  - Bonus (losango) a cada 5 comidas, vale 50 pontos e some
 *    em cerca de 8 segundos se nao for comido.
 *  - Bater na parede ou no proprio corpo perde uma vida (3 no
 *    inicio) e a cobra renasce no centro com 5 segmentos,
 *    mantendo pontos e nivel. Sem vidas, fim de jogo.
 *  - M/espaco (teclado) ou fogo (joystick) pausa e retoma.
 *  - Recorde guardado enquanto o programa estiver ligado.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* parede, escamas, folha */
#define COL_YELLOW  1           /* cobra, HUD */
#define COL_BLUE    2           /* fundo */
#define COL_RED     3           /* comida, olhos, bonus */

#ifdef SNAKE_GR
/* GR (CG2): 128x64, 2 KB de VRAM, porta 0x80 = 0x88.
 * Arena de 40x26 celulas de 3x2 px: (4,10)..(124,62). */
#define VIDEO_PORT  0x88
#define SCREEN_H    64
#define COLS        40
#define ROWS        26
#define CELL_W      3
#define CELL_H      2
#define ARENA_X     4
#define ARENA_Y     10
#define START_X     14
#define HUD_Y       1
#define PAUSE_Y     31
#define PAUSE_CY0   10
#define PAUSE_CY1   16
#define PAUSE_CX0   13
#define PAUSE_CX1   27
#define PROMPT_Y    53
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98.
 * Arena de 30x40 celulas de 4x4 px: (4,24)..(124,184). */
#define VIDEO_PORT  0x98
#define SCREEN_H    192
#define COLS        30
#define ROWS        40
#define CELL_W      4
#define CELL_H      4
#define ARENA_X     4
#define ARENA_Y     24
#define START_X     10
#define HUD_Y       7
#define PAUSE_Y     100
#define PAUSE_CY0   18
#define PAUSE_CY1   22
#define PAUSE_CX0   8
#define PAUSE_CX1   22
#define PROMPT_Y    133
#endif
#define MAXLEN      400

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int score;
int lives;
int level;
int snake_len;
int head_x, head_y;             /* cabeca, em celulas */
int dir_x, dir_y;
int food_x, food_y;
int foods_eaten;
int deaths;
int paused;
int bonus_active;
int control_joystick_mode;
unsigned char snake_xs[MAXLEN];
unsigned char snake_ys[MAXLEN];

static int hi_score;
static int frame_no;
static unsigned int rng;
static int step_timer;
static int bonus_x, bonus_y, bonus_timer;
static int fire_prev;

/* rect_fast em assembly, reaproveitado do Freeway v2; plot e
 * um rect_fast 1x1 (economia de codigo) */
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
    rect_fast(x, y, 1, 1, c);
}

/* ---------------- fonte 3x5 original ---------------- */
struct glyph { char ch; unsigned int bits; };
/* fonte 3x5 original, 15 bits por glifo (linha a linha) */
static const struct glyph font[] = {
    {' ', 0x0000},
    {'0', 0x7B6F},
    {'1', 0x2C97},
    {'2', 0x73E7},
    {'3', 0x72CF},
    {'4', 0x5BC9},
    {'5', 0x79CF},
    {'6', 0x79EF},
    {'7', 0x7292},
    {'8', 0x7BEF},
    {'9', 0x7BCF},
    {'A', 0x2BED},
    {'C', 0x3923},
    {'D', 0x6B6E},
    {'E', 0x79A7},
    {'F', 0x79A4},
    {'G', 0x396B},
    {'I', 0x7497},
    {'J', 0x126A},
    {'K', 0x5BAD},
    {'L', 0x4927},
    {'M', 0x5FED},
    {'N', 0x5FFD},
    {'O', 0x2B6A},
    {'P', 0x6BA4},
    {'Q', 0x2B73},
    {'R', 0x6BAD},
    {'S', 0x388E},
    {'T', 0x7492},
    {'V', 0x5B6A},
    {'Y', 0x5A92},
    {'-', 0x01C0},
    {'!', 0x2482},
    {'B', 0x6BAE},
    {'U', 0x5B6F},
    {'H', 0x5BED},
    {'W', 0x5B7D},
    {'X', 0x5AAD},
    {'Z', 0x72A7},
    {0, 0}
};

static int dt_x, dt_y, dt_r, dt_col, dt_scale;
static unsigned int dt_mask;
static unsigned char dt_c;
static const char *dt_s;
static const struct glyph *dt_g;
static char dn_buf[6];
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

static void draw_num(int x, int y, int value, int digits)
{
    for (dn_i = digits - 1; dn_i >= 0; dn_i--) {
        dn_buf[dn_i] = (char)('0' + value % 10);
        value /= 10;
    }
    dn_buf[digits] = 0;
    draw_text(x, y, dn_buf, COL_YELLOW, 1);
}

/* textos estaticos em tabela (economiza codigo): x=255 centra */
struct txt { unsigned char x, y, c, scale; const char *s; };
static const struct txt *dt_t;
static int dt_n;

static void draw_texts(const struct txt *t, int n)
{
    dt_t = t;
    for (dt_n = n; dt_n > 0; dt_n--, dt_t++) {
        if (dt_t->x == 255)
            draw_text_c(dt_t->y, dt_t->s, dt_t->c, dt_t->scale);
        else
            draw_text(dt_t->x, dt_t->y, dt_t->s, dt_t->c,
                      dt_t->scale);
    }
}

/* ---------------- som (AY-3-8910) ----------------
 * Canal A: efeitos. Mixer 0x7E: IOA saida (bit6=1), IOB entrada
 * (bit7=0), tom A ligado, demais tons e ruido desligados. A
 * varredura da matriz reescreve este mesmo valor no reg7, entao
 * som e entrada nao brigam. */
#define AY_MIXER 0x7E

static int sfx_frames;
static int sfx_kind;    /* 1 comida 2 morte 3 nivel 4 bonus 5 bip */

static void ay_write(unsigned char reg, unsigned char val)
{
    z80_outp(0x20, reg);
    z80_outp(0x60, val);
}

static void ay_tone(int period, int vol)
{
    ay_write(0, (unsigned char)(period & 0xFF));
    ay_write(1, (unsigned char)((period >> 8) & 0x0F));
    ay_write(8, (unsigned char)vol);
}

static void sound_off(void)
{
    ay_tone(0, 0);
    sfx_frames = 0;
}

static void ay_init(void)
{
    ay_write(7, AY_MIXER);
    sound_off();
}

static void sfx_start(int kind)
{
    if (sfx_frames > 0 && sfx_kind == 2 && kind != 3)
        return;                     /* morte nao e cortada */
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 8 : (kind == 2) ? 40 :
                 (kind == 3) ? 36 : (kind == 4) ? 16 : 6;
}

static int sfx_period;

static void sfx_tick(void)
{
    if (sfx_frames <= 0)
        return;
    sfx_frames--;
    if (sfx_kind == 1)              /* comida: bip subindo */
        sfx_period = 220 - sfx_frames * 18;
    else if (sfx_kind == 2)         /* morte: tom descendo */
        sfx_period = 120 + (40 - sfx_frames) * 16;
    else if (sfx_kind == 3) {       /* nivel: fanfarra curta */
        static const int notes[5] = { 255, 191, 152, 127, 95 };
        sfx_period = notes[(36 - sfx_frames) / 8 > 4 ? 4 :
                           (36 - sfx_frames) / 8];
    } else if (sfx_kind == 4)       /* bonus: arpejo rapido */
        sfx_period = (sfx_frames & 4) ? 127 : 191;
    else
        sfx_period = 191;
    ay_tone(sfx_frames <= 0 ? 0 : sfx_period,
            sfx_frames <= 0 ? 0 : 11);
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

static void frame_wait(void)
{
    fw_guard = 0;
    next_frame += 9;                    /* ~41 fps */
    if ((int)(ticks - next_frame) > 9)
        next_frame = ticks;
    while ((int)(ticks - next_frame) < 0) {
        if (++fw_guard > 20000U) {
            next_frame = ticks;
            break;
        }
    }
}

/* ---------------- desenho das celulas ---------------- */

static int dc_px, dc_py;

static void cell_xy(int cx, int cy)
{
    dc_px = ARENA_X + cx * CELL_W;
    dc_py = ARENA_Y + cy * CELL_H;
}

static void draw_empty(int cx, int cy)
{
    cell_xy(cx, cy);
    rect_fast(dc_px, dc_py, CELL_W, CELL_H, COL_BLUE);
}

static void draw_body(int cx, int cy)
{
    cell_xy(cx, cy);
    rect_fast(dc_px, dc_py, CELL_W, CELL_H, COL_YELLOW);
#ifdef SNAKE_GR
    rect_fast(dc_px + 1, dc_py, 1, CELL_H, COL_GREEN);
#else
    rect_fast(dc_px + 1, dc_py + 1, 2, 2, COL_GREEN);
#endif
}

static void draw_head(void)
{
    cell_xy(head_x, head_y);
    rect_fast(dc_px, dc_py, CELL_W, CELL_H, COL_YELLOW);
#ifdef SNAKE_GR
    /* olhos vermelhos na borda voltada para o movimento */
    if (dir_x > 0)
        rect_fast(dc_px + 2, dc_py, 1, CELL_H, COL_RED);
    else if (dir_x < 0)
        rect_fast(dc_px, dc_py, 1, CELL_H, COL_RED);
    else if (dir_y > 0)
        rect_fast(dc_px, dc_py + 1, CELL_W, 1, COL_RED);
    else
        rect_fast(dc_px, dc_py, CELL_W, 1, COL_RED);
#else
    /* olhos vermelhos voltados para o sentido do movimento */
    if (dir_x > 0) {
        plot(dc_px + 2, dc_py, COL_RED);
        plot(dc_px + 2, dc_py + 3, COL_RED);
    } else if (dir_x < 0) {
        plot(dc_px + 1, dc_py, COL_RED);
        plot(dc_px + 1, dc_py + 3, COL_RED);
    } else if (dir_y > 0) {
        plot(dc_px, dc_py + 2, COL_RED);
        plot(dc_px + 3, dc_py + 2, COL_RED);
    } else {
        plot(dc_px, dc_py + 1, COL_RED);
        plot(dc_px + 3, dc_py + 1, COL_RED);
    }
#endif
}

static void draw_food(void)
{
    cell_xy(food_x, food_y);
#ifdef SNAKE_GR
    rect_fast(dc_px, dc_py + 1, CELL_W, 1, COL_RED);
    plot(dc_px + 1, dc_py, COL_GREEN);  /* folhinha */
#else
    rect_fast(dc_px + 1, dc_py, 2, CELL_H, COL_RED);
    rect_fast(dc_px, dc_py + 1, CELL_W, 2, COL_RED);
    plot(dc_px + 2, dc_py, COL_GREEN);  /* folhinha */
#endif
}

static void draw_bonus(void)
{
    cell_xy(bonus_x, bonus_y);
#ifdef SNAKE_GR
    rect_fast(dc_px, dc_py, CELL_W, CELL_H, COL_RED);
    plot(dc_px + 1, dc_py, COL_YELLOW);
    plot(dc_px + 1, dc_py + 1, COL_YELLOW);
#else
    plot(dc_px + 1, dc_py, COL_RED);
    plot(dc_px + 2, dc_py, COL_RED);
    rect_fast(dc_px, dc_py + 1, CELL_W, 2, COL_RED);
    plot(dc_px + 1, dc_py + 3, COL_RED);
    plot(dc_px + 2, dc_py + 3, COL_RED);
    rect_fast(dc_px + 1, dc_py + 1, 2, 2, COL_YELLOW);
#endif
}

/* ---------------- placar e HUD ---------------- */

static int hud_score, hud_lives, hud_level, hud_force;

static void mirror_score(void)
{
    int a = score / 10, b = hi_score / 10;
    *(volatile unsigned char *)0x0123 =
        (unsigned char)(a > 255 ? 255 : a);
    *(volatile unsigned char *)0x0124 =
        (unsigned char)(b > 255 ? 255 : b);
}

static void hud_num(int x, int value, int digits)
{
    rect_fast(x, HUD_Y, digits << 2, 5, COL_BLUE);
    draw_num(x, HUD_Y, value, digits);
}

static void draw_hud(void)
{
#ifdef SNAKE_GR
    /* HUD de uma linha (64 px de altura): rotulos curtos e o
     * recorde na mesma linha, sem rodape. */
    if (hud_force) {
        rect_fast(0, 0, 128, 8, COL_BLUE);
        {
            static const struct txt labels[] = {
                {2, 1, COL_GREEN, 1, "PTS"},
                {38, 1, COL_GREEN, 1, "NIV"},
                {62, 1, COL_GREEN, 1, "VID"},
                {82, 1, COL_GREEN, 1, "REC"},
                {119, 1, COL_YELLOW, 1, "GR"}
            };
            draw_texts(labels, 5);
        }
        draw_num(94, 1, hi_score, 5);
        hud_score = hud_lives = hud_level = -1;
    }
    if (score != hud_score) {
        hud_score = score;
        hud_num(14, score, 5);
        mirror_score();
    }
    if (level != hud_level) {
        hud_level = level;
        hud_num(50, level > 99 ? 99 : level, 2);
    }
    if (lives != hud_lives) {
        hud_lives = lives;
        hud_num(74, lives, 1);
    }
#else
    if (hud_force) {
        rect_fast(0, 0, 128, 20, COL_BLUE);
        rect_fast(0, 20, 128, 2, COL_GREEN);
        {
            static const struct txt labels[] = {
                {2, 7, COL_GREEN, 1, "PONTOS"},
                {58, 7, COL_GREEN, 1, "NIVEL"},
                {96, 7, COL_GREEN, 1, "VIDAS"}
            };
            draw_texts(labels, 3);
        }
        rect_fast(0, 186, 128, 6, COL_BLUE);
        draw_text(2, 186, "RECORDE", COL_GREEN, 1);
        draw_num(32, 186, hi_score, 5);
        draw_text(78, 186, "M PAUSA", COL_GREEN, 1);
        hud_score = hud_lives = hud_level = -1;
    }
    if (score != hud_score) {
        hud_score = score;
        hud_num(28, score, 5);
        mirror_score();
    }
    if (level != hud_level) {
        hud_level = level;
        hud_num(80, level > 99 ? 99 : level, 2);
    }
    if (lives != hud_lives) {
        hud_lives = lives;
        hud_num(120, lives, 1);
    }
#endif
}

/* ---------------- logica da cobra ---------------- */

static int lg_i, lg_x, lg_y, lg_grow, lg_dead;
static int queue_x[3], queue_y[3], queue_n;

static unsigned int rand16(void)
{
    rng = rng * 25173U + 13849U;
    return rng >> 8;
}

static int on_snake(int cx, int cy)
{
    for (lg_i = 0; lg_i < snake_len; lg_i++)
        if (snake_xs[lg_i] == cx && snake_ys[lg_i] == cy)
            return 1;
    return 0;
}

static void place_food(void)
{
    do {
        food_x = (int)(rand16() % COLS);
        food_y = (int)(rand16() % ROWS);
    } while (on_snake(food_x, food_y) ||
             (bonus_active && food_x == bonus_x &&
              food_y == bonus_y));
    draw_food();
}

static void place_bonus(void)
{
    do {
        bonus_x = (int)(rand16() % COLS);
        bonus_y = (int)(rand16() % ROWS);
    } while (on_snake(bonus_x, bonus_y) ||
             (bonus_x == food_x && bonus_y == food_y));
    bonus_active = 1;
    bonus_timer = 330;              /* ~8 s a 41 fps */
    draw_bonus();
}

static void draw_arena(void)
{
    rect_fast(0, ARENA_Y - 2, 128, ROWS * CELL_H + 4, COL_GREEN);
    rect_fast(ARENA_X, ARENA_Y, COLS * CELL_W, ROWS * CELL_H,
              COL_BLUE);
    /* cantos vermelhos da parede */
    rect_fast(0, ARENA_Y - 2, 6, 2, COL_RED);
    rect_fast(122, ARENA_Y - 2, 6, 2, COL_RED);
    rect_fast(0, ARENA_Y + ROWS * CELL_H, 6, 2, COL_RED);
    rect_fast(122, ARENA_Y + ROWS * CELL_H, 6, 2, COL_RED);
}

static void reset_snake(void)
{
    snake_len = 5;
    dir_x = 1;
    dir_y = 0;
    head_x = START_X;
    head_y = ROWS / 2;
    for (lg_i = 0; lg_i < snake_len; lg_i++) {
        snake_xs[lg_i] = (unsigned char)(head_x - lg_i);
        snake_ys[lg_i] = (unsigned char)head_y;
    }
    queue_n = 0;
    step_timer = 0;
    bonus_active = 0;
    draw_arena();
    for (lg_i = snake_len - 1; lg_i >= 1; lg_i--)
        draw_body(snake_xs[lg_i], snake_ys[lg_i]);
    draw_head();
    place_food();
    hud_force = 1;
    draw_hud();
    hud_force = 0;
}

static int step_interval(void)
{
    lg_i = 8 - level;               /* nivel 1: 7 quadros/passo */
    return lg_i < 3 ? 3 : lg_i;
}

/* enfileira uma curva se nao for inversao nem repeticao */
static void queue_dir(int nx, int ny)
{
    int lx = queue_n ? queue_x[queue_n - 1] : dir_x;
    int ly = queue_n ? queue_y[queue_n - 1] : dir_y;
    if (queue_n >= 3)
        return;
    if ((nx == lx && ny == ly) || (nx == -lx && ny == -ly))
        return;
    queue_x[queue_n] = nx;
    queue_y[queue_n] = ny;
    queue_n++;
}

/* um passo da cobra; devolve 1 se morreu */
static int snake_step(void)
{
    if (queue_n > 0) {
        dir_x = queue_x[0];
        dir_y = queue_y[0];
        queue_x[0] = queue_x[1]; queue_y[0] = queue_y[1];
        queue_x[1] = queue_x[2]; queue_y[1] = queue_y[2];
        queue_n--;
    }
    lg_x = head_x + dir_x;
    lg_y = head_y + dir_y;
    lg_grow = (lg_x == food_x && lg_y == food_y) ||
              (bonus_active && lg_x == bonus_x &&
               lg_y == bonus_y);
    /* parede */
    if (lg_x < 0 || lg_x >= COLS || lg_y < 0 || lg_y >= ROWS)
        return 1;
    /* proprio corpo (a cauda sai neste passo se nao crescer) */
    for (lg_i = 0; lg_i < snake_len - (lg_grow ? 0 : 1); lg_i++)
        if (snake_xs[lg_i] == lg_x && snake_ys[lg_i] == lg_y)
            return 1;

    /* desenho incremental: cauda apaga, cabeca velha vira corpo */
    if (!lg_grow)
        draw_empty(snake_xs[snake_len - 1],
                   snake_ys[snake_len - 1]);
    draw_body(head_x, head_y);
    if (lg_grow && snake_len < MAXLEN)
        snake_len++;
    memmove(snake_xs + 1, snake_xs, snake_len - 1);
    memmove(snake_ys + 1, snake_ys, snake_len - 1);
    head_x = lg_x;
    head_y = lg_y;
    snake_xs[0] = (unsigned char)head_x;
    snake_ys[0] = (unsigned char)head_y;
    draw_head();

    if (head_x == food_x && head_y == food_y) {
        score += 10;
        if (score > 30000)
            score = 30000;
        foods_eaten++;
        sfx_start(1);
        if (foods_eaten % 5 == 0) {
            level++;
            sfx_start(3);
            if (!bonus_active)
                place_bonus();
        }
        place_food();
    } else if (bonus_active && head_x == bonus_x &&
               head_y == bonus_y) {
        score += 50;
        if (score > 30000)
            score = 30000;
        bonus_active = 0;
        sfx_start(4);
    }
    draw_hud();
    return 0;
}

static int pg_input, pg_i;

static void death_animation(void)
{
    sfx_start(2);
    for (pg_i = 0; pg_i < 36; pg_i++) {
        if ((pg_i & 7) == 0) {
            /* cobra pisca vermelho/amarelo */
            for (lg_i = 1; lg_i < snake_len; lg_i++) {
                cell_xy(snake_xs[lg_i], snake_ys[lg_i]);
                rect_fast(dc_px, dc_py, CELL_W, CELL_H,
                          (pg_i & 8) ? COL_RED : COL_YELLOW);
            }
            cell_xy(head_x, head_y);
            rect_fast(dc_px, dc_py, CELL_W, CELL_H,
                      (pg_i & 8) ? COL_YELLOW : COL_RED);
        }
        sfx_tick();
        frame_wait();
        frame_no++;
    }
    sound_off();
}

/* joga ate acabarem as vidas */
static void play_game(void)
{
    paused = 0;
    fire_prev = 1;                  /* ignora o fogo que comecou */
    reset_snake();
    while (lives > 0) {
        pg_input = read_input();
        if ((pg_input & MOVE_FIRE) && !fire_prev) {
            paused = !paused;
            sfx_start(5);
            if (paused)
                draw_text_c(PAUSE_Y, "PAUSA", COL_YELLOW, 2);
            else {
                /* apaga o PAUSA redesenhando as celulas sob ele */
                for (lg_y = PAUSE_CY0; lg_y < PAUSE_CY1; lg_y++)
                    for (lg_x = PAUSE_CX0; lg_x < PAUSE_CX1; lg_x++)
                        draw_empty(lg_x, lg_y);
                for (lg_i = snake_len - 1; lg_i >= 1; lg_i--)
                    if (snake_ys[lg_i] >= PAUSE_CY0 &&
                        snake_ys[lg_i] < PAUSE_CY1)
                        draw_body(snake_xs[lg_i],
                                  snake_ys[lg_i]);
                if (food_y >= PAUSE_CY0 && food_y < PAUSE_CY1)
                    draw_food();
                if (bonus_active && bonus_y >= PAUSE_CY0 &&
                    bonus_y < PAUSE_CY1)
                    draw_bonus();
                draw_head();
            }
        }
        fire_prev = (pg_input & MOVE_FIRE) != 0;
        if (!paused) {
            if (pg_input & MOVE_UP) queue_dir(0, -1);
            if (pg_input & MOVE_DOWN) queue_dir(0, 1);
            if (pg_input & MOVE_LEFT) queue_dir(-1, 0);
            if (pg_input & MOVE_RIGHT) queue_dir(1, 0);
            if (bonus_active && --bonus_timer <= 0) {
                bonus_active = 0;
                draw_empty(bonus_x, bonus_y);
            }
            if (++step_timer >= step_interval()) {
                step_timer = 0;
                lg_dead = snake_step();
                if (lg_dead) {
                    lives--;
                    deaths++;
                    draw_hud();
                    death_animation();
                    if (lives <= 0)
                        return;
                    reset_snake();
                    fire_prev = 1;
                }
            }
        }
        sfx_tick();
        frame_wait();
        frame_no++;
    }
}

/* ---------------- titulo e fim de jogo ---------------- */

static int scr_input, scr_prev;

static void draw_title(void)
{
#ifdef SNAKE_GR
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(3, "SUPER SNAKE", COL_YELLOW, 2);
    draw_text(2, 15, "MC-1000 GR", COL_RED, 1);
    draw_text(76, 15, "RECORDE", COL_GREEN, 1);
    draw_num(104, 15, hi_score, 5);
    /* cobrinha decorativa em S com comida na frente */
    {
        static const unsigned char deco[][2] = {
            {6,6},{7,6},{8,6},{9,6},{10,6},{10,7},{10,8},
            {11,8},{12,8},{13,8},{13,7},{13,6},{14,6},
            {15,6},{16,6},{17,6},{18,6},{19,6},{20,6}
        };
        int i;
        for (i = 0; i < 19; i++)
            draw_body(deco[i][0], deco[i][1]);
        head_x = 21; head_y = 6; dir_x = 1; dir_y = 0;
        draw_head();
        food_x = 24; food_y = 6;
        draw_food();
    }
    {
        static const struct txt lines[] = {
            {255, 29, COL_YELLOW, 1, "COMA E CRESCE"},
            {255, 36, COL_GREEN, 1, "Q A O P DIRECOES"},
            {255, 43, COL_GREEN, 1, "M TECLADO FOGO JOYSTICK"}
        };
        draw_texts(lines, 3);
    }
#else
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(10, "SUPER", COL_YELLOW, 3);
    draw_text_c(28, "SNAKE", COL_GREEN, 3);
    draw_text_c(48, "MC-1000", COL_RED, 1);
    /* cobrinha decorativa em S com comida na frente */
    {
        static const unsigned char deco[][2] = {
            {6,16},{7,16},{8,16},{9,16},{10,16},{10,17},{10,18},
            {11,18},{12,18},{13,18},{13,17},{13,16},{14,16},
            {15,16},{16,16},{17,16},{18,16},{19,16},{20,16}
        };
        int i;
        for (i = 0; i < 19; i++)
            draw_body(deco[i][0], deco[i][1]);
        head_x = 21; head_y = 16; dir_x = 1; dir_y = 0;
        draw_head();
        food_x = 24; food_y = 16;
        draw_food();
    }
    {
        static const struct txt lines[] = {
            {255, 148, COL_YELLOW, 1, "COMA E CRESCE"},
            {255, 158, COL_GREEN, 1, "Q A O P DIRECOES"},
            {255, 168, COL_GREEN, 1, "M TECLADO FOGO JOYSTICK"}
        };
        draw_texts(lines, 3);
    }
    draw_text(34, 182, "RECORDE", COL_GREEN, 1);
    draw_num(66, 182, hi_score, 5);
#endif
}

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    draw_title();
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy &&
                                    !input_fire_key;
            rng ^= ticks | 1U;      /* semente pelo tempo no titulo */
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 31) == 0) { /* prompt piscando */
            rect_fast(24, PROMPT_Y - 1, 80, 7, COL_BLUE);
            if (frame_no & 32)
                draw_text_c(PROMPT_Y, "APERTE M OU FOGO",
                            COL_YELLOW, 1);
        }
        frame_wait();
        frame_no++;
    }
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef SNAKE_GR
    rect_fast(14, 8, 100, 48, COL_GREEN);
    rect_fast(16, 10, 96, 44, COL_BLUE);
    {
        static const struct txt lines[] = {
            {255, 13, COL_YELLOW, 2, "FIM DE JOGO"},
            {30, 27, COL_GREEN, 1, "PONTOS"},
            {30, 35, COL_GREEN, 1, "RECORDE"},
            {255, 45, COL_GREEN, 1, "FOGO VOLTA"}
        };
        draw_texts(lines, 4);
    }
    draw_num(58, 27, score, 5);
    draw_num(58, 35, hi_score, 5);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    {
        static const struct txt lines[] = {
            {255, 68, COL_YELLOW, 2, "FIM DE JOGO"},
            {30, 94, COL_GREEN, 1, "PONTOS"},
            {30, 104, COL_GREEN, 1, "RECORDE"},
            {255, 124, COL_GREEN, 1, "FOGO VOLTA"}
        };
        draw_texts(lines, 4);
    }
    draw_num(58, 94, score, 5);
    draw_num(58, 104, hi_score, 5);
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
#define MC_SCOREA  ((volatile unsigned char *)0x0123)
#define MC_SCOREB  ((volatile unsigned char *)0x0124)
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
    rng = 0xACE1U;
    __asm__("\tdi\n");
    gaming_mode_init();
    z80_outp(0x80, VIDEO_PORT);     /* MC6847 GR/CG6, CSS=0 */
    ay_init();
    *(unsigned char *)0x0038 = 0xC3;
    *(unsigned int *)0x0039 = (unsigned int)tick_isr;
    ticks = 0;
    next_frame = 0;
    __asm__("\tei\n");
    for (;;) {
        title_screen();
        score = 0;
        lives = 3;
        level = 1;
        foods_eaten = 0;
        deaths = 0;
        play_game();
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
