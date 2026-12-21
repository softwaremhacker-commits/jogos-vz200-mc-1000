/*
 * ALIEN RAIN MC-1000 - conversao para o CCE MC-1000
 * --------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Alien Rain" do catalogo de software
 * do Dick Smith Electronics VZ-200 e as regras genericas do
 * genero defesa da base/cidade (discos voadores cruzam o
 * topo soltando bombas e alienigenas que descem sobre a
 * cidade; um canhao movel no solo atira para cima para
 * interceptar bombas, derrubar discos e alienigenas e
 * proteger os predios). Codigo, desenhos e sons sao
 * originais, escritos do zero em C (z88dk, alvo +mc1000);
 * nenhum codigo ou grafico do programa do VZ-200 foi
 * copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: predios, sprites e velocidades
 *    verticais reescalados. Regras, controles e sons
 *    identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / VZ
 * Invaders, testados no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847 CG6/GR, 4 cores, VRAM direta em 0x8000,
 *    porta 0x80 = 0x98 (CG6) ou 0x88 (GR), CSS=0:
 *    0=verde (predios, alienigenas, solo), 1=amarelo
 *    (canhao, tiros, janelas, HUD), 2=azul (ceu/fundo),
 *    3=vermelho (discos, bombas, paraquedas, alertas).
 *    O CSS=1 nao tem azul de verdade para o fundo.
 *  - Desenho incremental: ceu, cidade e HUD desenhados uma
 *    vez por fase; canhao, tiros, bombas, discos e
 *    alienigenas apagam so o proprio retangulo e so quando
 *    se movem (repondo o predio atras, quando e o caso).
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (esquerda=Y,
 *    direita=1, fogo=9; sobe=I e desce=Q nao sao usados).
 *    Quem comeca escolhe o modo: fogo = joystick;
 *    M/espaco = teclado (O/P movem, M/espaco atira).
 *    Nao misturar os dois no meio da partida.
 *
 * Regras (um jogador):
 *  - Discos voadores cruzam o topo em pistas de alturas
 *    diferentes, soltando bombas sobre a cidade e largando
 *    alienigenas de paraquedas (a "chuva"). Disco vale 50
 *    pontos (100 na pista mais alta), alienigena 30 e
 *    interceptar uma bomba no ar, 10.
 *  - O canhao no solo move-se para os lados e atira para
 *    cima, ate 3 tiros em voo. O tiro passa na frente dos
 *    predios (o canhao defende a cidade por diante dela).
 *  - Seis predios protegem... e precisam de protecao:
 *    bomba que acerta um predio destroi um andar dele;
 *    alienigena que pousa num predio destroi dois. Se
 *    todos os predios cairem, a cidade acabou: fim de jogo.
 *  - Bomba no canhao custa uma vida (3 iniciais, extra a
 *    cada 5000 pontos). Derrubar a cota de discos e
 *    alienigenas da fase limpa a fase: cada predio recupera
 *    um andar (ate o teto original) e a proxima fase vem
 *    com mais discos, bombas mais frequentes e descidas
 *    mais rapidas.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* predios, alienigenas, solo */
#define COL_YELLOW  1           /* canhao, tiros, janelas, HUD */
#define COL_BLUE    2           /* ceu/fundo */
#define COL_RED     3           /* discos, bombas, alertas */

#define MAX_BULLETS 3
#define MAX_BOMBS   6
#define MAX_SAUCERS 3
#define MAX_PODS    4
#define BUILDINGS   6
#define BUILD_W     16
#define SAUCER_W    16
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       12
#define VIDEO_VAL   0x88
#define PLAYER_Y    53
#define PLAYER_H    6
#define GROUND_Y    60
#define SEG_H       4           /* altura de um andar */
#define SAUCER_H    5
#define POD_H       8
#define BOMB_H      5
#define BULLET_SPEED 4
#define BOMB_SPEED  1
#define BANNER_Y    24
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       14
#define VIDEO_VAL   0x98
#define PLAYER_Y    174
#define PLAYER_H    8
#define GROUND_Y    184
#define SEG_H       7           /* altura de um andar */
#define SAUCER_H    7
#define POD_H       10
#define BOMB_H      6
#define BULLET_SPEED 7
#define BOMB_SPEED  3
#define BANNER_Y    84
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int player_x;
int score;
int lives;
int level_no;
int level_quota;                /* discos+alienigenas da fase */
int targets_killed;             /* derrubados nesta fase */
int saucers_killed;
int pods_killed;
int bombs_intercepted;
int city_damage;                /* andares destruidos (acumulado) */
int buildings_down;             /* predios totalmente caidos */
int shots_fired;
int player_hits;
int bullet_active[MAX_BULLETS], bullet_x[MAX_BULLETS],
    bullet_y[MAX_BULLETS];
int bomb_active[MAX_BOMBS], bomb_x[MAX_BOMBS], bomb_y[MAX_BOMBS];
int saucer_active[MAX_SAUCERS], saucer_x[MAX_SAUCERS],
    saucer_y[MAX_SAUCERS];
int pod_active[MAX_PODS], pod_x[MAX_PODS], pod_y[MAX_PODS];
int building_x[BUILDINGS];
int building_hp[BUILDINGS];     /* andares de pe */
int building_max[BUILDINGS];
int game_over;                  /* 1 quando a partida acabou */
int level_clears;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int prev_input;
static int hum_active;          /* zumbido dos discos (canal B) */
static int saucer_dir[MAX_SAUCERS];
static int saucer_drop[MAX_SAUCERS];    /* timer de soltar bomba */
static int pod_sway[MAX_PODS];
static int spawn_timer;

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
 * Canal A: efeitos. Canal B: zumbido dos discos.
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura
 * da matriz reescreve o mesmo valor, som e entrada nao
 * brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 acerto 3 explosao 4 bonus 5 alarme */
static int alarm_phase;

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
        return;                     /* alarme nao interrompe */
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
        } else {                    /* alarme: bip alternado */
            sfx_period = alarm_phase ? 650 : 880; sfx_vol = 9;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 3 && sfx_frames > 0)
        ay_noise(7, 13);
    else
        ay_noise(16, 0);
    if (hum_active)             /* zumbido dos discos */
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
 * Disco voador 16 de largura (cupula vermelha, corpo
 * amarelo, luzes verdes), alienigena de paraquedas
 * (velame vermelho, cabeca verde), bomba vermelha com
 * ponta amarela e canhao 12 de largura. */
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

static void draw_saucer(int x, int y)
{
    rect_fast(x + 5, y, 6, 1, COL_RED);                 /* cupula */
    rect_fast(x + 2, y + 1, 12, 2, COL_RED);
    rect_fast(x, y + 3, 16, 1, COL_YELLOW);             /* disco */
#ifdef GR_MODE
    plot(x + 3, y + 4, COL_GREEN);                      /* luzes */
    plot(x + 7, y + 4, COL_GREEN);
    plot(x + 12, y + 4, COL_GREEN);
#else
    rect_fast(x + 3, y + 4, 10, 1, COL_YELLOW);
    plot(x + 4, y + 5, COL_GREEN);
    plot(x + 7, y + 5, COL_GREEN);
    plot(x + 11, y + 5, COL_GREEN);
    plot(x + 7, y + 1, COL_BLUE);                       /* vigia */
    plot(x + 8, y + 1, COL_BLUE);
#endif
}

static void draw_pod(int x, int y)
{
    /* paraquedas: velame, cordas e o alienigena pendurado */
    rect_fast(x + 1, y, 6, 1, COL_RED);
    rect_fast(x, y + 1, 8, 1, COL_RED);
    plot(x + 1, y + 2, COL_YELLOW);
    plot(x + 6, y + 2, COL_YELLOW);
#ifdef GR_MODE
    rect_fast(x + 2, y + 3, 4, 3, COL_GREEN);           /* cabeca */
    plot(x + 3, y + 4, COL_BLUE);
    plot(x + 4, y + 4, COL_BLUE);
    rect_fast(x + 1, y + 6, 6, 2, COL_GREEN);           /* corpo */
#else
    plot(x + 2, y + 3, COL_YELLOW);
    plot(x + 5, y + 3, COL_YELLOW);
    rect_fast(x + 2, y + 4, 4, 3, COL_GREEN);           /* cabeca */
    plot(x + 3, y + 5, COL_BLUE);
    plot(x + 4, y + 5, COL_BLUE);
    rect_fast(x + 1, y + 7, 6, 3, COL_GREEN);           /* corpo */
#endif
}

static void draw_bomb_shape(int x, int y)
{
    rect_fast(x, y, 3, 2, COL_RED);
    rect_fast(x + 1, y + 2, 1, BOMB_H - 3, COL_RED);
    plot(x + 1, y + BOMB_H - 1, COL_YELLOW);            /* ponta */
}

/* ---------------- a cidade ----------------
 * Seis predios de andares empilhados; bomba destroi um
 * andar, alienigena que pousa destroi dois. O canhao e os
 * projeteis passam na frente dos predios: apagar qualquer
 * retangulo repone o predio atras dele. */
static int ct_i, ct_s, ct_w;

static int building_top(int i)
{
    return GROUND_Y - building_hp[i] * SEG_H;
}

static void draw_building(int i)
{
    int top = building_top(i);
    if (building_hp[i] <= 0) {          /* escombros */
        rect_fast(building_x[i] + 1, GROUND_Y - 2, 6, 2, COL_RED);
        rect_fast(building_x[i] + 9, GROUND_Y - 1, 5, 1, COL_RED);
        return;
    }
    for (ct_s = 0; ct_s < building_hp[i]; ct_s++) {
        int sy = GROUND_Y - (ct_s + 1) * SEG_H;
        rect_fast(building_x[i], sy, BUILD_W, SEG_H, COL_GREEN);
        for (ct_w = 0; ct_w < 3; ct_w++)       /* janelas */
            rect_fast(building_x[i] + 2 + ct_w * 5,
                      sy + (SEG_H > 4 ? 2 : 1), 2,
                      SEG_H > 4 ? 3 : 2, COL_YELLOW);
    }
    rect_fast(building_x[i] - 1, top - 1, BUILD_W + 2, 1,
              COL_RED);                         /* telhado */
}

static void draw_city(void)
{
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
        draw_building(ct_i);
    rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
}

/* apaga um retangulo repondo cidade e solo atras dele */
static void erase_rect(int x, int y, int w, int h)
{
    rect_fast(x, y, w, h, COL_BLUE);
    if (y + h > GROUND_Y - 5 * SEG_H - 1) {
        for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
            if (x + w > building_x[ct_i] - 1 &&
                x < building_x[ct_i] + BUILD_W + 1)
                draw_building(ct_i);
        if (y + h > GROUND_Y)
            rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
    }
}

static void init_city(void)
{
    static const int xs[BUILDINGS] = { 2, 23, 44, 66, 87, 108 };
    static const int hs[BUILDINGS] = { 4, 5, 3, 5, 4, 3 };
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++) {
        building_x[ct_i] = xs[ct_i];
        building_max[ct_i] = hs[ct_i];
        building_hp[ct_i] = hs[ct_i];
    }
    buildings_down = 0;
}

static int city_hp_total(void)
{
    int total = 0;
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
        total += building_hp[ct_i];
    return total;
}

/* destroi n andares do predio i (com redesenho) */
static void damage_building(int i, int n)
{
    int old_top = building_top(i);
    if (building_hp[i] <= 0)
        return;
    building_hp[i] -= n;
    if (building_hp[i] < 0)
        building_hp[i] = 0;
    city_damage += n;
    if (building_hp[i] == 0)
        buildings_down++;
    rect_fast(building_x[i] - 1, old_top - 1, BUILD_W + 2,
              GROUND_Y - old_top + 1, COL_BLUE);
    draw_building(i);
    rect_fast(0, GROUND_Y, 128, 1, COL_GREEN);
}

/* predio sob o ponto x (ou -1) */
static int building_at(int x)
{
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
        if (x >= building_x[ct_i] &&
            x < building_x[ct_i] + BUILD_W)
            return ct_i;
    return -1;
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_left;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(52, 2, "FASE", COL_YELLOW, 1);
    draw_text(82, 2, "FALTAM", COL_YELLOW, 1);
#else
    draw_text(2, 3, "PONTOS", COL_YELLOW, 1);
    draw_text(52, 3, "FASE", COL_YELLOW, 1);
    draw_text(82, 3, "FALTAM", COL_YELLOW, 1);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_left = -1;
}

static void draw_hud(void)
{
#ifdef GR_MODE
    int hy = 2;
#else
    int hy = 3;
#endif
    int left = level_quota - targets_killed;
    if (left < 0) left = 0;
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, hy, 20, 5, COL_BLUE);
        draw_num(26, hy, score, 5, COL_YELLOW);
    }
    if (level_no != hud_last_level) {
        hud_last_level = level_no;
        rect_fast(68, hy, 8, 5, COL_BLUE);
        draw_num(68, hy, level_no, 2, COL_YELLOW);
    }
    if (left != hud_last_left) {
        hud_last_left = left;
        rect_fast(106, hy, 8, 5, COL_BLUE);
        draw_num(106, hy, left, 2, COL_YELLOW);
    }
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(116, hy, 12, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 3; hud_i++) {
            rect_fast(116 + hud_i * 4, hy + 1, 3, 3, COL_YELLOW);
            plot(117 + hud_i * 4, hy, COL_YELLOW);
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

/* ---------------- explosao transitoria ---------------- */
static int exp_x, exp_y, exp_w, exp_h, exp_timer;
static int city_fallen;

static void erase_explosion(void)
{
    if (exp_timer > 0) {
        erase_rect(exp_x - 2, exp_y - 2, exp_w + 4, exp_h + 4);
        if (exp_y + exp_h > PLAYER_Y)
            draw_player(player_x);
        exp_timer = 0;
    }
}

static void explosion(int x, int y, int w, int h)
{
    erase_explosion();
    exp_x = x; exp_y = y; exp_w = w; exp_h = h; exp_timer = 7;
    rect_fast(x, y, w, h, COL_RED);
    if (w > 4 && h > 2)
        rect_fast(x + 2, y + 1, w - 4, h - 2, COL_YELLOW);
    plot(x - 2, y + 1, COL_RED);
    plot(x + w + 1, y + 2, COL_RED);
    plot(x + w / 2, y - 2, COL_YELLOW);
}

static void tick_explosion(void)
{
    if (exp_timer > 0 && --exp_timer == 0) {
        exp_timer = 1;                  /* para erase_explosion */
        erase_explosion();
    }
}

/* ---------------- discos, bombas e alienigenas ---------- */
static int gt_i, gt_j;

static int lane_y(int lane)
{
#ifdef GR_MODE
    static const int lanes[4] = { 14, 20, 26, 32 };
#else
    static const int lanes[4] = { 20, 38, 56, 74 };
#endif
    return lanes[lane & 3];
}

static int max_saucers(void)
{
    int n = 2;                  /* (sem somar booleanos: o */
    if (level_no > 2) n++;      /* sccz80 miscompila isso) */
    if (level_no > 5) n++;
    return n > MAX_SAUCERS ? MAX_SAUCERS : n;
}

static int max_bombs(void)
{
    int n = 3 + level_no / 2;
    return n > MAX_BOMBS ? MAX_BOMBS : n;
}

static void spawn_saucer(void)
{
    int active = 0;
    int i;
    for (i = 0; i < MAX_SAUCERS; i++)
        if (saucer_active[i]) active++;
    if (active >= max_saucers())
        return;
    for (i = 0; i < MAX_SAUCERS; i++)
        if (!saucer_active[i]) {
            saucer_active[i] = 1;
            saucer_dir[i] = rnd(2) ? 1 : -1;
            saucer_x[i] = saucer_dir[i] > 0 ? -SAUCER_W : 128;
            saucer_y[i] = lane_y(rnd(4));
            saucer_drop[i] = 25 + rnd(45);
            return;
        }
}

static void spawn_bomb(int x, int y)
{
    int active = 0;
    int i;
    for (i = 0; i < MAX_BOMBS; i++)
        if (bomb_active[i]) active++;
    if (active >= max_bombs())
        return;
    for (i = 0; i < MAX_BOMBS; i++)
        if (!bomb_active[i]) {
            bomb_active[i] = 1;
            bomb_x[i] = x;
            bomb_y[i] = y;
            draw_bomb_shape(x, y);
            return;
        }
}

static void spawn_pod(int x, int y)
{
    int i;
    for (i = 0; i < MAX_PODS; i++)
        if (!pod_active[i]) {
            pod_active[i] = 1;
            pod_x[i] = x;
            pod_y[i] = y;
            pod_sway[i] = rnd(16);
            draw_pod(x, y);
            sfx_start(5);               /* alarme da descida */
            return;
        }
}

/* discos cruzam e soltam bombas/alienigenas */
static void update_saucers(void)
{
    for (gt_i = 0; gt_i < MAX_SAUCERS; gt_i++) {
        if (!saucer_active[gt_i])
            continue;
        erase_rect(saucer_x[gt_i], saucer_y[gt_i],
                   SAUCER_W, SAUCER_H);
        saucer_x[gt_i] += saucer_dir[gt_i];
        if (level_no >= 4 && (frame_no & 1))
            saucer_x[gt_i] += saucer_dir[gt_i];
        if (saucer_x[gt_i] < -SAUCER_W || saucer_x[gt_i] > 128) {
            saucer_active[gt_i] = 0;
            continue;
        }
        draw_saucer(saucer_x[gt_i], saucer_y[gt_i]);
        if (--saucer_drop[gt_i] <= 0) {
            int iv = 72 - level_no * 6;
            saucer_drop[gt_i] = (iv < 30 ? 30 : iv) + rnd(35);
            if (saucer_x[gt_i] > 2 && saucer_x[gt_i] < 110) {
                if (rnd(4) == 0)
                    spawn_pod(saucer_x[gt_i] + 4,
                              saucer_y[gt_i] + SAUCER_H);
                else
                    spawn_bomb(saucer_x[gt_i] + 7,
                               saucer_y[gt_i] + SAUCER_H);
            }
        }
    }
    if (--spawn_timer <= 0) {
        int iv = 95 - level_no * 8;
        spawn_timer = iv < 42 ? 42 : iv;
        spawn_saucer();
    }
}

/* tiros do canhao; devolve 1 se a cota da fase fechou */
static int update_bullets(void)
{
    for (gt_i = 0; gt_i < MAX_BULLETS; gt_i++) {
        int bx, by, by2;
        if (!bullet_active[gt_i])
            continue;
        erase_rect(bullet_x[gt_i], bullet_y[gt_i], 2, 5);
        if (bullet_y[gt_i] + 5 > PLAYER_Y)
            draw_player(player_x);
        bullet_y[gt_i] -= BULLET_SPEED;
        if (bullet_y[gt_i] < HUD_H) {
            bullet_active[gt_i] = 0;
            continue;
        }
        bx = bullet_x[gt_i] + 1;
        by = bullet_y[gt_i];
        by2 = by + 5 + BULLET_SPEED;    /* varredura do passo */
        /* bomba interceptada no ar */
        for (gt_j = 0; gt_j < MAX_BOMBS; gt_j++)
            if (bomb_active[gt_j] && bx >= bomb_x[gt_j] &&
                bx < bomb_x[gt_j] + 3 && by < bomb_y[gt_j] + BOMB_H &&
                by2 > bomb_y[gt_j]) {
                bomb_active[gt_j] = 0;
                bullet_active[gt_i] = 0;
                bombs_intercepted++;
                explosion(bomb_x[gt_j] - 2, bomb_y[gt_j], 7, BOMB_H);
                add_score(10);
                sfx_start(2);
                break;
            }
        if (!bullet_active[gt_i])
            continue;
        /* disco voador */
        for (gt_j = 0; gt_j < MAX_SAUCERS; gt_j++)
            if (saucer_active[gt_j] && bx >= saucer_x[gt_j] &&
                bx < saucer_x[gt_j] + SAUCER_W &&
                by < saucer_y[gt_j] + SAUCER_H &&
                by2 > saucer_y[gt_j]) {
                int pts = saucer_y[gt_j] <= lane_y(0) ? 100 : 50;
                saucer_active[gt_j] = 0;
                bullet_active[gt_i] = 0;
                saucers_killed++;
                targets_killed++;
                explosion(saucer_x[gt_j], saucer_y[gt_j],
                          SAUCER_W, SAUCER_H);
                add_score(pts);
                sfx_start(3);
                break;
            }
        if (!bullet_active[gt_i]) {
            if (targets_killed >= level_quota)
                return 1;
            continue;
        }
        /* alienigena de paraquedas */
        for (gt_j = 0; gt_j < MAX_PODS; gt_j++)
            if (pod_active[gt_j] && bx >= pod_x[gt_j] &&
                bx < pod_x[gt_j] + 8 && by < pod_y[gt_j] + POD_H &&
                by2 > pod_y[gt_j]) {
                pod_active[gt_j] = 0;
                bullet_active[gt_i] = 0;
                pods_killed++;
                targets_killed++;
                explosion(pod_x[gt_j], pod_y[gt_j], 8, POD_H);
                add_score(30);
                sfx_start(2);
                break;
            }
        if (!bullet_active[gt_i]) {
            if (targets_killed >= level_quota)
                return 1;
            continue;
        }
        rect_fast(bullet_x[gt_i], bullet_y[gt_i], 2, 5, COL_YELLOW);
    }
    return targets_killed >= level_quota;
}

/* bombas caindo; devolve 1 se acertou o canhao */
static int update_bombs(void)
{
    int speed = BOMB_SPEED;
#ifndef GR_MODE
    if (level_no >= 5) speed++;
#endif
    for (gt_i = 0; gt_i < MAX_BOMBS; gt_i++) {
        int cx, bottom, b;
        if (!bomb_active[gt_i])
            continue;
        erase_rect(bomb_x[gt_i], bomb_y[gt_i], 3, BOMB_H);
        if (bomb_y[gt_i] + BOMB_H > PLAYER_Y)
            draw_player(player_x);
        bomb_y[gt_i] += speed;
        cx = bomb_x[gt_i] + 1;
        bottom = bomb_y[gt_i] + BOMB_H;
        /* canhao (na frente dos predios) */
        if (bottom > PLAYER_Y && bomb_y[gt_i] < PLAYER_Y + PLAYER_H &&
            cx >= player_x && cx < player_x + 12) {
            bomb_active[gt_i] = 0;
            return 1;
        }
        /* predio */
        b = building_at(cx);
        if (b >= 0 && building_hp[b] > 0 &&
            bottom >= building_top(b)) {
            bomb_active[gt_i] = 0;
            damage_building(b, 1);
            explosion(building_x[b] + 3, building_top(b) - 2,
                      10, SEG_H);
            sfx_start(3);
            if (city_hp_total() <= 0)
                city_fallen = 1;
            continue;
        }
        if (bottom >= GROUND_Y) {       /* cratera na rua */
            bomb_active[gt_i] = 0;
            explosion(bomb_x[gt_i] - 2, GROUND_Y - 4, 7, 4);
            sfx_start(3);
            continue;
        }
        draw_bomb_shape(bomb_x[gt_i], bomb_y[gt_i]);
    }
    return 0;
}

/* alienigenas descendo; devolve 1 se pousou no canhao */
static int update_pods(void)
{
    for (gt_i = 0; gt_i < MAX_PODS; gt_i++) {
        int cx, bottom, b;
        if (!pod_active[gt_i])
            continue;
        erase_rect(pod_x[gt_i], pod_y[gt_i], 8, POD_H);
        if (pod_y[gt_i] + POD_H > PLAYER_Y)
            draw_player(player_x);
#ifdef GR_MODE
        if (frame_no & 1)
            pod_y[gt_i]++;
#else
        pod_y[gt_i]++;
        if (level_no >= 6 && (frame_no & 1))
            pod_y[gt_i]++;
#endif
        pod_sway[gt_i]++;
        if ((pod_sway[gt_i] & 15) == 0)
            pod_x[gt_i] += (pod_sway[gt_i] & 16) ? 1 : -1;
        if (pod_x[gt_i] < 1) pod_x[gt_i] = 1;
        if (pod_x[gt_i] > 119) pod_x[gt_i] = 119;
        cx = pod_x[gt_i] + 4;
        bottom = pod_y[gt_i] + POD_H;
        if (bottom > PLAYER_Y && pod_y[gt_i] < PLAYER_Y + PLAYER_H &&
            cx >= player_x && cx < player_x + 12) {
            pod_active[gt_i] = 0;
            return 1;
        }
        b = building_at(cx);
        if (b >= 0 && building_hp[b] > 0 &&
            bottom >= building_top(b)) {
            pod_active[gt_i] = 0;
            damage_building(b, 2);      /* sabotagem: dois andares */
            explosion(building_x[b] + 3, building_top(b) - 2,
                      10, SEG_H);
            sfx_start(3);
            if (city_hp_total() <= 0)
                city_fallen = 1;
            continue;
        }
        if (bottom >= GROUND_Y) {       /* pousou na rua e fugiu */
            pod_active[gt_i] = 0;
            explosion(pod_x[gt_i], GROUND_Y - 5, 8, 5);
            sfx_start(5);
            continue;
        }
        draw_pod(pod_x[gt_i], pod_y[gt_i]);
    }
    return 0;
}

static void clear_entities(void)
{
    erase_explosion();
    for (gt_i = 0; gt_i < MAX_BULLETS; gt_i++) {
        if (bullet_active[gt_i])
            erase_rect(bullet_x[gt_i], bullet_y[gt_i], 2, 5);
        bullet_active[gt_i] = 0;
    }
    for (gt_i = 0; gt_i < MAX_BOMBS; gt_i++) {
        if (bomb_active[gt_i])
            erase_rect(bomb_x[gt_i], bomb_y[gt_i], 3, BOMB_H);
        bomb_active[gt_i] = 0;
    }
    for (gt_i = 0; gt_i < MAX_SAUCERS; gt_i++) {
        if (saucer_active[gt_i])
            erase_rect(saucer_x[gt_i], saucer_y[gt_i],
                       SAUCER_W, SAUCER_H);
        saucer_active[gt_i] = 0;
    }
    for (gt_i = 0; gt_i < MAX_PODS; gt_i++) {
        if (pod_active[gt_i])
            erase_rect(pod_x[gt_i], pod_y[gt_i], 8, POD_H);
        pod_active[gt_i] = 0;
    }
    hum_active = 0;
}

/* ---------------- cena e fases ---------------- */
static void draw_scene(void)
{
    static const unsigned char stars[12] = {
        9, 31, 57, 83, 111, 21, 44, 70, 96, 120, 36, 64
    };
    int i;
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    for (i = 0; i < 12; i++)
        plot(stars[i], HUD_H + 2 + (i * 7) % (SCREEN_H / 3),
             i & 1 ? COL_YELLOW : COL_GREEN);
    draw_city();
    draw_player(player_x);
}

static void repair_city(void)
{
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
        if (building_hp[ct_i] < building_max[ct_i])
            building_hp[ct_i]++;
    buildings_down = 0;
    for (ct_i = 0; ct_i < BUILDINGS; ct_i++)
        if (building_hp[ct_i] <= 0)
            buildings_down++;
}

static void init_level(void)
{
    level_quota = 10 + level_no * 2;
    targets_killed = 0;
    city_fallen = 0;
    exp_timer = 0;
    for (gt_i = 0; gt_i < MAX_BULLETS; gt_i++)
        bullet_active[gt_i] = 0;
    for (gt_i = 0; gt_i < MAX_BOMBS; gt_i++)
        bomb_active[gt_i] = 0;
    for (gt_i = 0; gt_i < MAX_SAUCERS; gt_i++)
        saucer_active[gt_i] = 0;
    for (gt_i = 0; gt_i < MAX_PODS; gt_i++)
        pod_active[gt_i] = 0;
    spawn_timer = 60;
    player_x = 58;
    draw_hud_frame();
    draw_scene();
    draw_hud();
    spawn_saucer();                     /* dois discos de saida */
    spawn_saucer();
    /* poe os dois ja dentro da tela, em pistas distintas */
    if (saucer_active[0]) {
        saucer_x[0] = 18;
        saucer_y[0] = lane_y(1);
        saucer_dir[0] = 1;
        saucer_drop[0] = 35;
        draw_saucer(saucer_x[0], saucer_y[0]);
    }
    if (saucer_active[1]) {
        saucer_x[1] = 92;
        saucer_y[1] = lane_y(0);
        saucer_dir[1] = -1;
        saucer_drop[1] = 60;
        draw_saucer(saucer_x[1], saucer_y[1]);
    }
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

/* devolve 1 se limpou a fase, 0 se a partida acabou */
static int play_level(void)
{
    int input, dt, step, new_x, i;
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
                erase_rect(player_x, PLAYER_Y, 12, PLAYER_H);
                player_x = new_x;
                draw_player(player_x);
            }
            if ((input & MOVE_FIRE) && !(prev_input & MOVE_FIRE)) {
                for (i = 0; i < MAX_BULLETS; i++)
                    if (!bullet_active[i]) {
                        bullet_active[i] = 1;
                        bullet_x[i] = player_x + 5;
                        bullet_y[i] = PLAYER_Y - 6;
                        shots_fired++;
                        rect_fast(bullet_x[i], bullet_y[i], 2, 5,
                                  COL_YELLOW);
                        sfx_start(1);
                        break;
                    }
            }
            prev_input = input;

            tick_explosion();
            update_saucers();
            if (update_bullets()) {     /* cota da fase fechada */
                level_clears++;
                clear_entities();
                rect_fast(24, BANNER_Y, 80, 20, COL_GREEN);
                rect_fast(26, BANNER_Y + 2, 76, 16, COL_BLUE);
                draw_text_c(BANNER_Y + 4, "CIDADE SALVA!",
                            COL_YELLOW, 1);
                draw_text(44, BANNER_Y + 11, "FASE", COL_GREEN, 1);
                draw_num(64, BANNER_Y + 11, level_no + 1, 2,
                         COL_YELLOW);
                sfx_start(4);
                draw_hud();
                wait_frames(44);
                sound_off();
                return 1;
            }
            if (update_bombs() || update_pods()) {
                /* canhao atingido (bomba ou alienigena) */
                player_hits++;
                lives--;
                clear_entities();
                explosion(player_x, PLAYER_Y, 12, PLAYER_H);
                sfx_start(3);
                draw_hud();
                wait_frames(40);
                sound_off();
                erase_explosion();
                draw_city();
                if (lives <= 0 || city_fallen) {
                    game_over = 1;
                    return 0;
                }
                player_x = 58;
                draw_player(player_x);
                spawn_timer = 30;
                prev_input = 0xFFFF;
                break;
            }
            if (city_fallen) {          /* todos os predios cairam */
                game_over = 1;
                clear_entities();
                draw_text_c(BANNER_Y, "A CIDADE CAIU!", COL_RED, 1);
                sfx_start(3);
                wait_frames(50);
                sound_off();
                return 0;
            }
        }
        hum_active = 0;
        for (i = 0; i < MAX_SAUCERS; i++)
            if (saucer_active[i])
                hum_active = 1;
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
    level_quota = 12;
    targets_killed = 0;
    lives = 3;
    init_city();
    player_x = 58;
    hum_active = 0;
#ifdef GR_MODE
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(1, "ALIEN RAIN", COL_YELLOW, 2);
    rect_fast(0, 12, 128, 1, COL_GREEN);
    draw_saucer(14, 15);
    draw_saucer(96, 15);
    draw_pod(38, 16);
    draw_bomb_shape(64, 18);
    draw_pod(80, 16);
    draw_text_c(25, "DEFENDA A CIDADE!", COL_RED, 1);
    draw_city();
    draw_player(player_x);
    draw_text_c(31, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(8, "ALIEN", COL_YELLOW, 3);
    draw_text_c(26, "RAIN", COL_RED, 3);
    rect_fast(0, 44, 128, 1, COL_GREEN);
    draw_text_c(50, "DEFENDA A CIDADE!", COL_YELLOW, 1);
    draw_text_c(58, "DISCO 50 100 - ALIEN 30", COL_GREEN, 1);
    draw_text_c(66, "BOMBA INTERCEPTADA 10", COL_GREEN, 1);
    draw_text_c(74, "O P MOVEM - M ATIRA", COL_YELLOW, 1);
    draw_saucer(12, 88);
    draw_saucer(98, 88);
    draw_pod(42, 92);
    draw_bomb_shape(63, 96);
    draw_pod(78, 92);
    draw_city();
    draw_player(player_x);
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
        saucers_killed = 0;
        pods_killed = 0;
        bombs_intercepted = 0;
        city_damage = 0;
        shots_fired = 0;
        player_hits = 0;
        level_clears = 0;
        game_over = 0;
        next_extra = 5000;
        init_city();
        mirror_score();
        while (play_level()) {
            level_no++;
            repair_city();
        }
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
