/*
 * VZ INVADERS MC-1000 - conversao para o CCE MC-1000
 * ---------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo, segunda
 * sequencia. Base declarada: o titulo "VZ Invaders" do
 * catalogo de software do Dick Smith Electronics VZ-200 e
 * as regras genericas do genero invasores espaciais
 * (formacao de alienigenas que marcha de lado a lado e
 * desce a cada virada, acelerando conforme e dizimada;
 * canhao na base com um tiro por vez; bombas alienigenas;
 * escudos que se erodem com os tiros; nave misteriosa de
 * bonus cruzando o topo; fim se a formacao alcancar a
 * base). Codigo, desenhos e sons sao originais, escritos
 * do zero em C (z88dk, alvo +mc1000); nenhum codigo ou
 * grafico do programa do VZ-200 foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM,
 *    formacao de 8x5 alienigenas.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: formacao de 8x4 com sprites
 *    achatados, escudos e velocidades verticais reescalados.
 *    Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander, testados
 * no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847 CG6/GR, 4 cores, VRAM direta em 0x8000,
 *    porta 0x80 = 0x98 (CG6) ou 0x88 (GR), CSS=0:
 *    0=verde (alienigenas, escudos, solo), 1=amarelo
 *    (canhao, tiro, HUD), 2=azul (ceu/fundo), 3=vermelho
 *    (fileira de cima, bombas, alertas). O CSS=1 nao tem
 *    azul de verdade para o fundo.
 *  - Desenho incremental: fundo, escudos e HUD desenhados
 *    uma vez por fase; formacao so e redesenhada no passo
 *    da marcha, canhao/tiro/bombas/nave misteriosa apagam
 *    so o proprio retangulo e so quando se movem.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (esquerda=Y,
 *    direita=1, fogo=9; sobe=I e desce=Q nao sao usados).
 *    Quem comeca escolhe o modo: fogo = joystick;
 *    M/espaco = teclado (O/P movem, M/espaco atira).
 *    Nao misturar os dois no meio da partida.
 *
 * Regras (um jogador):
 *  - A formacao marcha de lado a lado e desce a cada
 *    virada; o passo acelera conforme os alienigenas morrem
 *    e a cada fase. Se alcancar a linha do canhao, fim de
 *    jogo; ao passar pelos escudos, apaga-os.
 *  - Um tiro do canhao por vez. Fileiras valem 30 (topo),
 *    20 e 10 pontos. Os alienigenas soltam bombas da
 *    fileira mais baixa de cada coluna; ser atingido custa
 *    um canhao (3 iniciais, extra a cada 5000 pontos).
 *  - Quatro escudos de blocos erodiveis protegem o canhao:
 *    tiro e bomba apagam o bloco atingido.
 *  - De tempos em tempos uma nave misteriosa cruza o topo:
 *    50, 100 ou 150 pontos de bonus.
 *  - Limpar a formacao avanca a fase: formacao comeca mais
 *    baixa, marcha e bombas mais rapidas.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* alienigenas, escudos, solo */
#define COL_YELLOW  1           /* canhao, tiro, HUD */
#define COL_BLUE    2           /* ceu/fundo */
#define COL_RED     3           /* topo, bombas, alertas */

#define COLS        8
#define COL_DX      13
#define ALIEN_W     10
#define MAX_BOMBS   4
#define SHIELDS     4
#define SHIELD_COLS 5
#define SHIELD_ROWS 3
#define SHIELD_BW   4           /* largura do bloco do escudo */
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       12
#define VIDEO_VAL   0x88
#define ROWS        4
#define ROW_DY      6
#define ALIEN_H     5
#define FORM_TOP    16
#define MYSTERY_Y   12
#define SHIELD_Y    44
#define SHIELD_BH   2
#define PLAYER_Y    53
#define PLAYER_H    6
#define GROUND_Y    60
#define BULLET_SPEED 4
#define BOMB_SPEED  2
#define DESCEND     2
#define BANNER_Y    24
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       14
#define VIDEO_VAL   0x98
#define ROWS        5
#define ROW_DY      13
#define ALIEN_H     7
#define FORM_TOP    26
#define MYSTERY_Y   16
#define SHIELD_Y    152
#define SHIELD_BH   3
#define PLAYER_Y    174
#define PLAYER_H    8
#define GROUND_Y    184
#define BULLET_SPEED 6
#define BOMB_SPEED  3
#define DESCEND     6
#define BANNER_Y    92
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int player_x;
int score;
int lives;
int level_no;
int aliens_alive;
int aliens_killed;              /* acumulado da partida */
int shots_fired;
int player_hits;
int bombs_spawned;              /* acumulado da partida */
int formation_x, formation_y;
int formation_steps;
int bullet_active, bullet_x, bullet_y;
int bomb_active[MAX_BOMBS], bomb_x[MAX_BOMBS], bomb_y[MAX_BOMBS];
int alien_mask[5];              /* bits por fileira (colunas) */
int shield_x[SHIELDS];
int shield_mask[SHIELDS];       /* 15 bits: 5x3 blocos */
int shields_destroyed;          /* blocos erodidos */
int mystery_active, mystery_x;
int game_over;                  /* 1 quando a partida acabou */
int level_clears;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int formation_dir;
static int formation_timer;
static int formation_frame;
static int bomb_timer;
static int mystery_timer;
static int mystery_dir;
static int shields_wiped;
static int prev_input;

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
 * Canal A: efeitos. Canal B: zumbido da nave misteriosa.
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura
 * da matriz reescreve o mesmo valor, som e entrada nao
 * brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 acerto 3 explosao 4 bonus 5 marcha */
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
        return;                     /* marcha nao interrompe */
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
        } else {                    /* marcha: tum alternado */
            sfx_period = march_phase ? 650 : 880; sfx_vol = 9;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 3 && sfx_frames > 0)
        ay_noise(7, 13);
    else
        ay_noise(16, 0);
    if (mystery_active)             /* zumbido da nave bonus */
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
 * Alienigena 10x7 (CG6) / 10x5 (GR): cabeca, corpo, olhos
 * vazados no fundo e pernas que alternam a cada passo da
 * marcha. Canhao 12 de largura. Nave misteriosa 14. */
static int da_x, da_y;
static unsigned char da_c;

static unsigned char row_color(int row)
{
    return row == 0 ? COL_RED : (row == 1 ? COL_YELLOW : COL_GREEN);
}

static void draw_alien(int x, int y, int row, int frame)
{
    da_x = x; da_y = y; da_c = row_color(row);
#ifdef GR_MODE
    rect_fast(da_x + 1, da_y, 8, 3, da_c);
    plot(da_x + 1, da_y, COL_BLUE);             /* cantos */
    plot(da_x + 8, da_y, COL_BLUE);
    rect_fast(da_x + 3, da_y + 1, 4, 1, COL_BLUE);  /* visor */
    if (frame) {
        rect_fast(da_x + 1, da_y + 3, 2, 2, da_c);
        rect_fast(da_x + 7, da_y + 3, 2, 2, da_c);
    } else {
        rect_fast(da_x + 2, da_y + 3, 2, 2, da_c);
        rect_fast(da_x + 6, da_y + 3, 2, 2, da_c);
    }
#else
    plot(da_x + 1, da_y, da_c);                 /* antenas */
    plot(da_x + 8, da_y, da_c);
    rect_fast(da_x + 1, da_y + 1, 8, 4, da_c);
    plot(da_x + 1, da_y + 1, COL_BLUE);         /* cantos */
    plot(da_x + 8, da_y + 1, COL_BLUE);
    rect_fast(da_x + 3, da_y + 2, 4, 1, COL_BLUE);  /* visor */
    if (frame) {
        rect_fast(da_x + 1, da_y + 5, 2, 2, da_c);
        rect_fast(da_x + 7, da_y + 5, 2, 2, da_c);
    } else {
        rect_fast(da_x + 2, da_y + 5, 2, 2, da_c);
        rect_fast(da_x + 6, da_y + 5, 2, 2, da_c);
    }
#endif
}

static void erase_alien(int x, int y)
{
    rect_fast(x, y, ALIEN_W, ALIEN_H, COL_BLUE);
}

static void draw_player(int x)
{
#ifdef GR_MODE
    rect_fast(x + 5, PLAYER_Y, 2, 2, COL_YELLOW);       /* cano */
    rect_fast(x + 3, PLAYER_Y + 2, 6, 2, COL_YELLOW);
    rect_fast(x, PLAYER_Y + 4, 12, 2, COL_YELLOW);      /* base */
#else
    rect_fast(x + 5, PLAYER_Y, 2, 3, COL_YELLOW);       /* cano */
    rect_fast(x + 3, PLAYER_Y + 3, 6, 2, COL_YELLOW);
    rect_fast(x, PLAYER_Y + 5, 12, 3, COL_YELLOW);      /* base */
    plot(x + 1, PLAYER_Y + 6, COL_BLUE);
    plot(x + 10, PLAYER_Y + 6, COL_BLUE);
#endif
}

static void erase_player(int x)
{
    rect_fast(x, PLAYER_Y, 12, PLAYER_H, COL_BLUE);
}

static void draw_mystery(int x)
{
    rect_fast(x + 4, MYSTERY_Y, 6, 1, COL_RED);
    rect_fast(x + 1, MYSTERY_Y + 1, 12, 2, COL_RED);
    rect_fast(x, MYSTERY_Y + 3, 14, 1, COL_YELLOW);
#ifdef GR_MODE
    plot(x + 6, MYSTERY_Y + 1, COL_BLUE);
#else
    rect_fast(x + 3, MYSTERY_Y + 4, 8, 1, COL_RED);
    plot(x + 4, MYSTERY_Y + 1, COL_BLUE);
    plot(x + 9, MYSTERY_Y + 1, COL_BLUE);
#endif
}

static void erase_mystery(int x)
{
#ifdef GR_MODE
    rect_fast(x, MYSTERY_Y, 14, 4, COL_BLUE);
#else
    rect_fast(x, MYSTERY_Y, 14, 5, COL_BLUE);
#endif
}

/* ---------------- escudos erodiveis ----------------
 * Quatro escudos de 5x3 blocos (bloco 4x3 na CG6, 4x2 na
 * GR), forma inicial com topo arredondado e entalhe embaixo.
 * Tiro ou bomba apaga o bloco atingido. */
static int sh_i, sh_r, sh_c;

static void draw_shield(int i)
{
    for (sh_r = 0; sh_r < SHIELD_ROWS; sh_r++)
        for (sh_c = 0; sh_c < SHIELD_COLS; sh_c++)
            if (shield_mask[i] & (1 << (sh_r * SHIELD_COLS + sh_c)))
                rect_fast(shield_x[i] + sh_c * SHIELD_BW,
                          SHIELD_Y + sh_r * SHIELD_BH,
                          SHIELD_BW, SHIELD_BH, COL_GREEN);
}

static void init_shields(void)
{
    static const int xs[SHIELDS] = { 10, 40, 70, 100 };
    /* fileiras: .XXX. / XXXXX / XX.XX */
    static const int shape = 0x0E | (0x1F << 5) | (0x1B << 10);
    for (sh_i = 0; sh_i < SHIELDS; sh_i++) {
        shield_x[sh_i] = xs[sh_i];
        shield_mask[sh_i] = shape;
    }
    shields_wiped = 0;
}

/* ponto (x,y) bateu em bloco de escudo? erode e devolve 1 */
static int shield_hit(int x, int y)
{
    if (y < SHIELD_Y || y >= SHIELD_Y + SHIELD_ROWS * SHIELD_BH)
        return 0;
    for (sh_i = 0; sh_i < SHIELDS; sh_i++) {
        if (x < shield_x[sh_i] ||
            x >= shield_x[sh_i] + SHIELD_COLS * SHIELD_BW)
            continue;
        sh_c = (x - shield_x[sh_i]) / SHIELD_BW;
        sh_r = (y - SHIELD_Y) / SHIELD_BH;
        if (shield_mask[sh_i] & (1 << (sh_r * SHIELD_COLS + sh_c))) {
            shield_mask[sh_i] &=
                ~(1 << (sh_r * SHIELD_COLS + sh_c));
            rect_fast(shield_x[sh_i] + sh_c * SHIELD_BW,
                      SHIELD_Y + sh_r * SHIELD_BH,
                      SHIELD_BW, SHIELD_BH, COL_BLUE);
            shields_destroyed++;
            return 1;
        }
        return 0;
    }
    return 0;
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
    draw_text(54, 2, "FASE", COL_YELLOW, 1);
    draw_text(86, 2, "VIDAS", COL_YELLOW, 1);
#else
    draw_text(2, 3, "PONTOS", COL_YELLOW, 1);
    draw_text(54, 3, "FASE", COL_YELLOW, 1);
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

/* ---------------- formacao ---------------- */
static int fm_r, fm_c;

static void draw_formation(void)
{
    for (fm_r = 0; fm_r < ROWS; fm_r++)
        for (fm_c = 0; fm_c < COLS; fm_c++)
            if (alien_mask[fm_r] & (1 << fm_c))
                draw_alien(formation_x + fm_c * COL_DX,
                           formation_y + fm_r * ROW_DY,
                           fm_r, formation_frame);
}

static int formation_bottom(void)
{
    for (fm_r = ROWS - 1; fm_r >= 0; fm_r--)
        if (alien_mask[fm_r])
            return formation_y + fm_r * ROW_DY + ALIEN_H;
    return formation_y;
}

/* apaga a caixa da formacao de uma vez (tiro/bomba dentro
 * dela sao redesenhados no quadro seguinte); apagar sprite
 * a sprite custava quadros a cada passo da marcha */
static void erase_formation(void)
{
    rect_fast(formation_x, formation_y,
              (COLS - 1) * COL_DX + ALIEN_W,
              formation_bottom() - formation_y, COL_BLUE);
}

static int step_interval(void)
{
    int iv = 9 - (level_no - 1) -
             (ROWS * COLS - aliens_alive) / 10;
    return iv < 2 ? 2 : iv;
}

/* um passo da marcha; devolve 1 se alcancou a base */
static int formation_step(void)
{
    int min_c = COLS, max_c = -1;
    for (fm_r = 0; fm_r < ROWS; fm_r++)
        for (fm_c = 0; fm_c < COLS; fm_c++)
            if (alien_mask[fm_r] & (1 << fm_c)) {
                if (fm_c < min_c) min_c = fm_c;
                if (fm_c > max_c) max_c = fm_c;
            }
    if (max_c < 0)
        return 0;
    erase_formation();
    if ((formation_dir > 0 &&
         formation_x + max_c * COL_DX + ALIEN_W + 2 > 126) ||
        (formation_dir < 0 &&
         formation_x + min_c * COL_DX - 2 < 2)) {
        formation_dir = -formation_dir;
        formation_y += DESCEND;
    } else {
        formation_x += formation_dir * 2;
    }
    formation_frame ^= 1;
    formation_steps++;
    march_phase ^= 1;
    sfx_start(5);
    draw_formation();
    if (!shields_wiped && formation_bottom() >= SHIELD_Y) {
        shields_wiped = 1;          /* passa por cima dos escudos */
        for (fm_r = 0; fm_r < SHIELDS; fm_r++)
            shield_mask[fm_r] = 0;
        rect_fast(0, SHIELD_Y, 128, SHIELD_ROWS * SHIELD_BH,
                  COL_BLUE);
        draw_formation();           /* alienigenas por cima */
    }
    return formation_bottom() >= PLAYER_Y - 2;
}

/* ---------------- tiros e bombas ---------------- */
static int bt_i, bt_r, bt_c, bt_x, bt_y;

static void erase_bullet(void)
{
    if (bullet_active)
        rect_fast(bullet_x, bullet_y, 2, 5, COL_BLUE);
}

static void draw_bullet(void)
{
    rect_fast(bullet_x, bullet_y, 2, 5, COL_YELLOW);
}

static void erase_bomb(int i)
{
    if (bomb_active[i])
        rect_fast(bomb_x[i], bomb_y[i], 2, 4, COL_BLUE);
}

static void draw_bomb(int i)
{
    int wig = ((frame_no + i) & 2) ? 1 : 0;
    rect_fast(bomb_x[i] + wig, bomb_y[i], 1, 4, COL_RED);
    plot(bomb_x[i] + 1 - wig, bomb_y[i] + 1, COL_RED);
    plot(bomb_x[i] + 1 - wig, bomb_y[i] + 3, COL_RED);
}

static void clear_projectiles(void)
{
    erase_bullet();
    bullet_active = 0;
    for (bt_i = 0; bt_i < MAX_BOMBS; bt_i++) {
        erase_bomb(bt_i);
        bomb_active[bt_i] = 0;
    }
    if (mystery_active) {
        erase_mystery(mystery_x);
        mystery_active = 0;
    }
}

static int row_points(int row)
{
    return row == 0 ? 30 : (row == 1 ? 20 : 10);
}

/* move o tiro; devolve 1 se limpou a formacao */
static int update_bullet(void)
{
    static const int bonus[4] = { 50, 100, 150, 100 };
    if (!bullet_active)
        return 0;
    erase_bullet();
    bullet_y -= BULLET_SPEED;
    if (bullet_y < HUD_H) {
        bullet_active = 0;
        return 0;
    }
    bt_x = bullet_x + 1;
    /* nave misteriosa */
    if (mystery_active && bt_x >= mystery_x &&
        bt_x < mystery_x + 14 && bullet_y < MYSTERY_Y + 5 &&
        bullet_y + 5 > MYSTERY_Y) {
        erase_mystery(mystery_x);
        mystery_active = 0;
        mystery_timer = 700 + rnd(300);
        bullet_active = 0;
        add_score(bonus[rnd(4)]);
        sfx_start(4);
        return 0;
    }
    /* alienigenas */
    for (bt_r = 0; bt_r < ROWS; bt_r++) {
        bt_y = formation_y + bt_r * ROW_DY;
        if (bullet_y + 5 <= bt_y || bullet_y >= bt_y + ALIEN_H)
            continue;
        for (bt_c = 0; bt_c < COLS; bt_c++) {
            if (!(alien_mask[bt_r] & (1 << bt_c)))
                continue;
            bt_x = formation_x + bt_c * COL_DX;
            if (bullet_x + 1 >= bt_x &&
                bullet_x + 1 < bt_x + ALIEN_W) {
                alien_mask[bt_r] &= ~(1 << bt_c);
                aliens_alive--;
                aliens_killed++;
                erase_alien(bt_x, bt_y);
                bullet_active = 0;
                add_score(row_points(bt_r));
                sfx_start(2);
                return aliens_alive <= 0;
            }
        }
    }
    /* escudo (ponta do tiro) */
    if (shield_hit(bullet_x + 1, bullet_y)) {
        bullet_active = 0;
        return 0;
    }
    draw_bullet();
    return 0;
}

static void spawn_bomb(void)
{
    int col, row, slot, tries;
    int active = 0;
    /* NAO escrever 2 + (level_no > 2) + (level_no > 4): o
       sccz80 miscompila a soma de comparacoes (o primeiro
       operando vira lixo ~0x8000 e nenhuma bomba e lancada).
       Atribuicoes condicionais separadas sao imunes. */
    int max_bombs = 2;
    if (level_no > 2) max_bombs++;
    if (level_no > 4) max_bombs++;
    for (bt_i = 0; bt_i < MAX_BOMBS; bt_i++)
        if (bomb_active[bt_i]) active++;
    if (active >= max_bombs)
        return;
    for (tries = 0; tries < 8; tries++) {
        col = rnd(COLS);
        row = -1;
        for (bt_r = ROWS - 1; bt_r >= 0; bt_r--)
            if (alien_mask[bt_r] & (1 << col)) {
                row = bt_r;
                break;
            }
        if (row < 0)
            continue;
        for (slot = 0; slot < MAX_BOMBS; slot++)
            if (!bomb_active[slot]) {
                bomb_active[slot] = 1;
                bombs_spawned++;
                bomb_x[slot] = formation_x + col * COL_DX + 4;
                bomb_y[slot] = formation_y + row * ROW_DY + ALIEN_H;
                draw_bomb(slot);
                return;
            }
        return;
    }
}

/* move as bombas; devolve 1 se acertou o canhao */
static int update_bombs(void)
{
    for (bt_i = 0; bt_i < MAX_BOMBS; bt_i++) {
        if (!bomb_active[bt_i])
            continue;
        erase_bomb(bt_i);
        bomb_y[bt_i] += BOMB_SPEED;
        if (bomb_y[bt_i] + 4 >= GROUND_Y) {
            bomb_active[bt_i] = 0;
            rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
            continue;
        }
        if (shield_hit(bomb_x[bt_i] + 1, bomb_y[bt_i] + 3)) {
            bomb_active[bt_i] = 0;
            continue;
        }
        if (bomb_y[bt_i] + 4 > PLAYER_Y &&
            bomb_y[bt_i] < PLAYER_Y + PLAYER_H &&
            bomb_x[bt_i] + 1 >= player_x &&
            bomb_x[bt_i] + 1 < player_x + 12) {
            bomb_active[bt_i] = 0;
            return 1;
        }
        draw_bomb(bt_i);
    }
    return 0;
}

/* ---------------- cena e fases ---------------- */
static int sc_i;

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
    for (sc_i = 0; sc_i < SHIELDS; sc_i++)
        draw_shield(sc_i);
    draw_formation();
    draw_player(player_x);
}

static void init_level(void)
{
    int drop = level_no - 1;
    if (drop > 3) drop = 3;
    for (sc_i = 0; sc_i < 5; sc_i++)
        alien_mask[sc_i] = sc_i < ROWS ? 0xFF : 0;
    aliens_alive = ROWS * COLS;
    formation_x = 13;
    formation_y = FORM_TOP + drop * DESCEND;
    formation_dir = 1;
    formation_frame = 0;
    formation_timer = step_interval();
    bomb_timer = 40;
    mystery_active = 0;
    mystery_timer = 500;
    bullet_active = 0;
    for (sc_i = 0; sc_i < MAX_BOMBS; sc_i++)
        bomb_active[sc_i] = 0;
    init_shields();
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

/* devolve 1 se limpou a fase, 0 se a partida acabou */
static int play_level(void)
{
    int input, dt, step, new_x;
    init_level();
    prev_input = 0xFFFF;
    for (;;) {
        dt = frame_wait();
        frame_no++;
        input = read_input();
        for (step = 0; step < dt; step++) {
            /* canhao */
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
            if ((input & MOVE_FIRE) && !(prev_input & MOVE_FIRE) &&
                !bullet_active) {
                bullet_active = 1;
                bullet_x = player_x + 5;
                bullet_y = PLAYER_Y - 6;
                shots_fired++;
                draw_bullet();
                sfx_start(1);
            }
            prev_input = input;

            if (update_bullet()) {          /* formacao limpa */
                level_clears++;
                clear_projectiles();
                rect_fast(24, BANNER_Y, 80, 20, COL_GREEN);
                rect_fast(26, BANNER_Y + 2, 76, 16, COL_BLUE);
                draw_text_c(BANNER_Y + 4, "FASE LIMPA!", COL_YELLOW, 1);
                draw_text(44, BANNER_Y + 11, "FASE", COL_GREEN, 1);
                draw_num(64, BANNER_Y + 11, level_no + 1, 2,
                         COL_YELLOW);
                sfx_start(4);
                draw_hud();
                wait_frames(44);
                sound_off();
                return 1;
            }
            if (update_bombs()) {           /* canhao atingido */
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
                    return 0;
                }
                rect_fast(player_x - 3, PLAYER_Y - 3, 18,
                          PLAYER_H + 3, COL_BLUE);
                rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
                player_x = 58;
                draw_player(player_x);
                prev_input = 0xFFFF;
                break;
            }
            /* bombas alienigenas */
            if (--bomb_timer <= 0) {
                int iv = 34 - level_no * 2 -
                         (ROWS * COLS - aliens_alive) / 6;
                bomb_timer = iv < 12 ? 12 : iv;
                spawn_bomb();
            }
            /* nave misteriosa */
            if (mystery_active) {
                erase_mystery(mystery_x);
                mystery_x += mystery_dir * 2;
                if (mystery_x < -14 || mystery_x > 128) {
                    mystery_active = 0;
                    mystery_timer = 700 + rnd(300);
                } else {
                    draw_mystery(mystery_x);
                }
            } else if (--mystery_timer <= 0) {
                mystery_active = 1;
                mystery_dir = rnd(2) ? 1 : -1;
                mystery_x = mystery_dir > 0 ? -14 : 128;
            }
            /* marcha da formacao */
            if (--formation_timer <= 0) {
                formation_timer = step_interval();
                if (formation_step()) {     /* alcancou a base */
                    game_over = 1;
                    clear_projectiles();
                    explosion(player_x, PLAYER_Y, 12, PLAYER_H);
                    sfx_start(3);
                    wait_frames(40);
                    sound_off();
                    return 0;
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
    for (scr_i = 0; scr_i < 5; scr_i++)
        alien_mask[scr_i] = scr_i < ROWS ? 0xFF : 0;
    aliens_alive = ROWS * COLS;
    formation_x = 13;
    formation_frame = 0;
    init_shields();
    player_x = 58;
    bullet_active = 0;
    mystery_active = 0;
#ifdef GR_MODE
    formation_y = 20;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(1, "VZ INVADERS", COL_YELLOW, 2);
    rect_fast(0, 12, 128, 1, COL_GREEN);
    draw_text_c(14, "30 20 10 PONTOS", COL_GREEN, 1);
    draw_formation();
    draw_text_c(46, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_player(player_x);
    rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
#else
    formation_y = 86;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(8, "VZ", COL_YELLOW, 3);
    draw_text_c(26, "INVADERS", COL_RED, 3);
    rect_fast(0, 44, 128, 1, COL_GREEN);
    draw_text_c(50, "A FORMACAO DESCE!", COL_YELLOW, 1);
    draw_text_c(58, "FILEIRAS 30 20 10 PONTOS", COL_GREEN, 1);
    draw_text_c(66, "NAVE MISTERIOSA ATE 150", COL_GREEN, 1);
    draw_text_c(74, "O P MOVEM - M ATIRA", COL_YELLOW, 1);
    draw_formation();
    for (scr_i = 0; scr_i < SHIELDS; scr_i++)
        draw_shield(scr_i);
    draw_player(player_x);
    rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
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
        if ((frame_no & 15) == 0) {     /* formacao marchando */
            erase_formation();
            formation_frame ^= 1;
            formation_x = 13 + ((frame_no >> 4) & 1) * 2;
            draw_formation();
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
    draw_text(30, 38, "FASE", COL_GREEN, 1);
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
    draw_text(30, 114, "FASE", COL_GREEN, 1);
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
        aliens_killed = 0;
        shots_fired = 0;
        player_hits = 0;
        bombs_spawned = 0;
        shields_destroyed = 0;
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
