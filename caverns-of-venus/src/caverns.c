/*
 * CAVERNS OF VENUS MC-1000 - conversao para o CCE MC-1000
 * -------------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Caverns of Venus" do catalogo de
 * software do Dick Smith Electronics VZ-200 e as regras
 * genericas do genero (nave voando por uma caverna de
 * paredes irregulares, gravidade e empuxo, combustivel que
 * drena, tesouros para coletar e obstaculos para desviar ou
 * destruir). Codigo, desenhos, caverna e sons sao originais,
 * escritos do zero em C (z88dk, alvo +mc1000); nenhum codigo
 * ou grafico do programa do VZ-200 foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Caverna mais baixa e estreita, HUD compacto de
 *    duas linhas, velocidades verticais reescaladas, sem a
 *    linha de mensagens do HUD. Regras, controles e sons
 *    identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Cosmic
 * Rescue, testados no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847, VRAM direta em 0x8000, CSS=0: 0=verde (paredes
 *    da caverna), 1=amarelo (nave, tesouros, HUD, tiros),
 *    2=azul (interior da caverna), 3=vermelho (combustivel,
 *    rochas, morcegos, alertas).
 *  - Rolagem da caverna por deslocamento de bytes da VRAM
 *    (4 px por passo, em assembly): teto e chao ja desenhados
 *    andam junto; so as 4 colunas novas da direita sao
 *    geradas e desenhadas. Sprites moveis (nave, tiros,
 *    coletaveis, rochas, morcegos) sao apagados restaurando
 *    o fundo (parede/interior) e redesenhados so na posicao
 *    nova -- sem apagar a tela toda.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (direcoes voam, fogo atira);
 *    M/espaco = teclado (Q empuxo para cima, A desce,
 *    O/P lados, M ou espaco atira). Sem isso Q (mesmo ponto
 *    do "baixo" do joystick) cancelaria a subida.
 *
 * Regras (um jogador):
 *  - A nave voa para a direita por uma caverna que rola sem
 *    parar, com teto e chao irregulares. A gravidade puxa
 *    para baixo o tempo todo: segurar Q (ou cima) da empuxo
 *    para subir, A (ou baixo) acelera a descida. Encostar
 *    no teto, no chao, numa rocha ou num morcego destroi a
 *    nave (3 iniciais, extra a cada 10000). Ao renascer,
 *    alguns segundos de invulnerabilidade piscando (as
 *    paredes continuam fatais).
 *  - Coletaveis flutuam no meio da caverna: galao de
 *    combustivel (vermelho, "F": 50 pts e +280 de
 *    combustivel) e tesouro (gema amarela: 200 pts), pegos
 *    voando por cima deles.
 *  - Obstaculos: pilares de rocha presos ao chao ou ao teto
 *    e pedregulhos soltos no meio da caverna (50 pts a
 *    tiro), e morcegos que cruzam a caverna em zigue-zague
 *    (100 pts). O tiro e reto para a frente.
 *  - O combustivel drena o tempo todo; zerado, o empuxo
 *    acaba e a nave cai (so volta se coletar um galao a
 *    tempo durante a queda).
 *  - Cada nivel de profundidade tem 1024 px de voo: ao
 *    completar, bonus de 500 e +200 de combustivel; os
 *    niveis seguintes rolam mais rapido, com a caverna mais
 *    estreita, mais morcegos e, do nivel 5 em diante,
 *    drenagem de combustivel dobrada.
 */

#include <stdint.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* paredes da caverna */
#define COL_YELLOW  1           /* nave, tesouros, HUD, tiros */
#define COL_BLUE    2           /* interior da caverna */
#define COL_RED     3           /* combustivel, rochas, alertas */

#define SHIP_W      14
#define SHIP_H      8
#define FUEL_MAX    999
#define FUEL_START  700
#define FUEL_PICKUP 280
#define FUEL_LOW    180
#define SECTOR_LEN  1024
#define MAX_BULLETS 4
#define MAX_ENEMIES 3
#define MAX_PICKUPS 5
#define MAX_OBSTACLES 4
#define PICK_FUEL   1
#define PICK_GEM    2
#define OBS_FLOOR   0
#define OBS_CEIL    1
#define OBS_BOULDER 2
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define CEIL_TOP    16
#define CEIL_BOT    27
#define FLOOR_TOP   47
#define FLOOR_BOT   60
#define CEIL_START  20
#define FLOOR_START 54
#define SLOPE16     4           /* 0,25 px por coluna */
#define SHIP_START_Y 33
#define GRAVITY     1
#define THRUST      4
#define DOWN_ACC    3
#define VY_UP_CAP   (-18)
#define VY_FALL_CAP 6
#define VY_DOWN_CAP 20
#define SECTOR_STEP 1
#define GAP_START   32
#define GAP_STEP    1
#define FUEL_BAR_W  48
#define FUEL_DIV    21
#define HUD_Y1      1
#define HUD_Y2      8
#define FUEL_X      18
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define CEIL_TOP    32
#define CEIL_BOT    72
#define FLOOR_TOP   146
#define FLOOR_BOT   184
#define CEIL_START  50
#define FLOOR_START 162
#define SLOPE16     8           /* 0,5 px por coluna */
#define SHIP_START_Y 98
#define GRAVITY     2
#define THRUST      7
#define DOWN_ACC    5
#define VY_UP_CAP   (-28)
#define VY_FALL_CAP 12
#define VY_DOWN_CAP 32
#define SECTOR_STEP 3
#define GAP_START   88
#define GAP_STEP    6
#define FUEL_BAR_W  64
#define FUEL_DIV    16
#define HUD_Y1      2
#define HUD_Y2      10
#define FUEL_X      20
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);
static void restore_bg_rect(int x, int y, int w, int h, int skip);
static void draw_pickup(int i);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;             /* pixels */
int ship_x16, ship_y16, ship_vy16;
int fuel;
int score;
int lives;
int sector;                     /* nivel de profundidade */
int distance;                   /* px voados no total */
int sector_dist;
int crashed;                    /* naves perdidas */
int treasures_collected;
int fuel_collected;
int obstacles_destroyed;
int enemies_destroyed;
int shots_fired;
int n_bullets;
int out_of_fuel;
int pick_x[MAX_PICKUPS], pick_y[MAX_PICKUPS];
int pick_type[MAX_PICKUPS], pick_alive[MAX_PICKUPS];
int obs_x[MAX_OBSTACLES], obs_y[MAX_OBSTACLES];
int obs_h[MAX_OBSTACLES], obs_kind[MAX_OBSTACLES];
int obs_alive[MAX_OBSTACLES];
int en_x[MAX_ENEMIES], en_y[MAX_ENEMIES], en_alive[5];
int en_base_y[MAX_ENEMIES];
unsigned char ground_y[128];    /* y do chao por coluna */
unsigned char ceil_y[128];      /* y do teto por coluna */

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int scroll_acc;          /* oitavos de quadro p/ passo */
static int ceil_cur16, ceil_tgt, ceil_seg_left;
static int floor_cur16, floor_tgt, floor_seg_left;
static int invuln_frames;
static int fire_cool;
static int spawn_count, obs_spawn_count;
static int next_pick_in;        /* px ate o proximo coletavel */
static int next_obs_in;         /* px ate o proximo obstaculo */
static int next_enemy_in;       /* quadros ate o proximo morcego */
static int msg_frames;          /* mensagem de nivel no HUD */

static int bul_x[MAX_BULLETS], bul_y[MAX_BULLETS], bul_alive[5];
static int en_phase[MAX_ENEMIES];
static int boom_x, boom_y, boom_t;

static int overlap(int x, int y, int w, int h,
                   int x2, int y2, int w2, int h2)
{
    return x < x2 + w2 && x + w > x2 && y < y2 + h2 && y + h > y2;
}

static int find_slot(int *alive, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (!alive[i])
            return i;
    return -1;
}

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

/* rolagem: desloca a area de jogo 1 byte (4 px) para a
 * esquerda; o HUD fica parado. LDIR linha a linha. */
#ifdef GR_MODE
#asm
_scroll_vram_left:
    ld hl,$81C1
    ld de,$81C0
    ld b,50
scroll_row:
    push bc
    ld bc,31
    ldir
    inc hl
    inc de
    pop bc
    djnz scroll_row
    ret
#endasm
#else
#asm
_scroll_vram_left:
    ld hl,$8301
    ld de,$8300
    ld b,168
scroll_row:
    push bc
    ld bc,31
    ldir
    inc hl
    inc de
    pop bc
    djnz scroll_row
    ret
#endasm
#endif
static void scroll_vram_left(void);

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
    dn_i = 0;
    while (str[dn_i]) dn_i++;
    draw_text((128 - (dn_i * 4 * scale - scale)) >> 1, y, str, c,
              scale);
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
 * Canal A: efeitos. Canal B: motor da nave (tom grave).
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida,
 * IOB entrada, tons A/B ligados, ruido so no C; a varredura
 * da matriz reescreve o mesmo valor, som e entrada nao
 * brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 tesouro 3 explosao
                           4 combustivel 5 alerta 6 nivel/extra */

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

static const int sfx_len[7]  = { 0, 4, 18, 26, 30, 6, 44};
static const int sfx_base[7] = { 0, 60, 520, 560, 340, 760, 270};
static const int sfx_step[7] = { 0, 22, -18, -14, -8, 0, -4};
static const int sfx_vol[7]  = { 0, 8, 9, 12, 10, 8, 11};

static void sfx_start(int kind)
{
    if (sfx_frames > 0 && sfx_kind == 3 && kind != 3)
        return;                     /* explosao tem prioridade */
    if (kind == 1 && sfx_frames > 2)
        return;                     /* tiro nao corta o resto */
    sfx_kind = kind;
    sfx_frames = sfx_len[kind];
}

static void sfx_tick(int dt, int engine_on)
{
    if (sfx_frames > 0) {
        sfx_frames -= dt;
        ay_tone(0, sfx_frames <= 0 ? 0 :
                sfx_base[sfx_kind] +
                (sfx_len[sfx_kind] - sfx_frames) * sfx_step[sfx_kind],
                sfx_frames <= 0 ? 0 : sfx_vol[sfx_kind]);
    }
    ay_noise(7, (sfx_kind == 3 && sfx_frames > 0) ? 13 : 0);
    ay_tone(1, engine_on ? 880 + ((frame_no & 7) << 4) : 0,
            engine_on ? 3 : 0);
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
static int input_fire_key;      /* M */
static int input_space_key;      /* espaco (tambem atira) */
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
    input_fire_key = 0;
    input_space_key = 0;
    for (ri_kp = keys; ri_kp < keys + 12; ri_kp += 3)
        if (scan_line(ri_kp[0]) & ri_kp[1]) {
            if (control_joystick_mode &&
                (ri_kp[2] == MOVE_FIRE ||
                 ri_kp[2] == MOVE_LEFT || ri_kp[2] == MOVE_RIGHT))
                continue;   /* no joystick, so a alavanca voa */
            ri_input |= ri_kp[2];
            if (ri_kp[2] == MOVE_FIRE) {
                input_fire_key = 1;
                input_space_key = 1;
            }
        }
    if (input_fire_joy)
        ri_input |= MOVE_FIRE;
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

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_extra) {
        next_extra += 10000;
        if (lives < 5) lives++;
        sfx_start(6);
    }
    mirror_score();
}

/* ---------------- caverna ----------------
 * ceil_y[x] = y da face do teto na coluna x (parede acima),
 * ground_y[x] = y da face do chao (parede abaixo). Teto e
 * chao andam em direcao a alturas-alvo sorteadas a cada
 * trecho, com inclinacao limitada e uma altura livre minima
 * que encolhe com o nivel; a cada passo de rolagem as
 * colunas andam 4 px e 4 novas nascem na direita. */
static int gt_i, gt_cap;

static int sector_cap(void)
{
    gt_cap = sector - 1;
    if (gt_cap > 4) gt_cap = 4;
    if (gt_cap < 0) gt_cap = 0;
    return gt_cap;
}

static int min_gap(void)
{
    return GAP_START - sector_cap() * GAP_STEP;
}

static void gen_columns(int x0, int n)
{
    for (gt_i = 0; gt_i < n; gt_i++) {
        if (--ceil_seg_left <= 0) {
            ceil_tgt = CEIL_TOP + rnd(CEIL_BOT +
                sector_cap() * SECTOR_STEP - CEIL_TOP + 1);
            ceil_seg_left = 24 + rnd(40);
        }
        if (--floor_seg_left <= 0) {
            floor_tgt = FLOOR_TOP - sector_cap() * SECTOR_STEP +
                rnd(FLOOR_BOT - FLOOR_TOP +
                    sector_cap() * SECTOR_STEP + 1);
            floor_seg_left = 24 + rnd(40);
        }
        if (ceil_cur16 < ceil_tgt << 4) {
            ceil_cur16 += SLOPE16;
            if (ceil_cur16 > ceil_tgt << 4)
                ceil_cur16 = ceil_tgt << 4;
        } else if (ceil_cur16 > ceil_tgt << 4) {
            ceil_cur16 -= SLOPE16;
            if (ceil_cur16 < ceil_tgt << 4)
                ceil_cur16 = ceil_tgt << 4;
        }
        if (floor_cur16 < floor_tgt << 4) {
            floor_cur16 += SLOPE16;
            if (floor_cur16 > floor_tgt << 4)
                floor_cur16 = floor_tgt << 4;
        } else if (floor_cur16 > floor_tgt << 4) {
            floor_cur16 -= SLOPE16;
            if (floor_cur16 < floor_tgt << 4)
                floor_cur16 = floor_tgt << 4;
        }
        if (floor_cur16 - ceil_cur16 < min_gap() << 4) {
            floor_cur16 = ceil_cur16 + (min_gap() << 4);
            if (floor_cur16 > FLOOR_BOT << 4) {
                floor_cur16 = FLOOR_BOT << 4;
                ceil_cur16 = floor_cur16 - (min_gap() << 4);
            }
        }
        ceil_y[x0 + gt_i] = (unsigned char)(ceil_cur16 >> 4);
        ground_y[x0 + gt_i] = (unsigned char)(floor_cur16 >> 4);
    }
}

static void gen_terrain(void)
{
    ceil_cur16 = CEIL_START << 4;
    ceil_tgt = CEIL_START;
    ceil_seg_left = 16;
    floor_cur16 = FLOOR_START << 4;
    floor_tgt = FLOOR_START;
    floor_seg_left = 16;
    gen_columns(0, 128);
}

/* desenha o fundo (parede/interior) de um retangulo */
static int rb_x, rb_y, rb_w, rb_h, rb_i, rb_cy, rb_gy, rb_bot;
static int rb_open_only;

static void vseg(int x, int y0, int y1, unsigned char c)
{
    if (y0 < rb_y) y0 = rb_y;
    if (y1 > rb_bot) y1 = rb_bot;
    if (y1 > y0)
        rect_fast(x, y0, 1, y1 - y0, c);
}

static void restore_bg_rect(int x, int y, int w, int h, int skip)
{
    (void)skip;
    rb_y = y; rb_w = w; rb_h = h;
    if (rb_y < HUD_H) { rb_h -= HUD_H - rb_y; rb_y = HUD_H; }
    if (rb_y + rb_h > SCREEN_H) rb_h = SCREEN_H - rb_y;
    if (rb_h <= 0 || rb_w <= 0)
        return;
    /* caminho rapido: retangulo todo no interior da caverna */
    rb_open_only = 1;
    for (rb_i = 0; rb_i < rb_w; rb_i++) {
        rb_x = x + rb_i;
        if (rb_x >= 0 && rb_x < 128 &&
            (rb_y <= ceil_y[rb_x] ||
             rb_y + rb_h >= ground_y[rb_x]))
            rb_open_only = 0;
    }
    if (rb_open_only) {
        rect_fast(x, rb_y, w, rb_h, COL_BLUE);
        return;
    }
    rb_bot = rb_y + rb_h;
    for (rb_i = 0; rb_i < w; rb_i++) {
        rb_x = x + rb_i;
        if (rb_x < 0 || rb_x >= 128)
            continue;
        rb_cy = ceil_y[rb_x];
        rb_gy = ground_y[rb_x];
        vseg(rb_x, rb_y, rb_cy, COL_GREEN);          /* teto */
        vseg(rb_x, rb_cy, rb_cy + 1, COL_YELLOW);    /* face */
        vseg(rb_x, rb_cy + 1, rb_gy, COL_BLUE);      /* interior */
        vseg(rb_x, rb_gy, rb_gy + 1, COL_YELLOW);    /* face */
        vseg(rb_x, rb_gy + 1, rb_bot, COL_GREEN);    /* chao */
    }
}

/* ---------------- desenhos (originais) ----------------
 * Sprites como tabelas de retangulos dx,dy,w,h,cor (w=0
 * termina): compacto e facil de ajustar. */
static const signed char *dr_tbl;
static int dr_ox, dr_oy;

static void draw_rects(const signed char *tbl, int x, int y)
{
    dr_tbl = tbl; dr_ox = x; dr_oy = y;
    while (dr_tbl[2]) {
        rect_fast(dr_ox + dr_tbl[0], dr_oy + dr_tbl[1],
                  dr_tbl[2], dr_tbl[3], (unsigned char)dr_tbl[4]);
        dr_tbl += 5;
    }
}

static const signed char ship_rects[] = {
    0,1,3,2,COL_RED, 0,5,3,2,COL_RED, 2,2,9,4,COL_YELLOW,
    11,3,3,2,COL_RED, 6,3,3,2,COL_BLUE, 3,6,5,2,COL_YELLOW,
    0,0,0,0,0
};
static const signed char fuel_rects[] = {
    1,1,8,9,COL_RED, 3,0,4,2,COL_YELLOW, 0,0,0,0,0
};
static const signed char gem_rects[] = {
    4,0,2,2,COL_YELLOW, 2,2,6,3,COL_YELLOW, 0,5,10,2,COL_YELLOW,
    2,7,6,2,COL_YELLOW, 4,9,2,1,COL_YELLOW, 4,4,2,3,COL_RED,
    0,0,0,0,0
};
static const signed char boulder_rects[] = {
    2,0,6,2,COL_RED, 0,2,10,6,COL_RED, 2,8,6,2,COL_RED,
    3,3,2,2,COL_YELLOW, 6,6,2,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char bat_rects[] = {
    4,2,4,3,COL_RED, 5,1,2,2,COL_YELLOW, 0,0,0,0,0
};

static void draw_ship(int x, int y)
{
    draw_rects(ship_rects, x, y);
    if (frame_no & 1)                          /* chama */
        rect_fast(x - 3, y + 3, 3, 2, COL_RED);
    else
        rect_fast(x - 2, y + 3, 2, 2, COL_YELLOW);
}

static void draw_pickup(int i)
{
    if (pick_type[i] == PICK_FUEL) {
        draw_rects(fuel_rects, pick_x[i], pick_y[i]);
        draw_text(pick_x[i] + 3, pick_y[i] + 3, "F",
                  COL_YELLOW, 1);
    } else
        draw_rects(gem_rects, pick_x[i], pick_y[i]);
}

static int obs_w(int i)
{
    return obs_kind[i] == OBS_BOULDER ? 10 : 8;
}

static void draw_obstacle(int i)
{
    int yy;
    if (obs_kind[i] == OBS_BOULDER) {
        draw_rects(boulder_rects, obs_x[i], obs_y[i]);
        return;
    }
    rect_fast(obs_x[i], obs_y[i], 8, obs_h[i], COL_RED);
    rect_fast(obs_x[i] + 1, obs_y[i], 2, obs_h[i], COL_YELLOW);
    for (yy = obs_y[i] + 3; yy < obs_y[i] + obs_h[i] - 1;
         yy += 6)
        plot(obs_x[i] + 5, yy, COL_YELLOW);
}

static void draw_enemy(int i)
{
    draw_rects(bat_rects, en_x[i], en_y[i]);
    if (frame_no & 2) {                        /* asas para cima */
        rect_fast(en_x[i], en_y[i], 4, 2, COL_RED);
        rect_fast(en_x[i] + 8, en_y[i], 4, 2, COL_RED);
    } else {                                   /* asas para baixo */
        rect_fast(en_x[i], en_y[i] + 4, 4, 2, COL_RED);
        rect_fast(en_x[i] + 8, en_y[i] + 4, 4, 2, COL_RED);
    }
}

static int ds_x, ds_i, ds_y;

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    /* paredes em trechos de mesma altura (desenho rapido) */
    for (ds_x = 0; ds_x < 128; ds_x = ds_i) {
        for (ds_i = ds_x + 1;
             ds_i < 128 && ceil_y[ds_i] == ceil_y[ds_x]; ds_i++)
            ;
        rect_fast(ds_x, HUD_H, ds_i - ds_x,
                  ceil_y[ds_x] - HUD_H, COL_GREEN);
        rect_fast(ds_x, ceil_y[ds_x], ds_i - ds_x, 1, COL_YELLOW);
    }
    for (ds_x = 0; ds_x < 128; ds_x = ds_i) {
        for (ds_i = ds_x + 1;
             ds_i < 128 && ground_y[ds_i] == ground_y[ds_x]; ds_i++)
            ;
        rect_fast(ds_x, ground_y[ds_x], ds_i - ds_x, 1,
                  COL_YELLOW);
        rect_fast(ds_x, ground_y[ds_x] + 1, ds_i - ds_x,
                  SCREEN_H - ground_y[ds_x] - 1, COL_GREEN);
    }
    rng_state ^= 0x5A5AU;
    for (ds_i = 0; ds_i < 14; ds_i++) {        /* cristais */
        ds_x = rnd(128);
        if (rnd(2) && ceil_y[ds_x] > HUD_H + 3)
            ds_y = HUD_H + 1 + rnd(ceil_y[ds_x] - HUD_H - 2);
        else if (ground_y[ds_x] < SCREEN_H - 3)
            ds_y = ground_y[ds_x] + 2 +
                   rnd(SCREEN_H - ground_y[ds_x] - 3);
        else
            continue;
        plot(ds_x, ds_y, rnd(3) ? COL_YELLOW : COL_RED);
    }
}
}

/* ---------------- HUD ---------------- */
static int hud_fuel_w, hud_i;
static int hud_last_score, hud_last_sector, hud_last_lives;
static int hud_last_fuelw, hud_last_msg;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
    draw_text(2, HUD_Y1, "PONTOS", COL_YELLOW, 1);
    draw_text(52, HUD_Y1, "NIVEL", COL_YELLOW, 1);
    draw_text(86, HUD_Y1, "NAVES", COL_YELLOW, 1);
    draw_text(2, HUD_Y2, "COMB", COL_YELLOW, 1);
    hud_last_score = hud_last_sector = hud_last_lives = -1;
    hud_last_fuelw = hud_last_msg = -1;
}

static void hud_num(int x, int y, int val, int digits, int *last)
{
    if (val == *last)
        return;
    *last = val;
    rect_fast(x, y, digits * 4 - 1, 5, COL_BLUE);
    draw_num(x, y, val, digits, COL_YELLOW);
}

static void draw_hud(void)
{
    hud_num(26, HUD_Y1, score, 5, &hud_last_score);
    hud_num(72, HUD_Y1, sector, 2, &hud_last_sector);
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(106, HUD_Y1, 20, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++)
            rect_fast(106 + hud_i * 4, HUD_Y1 + 1, 3, 3, COL_YELLOW);
    }
    hud_fuel_w = fuel / FUEL_DIV;
    if (hud_fuel_w > FUEL_BAR_W) hud_fuel_w = FUEL_BAR_W;
    if (hud_fuel_w < 0) hud_fuel_w = 0;
    if (hud_fuel_w != hud_last_fuelw) {
        hud_last_fuelw = hud_fuel_w;
        rect_fast(FUEL_X, HUD_Y2, FUEL_BAR_W, 5, COL_GREEN);
        rect_fast(FUEL_X, HUD_Y2, hud_fuel_w, 5,
                  fuel < FUEL_LOW ? COL_RED : COL_YELLOW);
    }
#ifndef GR_MODE
    hud_i = fuel <= 0 ? 3 : (fuel < FUEL_LOW ? 2 :
            (msg_frames > 0 ? 1 : 0));
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(2, 17, 120, 5, COL_BLUE);
        if (hud_i == 3)
            draw_text(2, 17, "SEM COMBUSTIVEL!", COL_RED, 1);
        else if (hud_i == 2)
            draw_text(2, 17, "COMBUSTIVEL BAIXO", COL_RED, 1);
        else if (hud_i == 1) {
            draw_text(2, 17, "NIVEL", COL_GREEN, 1);
            draw_num(24, 17, sector, 2, COL_YELLOW);
            draw_text(36, 17, "BONUS 500", COL_GREEN, 1);
        }
    }
#endif
}

/* ---------------- entidades ---------------- */
static int ent_i, ent_j, ent_k;

static void clear_entities(void)
{
    for (ent_i = 0; ent_i < 5; ent_i++)
        bul_alive[ent_i] = en_alive[ent_i] = 0;
    boom_t = 0;
    n_bullets = 0;
}

static void add_boom(int x, int y)
{
    boom_x = x;
    boom_y = y;
    boom_t = 12;
}

static int mid_y(int x)
{
    if (x < 0) x = 0;
    if (x > 127) x = 127;
    return (ceil_y[x] + ground_y[x]) / 2;
}

/* coletavel flutuando no meio da caverna */
static void place_pickup(int i, int x, int type)
{
    pick_x[i] = x;
    pick_type[i] = type;
    pick_alive[i] = 1;
    pick_y[i] = mid_y(x + 5) - 5;
}

static void spawn_pickup_right(void)
{
    ent_i = find_slot(pick_alive, MAX_PICKUPS);
    if (ent_i < 0)
        return;
    spawn_count++;
    place_pickup(ent_i, 118,
                 spawn_count % 3 == 0 ? PICK_FUEL : PICK_GEM);
}

static void spawn_obstacle_right(void)
{
    ent_i = find_slot(obs_alive, MAX_OBSTACLES);
    if (ent_i < 0)
        return;
    obs_spawn_count++;
    obs_kind[ent_i] = obs_spawn_count % 3;
    obs_x[ent_i] = 120;
    ent_k = ground_y[124] - ceil_y[124];       /* altura livre */
    if (obs_kind[ent_i] == OBS_BOULDER) {
        obs_h[ent_i] = 10;
        obs_y[ent_i] = mid_y(124) - 5;
    } else {
#ifdef GR_MODE
        obs_h[ent_i] = 10 + rnd(7);
        ent_j = ent_k - 18;
#else
        obs_h[ent_i] = 20 + rnd(16);
        ent_j = ent_k - 34;
#endif
        if (obs_h[ent_i] > ent_j) obs_h[ent_i] = ent_j;
        if (obs_h[ent_i] < 8)
            return;                 /* caverna estreita demais */
        obs_y[ent_i] = obs_kind[ent_i] == OBS_CEIL ?
            ceil_y[124] : ground_y[124] - obs_h[ent_i];
    }
    obs_alive[ent_i] = 1;
}

static void spawn_enemy(void)
{
    ent_i = find_slot(en_alive, MAX_ENEMIES);
    if (ent_i < 0)
        return;
    en_x[ent_i] = 116;
    en_base_y[ent_i] = mid_y(120) - 11 + rnd(16);
    if (en_base_y[ent_i] < HUD_H + 4)
        en_base_y[ent_i] = HUD_H + 4;
    en_y[ent_i] = en_base_y[ent_i];
    en_phase[ent_i] = rnd(32);
    en_alive[ent_i] = 1;
}

static void collect_pickups(void)
{
    for (ent_i = 0; ent_i < MAX_PICKUPS; ent_i++)
        if (pick_alive[ent_i] &&
            overlap(ship_x, ship_y, SHIP_W, SHIP_H,
                    pick_x[ent_i], pick_y[ent_i], 10, 10)) {
            pick_alive[ent_i] = 0;
            restore_bg_rect(pick_x[ent_i], pick_y[ent_i],
                            10, 10, -1);
            if (pick_type[ent_i] == PICK_FUEL) {
                fuel_collected++;
                fuel += FUEL_PICKUP;
                if (fuel > FUEL_MAX) fuel = FUEL_MAX;
                add_score(50);
                sfx_start(4);
            } else {
                treasures_collected++;
                add_score(200);
                sfx_start(2);
            }
            add_boom(pick_x[ent_i] + 5, pick_y[ent_i] + 5);
        }
}

static void destroy_obstacle(int i)
{
    obs_alive[i] = 0;
    obstacles_destroyed++;
    restore_bg_rect(obs_x[i], obs_y[i], obs_w(i), obs_h[i], -1);
    add_boom(obs_x[i] + 4, obs_y[i] + obs_h[i] / 2);
    add_score(50);
    sfx_start(3);
}

static void destroy_enemy(int i)
{
    en_alive[i] = 0;
    enemies_destroyed++;
    add_boom(en_x[i] + 6, en_y[i] + 3);
    add_score(100);
    sfx_start(3);
}

/* apaga os sprites moveis restaurando o fundo */
static int ship_drawn;

static void erase_dynamics(void)
{
    if (ship_drawn) {
        restore_bg_rect(ship_x - 3, ship_y, SHIP_W + 3, SHIP_H, -1);
        ship_drawn = 0;
    }
    for (ent_i = 0; ent_i < MAX_BULLETS; ent_i++)
        if (bul_alive[ent_i])
            restore_bg_rect(bul_x[ent_i], bul_y[ent_i], 5, 2, -1);
    for (ent_i = 0; ent_i < MAX_PICKUPS; ent_i++)
        if (pick_alive[ent_i])
            restore_bg_rect(pick_x[ent_i], pick_y[ent_i],
                            10, 10, -1);
    for (ent_i = 0; ent_i < MAX_OBSTACLES; ent_i++)
        if (obs_alive[ent_i])
            restore_bg_rect(obs_x[ent_i], obs_y[ent_i],
                            obs_w(ent_i), obs_h[ent_i], -1);
    for (ent_i = 0; ent_i < MAX_ENEMIES; ent_i++)
        if (en_alive[ent_i])
            restore_bg_rect(en_x[ent_i], en_y[ent_i], 12, 6, -1);
    if (boom_t > 0)
        restore_bg_rect(boom_x - 8, boom_y - 6, 16, 12, -1);
}

static void draw_dynamics(void)
{
    if (boom_t > 0) {
        ent_k = 12 - boom_t;
        rect_fast(boom_x - 2 - ent_k / 2, boom_y - 1 - ent_k / 4,
                  4 + ent_k, 3 + ent_k / 2, COL_RED);
        rect_fast(boom_x - 1, boom_y - 1, 3, 3, COL_YELLOW);
    }
    for (ent_i = 0; ent_i < MAX_PICKUPS; ent_i++)
        if (pick_alive[ent_i])
            draw_pickup(ent_i);
    for (ent_i = 0; ent_i < MAX_OBSTACLES; ent_i++)
        if (obs_alive[ent_i])
            draw_obstacle(ent_i);
    for (ent_i = 0; ent_i < MAX_ENEMIES; ent_i++)
        if (en_alive[ent_i])
            draw_enemy(ent_i);
    for (ent_i = 0; ent_i < MAX_BULLETS; ent_i++)
        if (bul_alive[ent_i]) {
            rect_fast(bul_x[ent_i], bul_y[ent_i], 4, 2, COL_YELLOW);
            rect_fast(bul_x[ent_i] + 4, bul_y[ent_i], 1, 2, COL_RED);
        }
    if (invuln_frames <= 0 || (frame_no & 4)) {
        draw_ship(ship_x, ship_y);
        ship_drawn = 1;
    }
}

/* um passo de rolagem: 4 px */
static int sc_i;

static void scroll_step(void)
{
    scroll_vram_left();
    for (sc_i = 0; sc_i < 124; sc_i++) {
        ceil_y[sc_i] = ceil_y[sc_i + 4];
        ground_y[sc_i] = ground_y[sc_i + 4];
    }
    gen_columns(124, 4);
    restore_bg_rect(124, HUD_H, 4, SCREEN_H - HUD_H, -1);
    if (rnd(3) == 0) {                         /* cristal novo */
        sc_i = 124 + rnd(4);
        if (rnd(2) && ceil_y[sc_i] > HUD_H + 3)
            plot(sc_i, HUD_H + 1 + rnd(ceil_y[sc_i] - HUD_H - 2),
                 COL_YELLOW);
        else if (ground_y[sc_i] < SCREEN_H - 3)
            plot(sc_i, ground_y[sc_i] + 2 +
                 rnd(SCREEN_H - ground_y[sc_i] - 3), COL_RED);
    }
    for (sc_i = 0; sc_i < MAX_PICKUPS; sc_i++)
        if (pick_alive[sc_i]) {
            pick_x[sc_i] -= 4;
            if (pick_x[sc_i] + 10 <= 0)
                pick_alive[sc_i] = 0;
            else
                pick_y[sc_i] = mid_y(pick_x[sc_i] + 5) - 5;
        }
    for (sc_i = 0; sc_i < MAX_OBSTACLES; sc_i++)
        if (obs_alive[sc_i]) {
            obs_x[sc_i] -= 4;
            if (obs_x[sc_i] + obs_w(sc_i) <= 0)
                obs_alive[sc_i] = 0;
            else if (obs_kind[sc_i] == OBS_CEIL)
                obs_y[sc_i] = ceil_y[obs_x[sc_i] + 4 < 128 ?
                                     obs_x[sc_i] + 4 : 127];
            else if (obs_kind[sc_i] == OBS_FLOOR)
                obs_y[sc_i] = ground_y[obs_x[sc_i] + 4 < 128 ?
                                       obs_x[sc_i] + 4 : 127]
                              - obs_h[sc_i];
        }
    if (boom_t > 0)
        boom_x -= 4;
    distance += 4;
    sector_dist += 4;
    next_pick_in -= 4;
    if (next_pick_in <= 0) {
        spawn_pickup_right();
        next_pick_in = 140 + rnd(60);
    }
    next_obs_in -= 4;
    if (next_obs_in <= 0) {
        spawn_obstacle_right();
        next_obs_in = 110 + rnd(60);
    }
}

/* ---------------- uma vida ---------------- */
static int pl_input, pl_dt, pl_step, pl_i, pl_j;
static int pl_dx, pl_speed8;

static int ship_hits_world(void)
{
    for (pl_i = ship_x + 2; pl_i < ship_x + 12; pl_i++)
        if (pl_i >= 0 && pl_i < 128 &&
            (ship_y <= ceil_y[pl_i] ||
             ship_y + SHIP_H >= ground_y[pl_i]))
            return 1;               /* parede: fatal sempre */
    if (invuln_frames > 0)
        return 0;
    for (pl_i = 0; pl_i < MAX_OBSTACLES; pl_i++)
        if (obs_alive[pl_i] &&
            overlap(ship_x + 2, ship_y + 1, 10, 6,
                    obs_x[pl_i], obs_y[pl_i],
                    obs_w(pl_i), obs_h[pl_i]))
            return 1;
    for (pl_i = 0; pl_i < MAX_ENEMIES; pl_i++)
        if (en_alive[pl_i] &&
            overlap(ship_x + 2, ship_y + 1, 10, 6,
                    en_x[pl_i], en_y[pl_i], 12, 6))
            return 1;
    return 0;
}

static int bc_i, bc_j;

static void bullet_collisions(void)
{
    for (bc_i = 0; bc_i < MAX_BULLETS; bc_i++) {
        if (!bul_alive[bc_i])
            continue;
        for (bc_j = 0; bc_j < MAX_OBSTACLES && bul_alive[bc_i];
             bc_j++)
            if (obs_alive[bc_j] &&
                overlap(bul_x[bc_i], bul_y[bc_i], 5, 2,
                        obs_x[bc_j], obs_y[bc_j],
                        obs_w(bc_j), obs_h[bc_j])) {
                bul_alive[bc_i] = 0;
                destroy_obstacle(bc_j);
            }
        for (bc_j = 0; bc_j < MAX_ENEMIES && bul_alive[bc_i];
             bc_j++)
            if (en_alive[bc_j] &&
                overlap(bul_x[bc_i], bul_y[bc_i], 5, 2,
                        en_x[bc_j], en_y[bc_j], 12, 6)) {
                bul_alive[bc_i] = 0;
                destroy_enemy(bc_j);
            }
        if (bul_alive[bc_i] && bul_x[bc_i] + 4 < 128 &&
            (bul_y[bc_i] <= ceil_y[bul_x[bc_i] + 4] ||
             bul_y[bc_i] + 2 >= ground_y[bul_x[bc_i] + 4]))
            bul_alive[bc_i] = 0;    /* tiro bate na parede */
    }
}

static void death_sequence(void)
{
    crashed++;
    lives--;
    sfx_start(3);
    for (pl_i = 0; pl_i < 36; pl_i++) {
        pl_dt = frame_wait();
        frame_no++;
        restore_bg_rect(ship_x - 8, ship_y - 6, 30, 20, -1);
        pl_j = pl_i / 3;
        if (pl_j > 9) pl_j = 9;
        rect_fast(ship_x + 7 - 3 - pl_j, ship_y + 4 - 2 - pl_j / 2,
                  6 + pl_j * 2, 4 + pl_j, COL_RED);
        rect_fast(ship_x + 4, ship_y + 2, 6, 4, COL_YELLOW);
        sfx_tick(pl_dt, 0);
        (void)read_input();
    }
    sound_off();
}

/* devolve sempre ao morrer; quem chama decide renascer ou
 * encerrar conforme as vidas */
static void play_life(void)
{
    clear_entities();
    ship_x16 = 18 << 4;
    ship_y16 = SHIP_START_Y << 4;
    ship_vy16 = 0;
    ship_x = 18;
    ship_y = SHIP_START_Y;
    ship_drawn = 0;
    fire_cool = 0;
    draw_hud_frame();
    draw_scene();
    draw_hud();

    for (;;) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        erase_dynamics();

        /* combustivel drena o tempo todo */
        fuel -= pl_dt;
        if (sector >= 5)
            fuel -= pl_dt;
        if (fuel <= 0) {
            fuel = 0;
            out_of_fuel = 1;
        } else
            out_of_fuel = 0;
        if (fuel > 0 && fuel < FUEL_LOW && (frame_no % 24) == 0)
            sfx_start(5);
        if (invuln_frames > 0)
            invuln_frames -= pl_dt;
        if (msg_frames > 0)
            msg_frames -= pl_dt;
        if (fire_cool > 0) fire_cool -= pl_dt;

        /* voo: gravidade sempre, empuxo so com combustivel */
        pl_dx = 0;
        if (pl_input & MOVE_LEFT) pl_dx -= 32;
        if (pl_input & MOVE_RIGHT) pl_dx += 32;
        ship_vy16 += GRAVITY * pl_dt;
        if (!out_of_fuel && (pl_input & MOVE_UP))
            ship_vy16 -= THRUST * pl_dt;
        if (pl_input & MOVE_DOWN)
            ship_vy16 += DOWN_ACC * pl_dt;
        if (ship_vy16 < VY_UP_CAP) ship_vy16 = VY_UP_CAP;
        pl_j = (pl_input & MOVE_DOWN) ? VY_DOWN_CAP : VY_FALL_CAP;
        if (ship_vy16 > pl_j) ship_vy16 = pl_j;
        ship_x16 += pl_dx * pl_dt;
        ship_y16 += ship_vy16 * pl_dt;
        if (ship_x16 < 4 << 4) ship_x16 = 4 << 4;
        if (ship_x16 > 104 << 4) ship_x16 = 104 << 4;
        if (ship_y16 < (HUD_H + 2) << 4)
            ship_y16 = (HUD_H + 2) << 4;
        if (ship_y16 > (SCREEN_H - SHIP_H) << 4)
            ship_y16 = (SCREEN_H - SHIP_H) << 4;
        ship_x = ship_x16 >> 4;
        ship_y = ship_y16 >> 4;
        collect_pickups();

        /* tiro reto para a frente */
        if ((pl_input & MOVE_FIRE) && fire_cool <= 0 &&
            (pl_i = find_slot(bul_alive, MAX_BULLETS)) >= 0) {
            bul_alive[pl_i] = 1;
            bul_x[pl_i] = ship_x + SHIP_W;
            bul_y[pl_i] = ship_y + 3;
            fire_cool = 5;
            shots_fired++;
            sfx_start(1);
        }

        /* projeteis e morcegos */
        for (pl_step = 0; pl_step < pl_dt; pl_step++) {
            for (pl_i = 0; pl_i < MAX_BULLETS; pl_i++)
                if (bul_alive[pl_i]) {
                    bul_x[pl_i] += 5;
                    if (bul_x[pl_i] > 126)
                        bul_alive[pl_i] = 0;
                }
            bullet_collisions();
            for (pl_i = 0; pl_i < MAX_ENEMIES; pl_i++)
                if (en_alive[pl_i]) {
                    static const int bob[8] =
                        { 0, 1, 2, 1, 0, -1, -2, -1 };
                    en_x[pl_i] -= 2;
                    en_phase[pl_i]++;
#ifdef GR_MODE
                    en_y[pl_i] = en_base_y[pl_i] +
                                 bob[(en_phase[pl_i] >> 2) & 7];
#else
                    en_y[pl_i] = en_base_y[pl_i] +
                                 bob[(en_phase[pl_i] >> 2) & 7] * 2;
#endif
                    if (en_x[pl_i] < -12)
                        en_alive[pl_i] = 0;
                }
        }
        if (boom_t > 0)
            boom_t -= pl_dt;

        /* nascimentos */
        next_enemy_in -= pl_dt;
        if (next_enemy_in <= 0) {
            spawn_enemy();
            pl_i = 130 - sector * 10;
            if (pl_i < 60) pl_i = 60;
            next_enemy_in = pl_i + rnd(60);
        }

        /* rolagem da caverna */
        pl_speed8 = 8 + sector_cap() * 2;
        scroll_acc += pl_dt * pl_speed8;
        while (scroll_acc >= 24) {
            scroll_acc -= 24;
            scroll_step();
        }
        if (sector_dist >= SECTOR_LEN) {
            sector_dist -= SECTOR_LEN;
            sector++;
            fuel += 200;
            if (fuel > FUEL_MAX) fuel = FUEL_MAX;
            msg_frames = 90;
            hud_last_msg = -1;
            add_score(500);
            sfx_start(6);
        }

        collect_pickups();
        n_bullets = 0;
        for (pl_i = 0; pl_i < MAX_BULLETS; pl_i++)
            if (bul_alive[pl_i]) n_bullets++;

        if (ship_hits_world()) {
            draw_dynamics();
            death_sequence();
            return;
        }
        draw_dynamics();
        draw_hud();
        sfx_tick(pl_dt, !out_of_fuel);
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;

/* espera M/espaco (teclado) ou fogo (joystick); devolve 1 se
 * foi o fogo sozinho. control_joystick_mode deve estar 0. */
static int wait_fire(void)
{
    scr_prev = 0xFFFF;
    for (;;) {
        scr_input = read_input();
        if ((input_fire_joy || input_fire_key) &&
            !(scr_prev & MOVE_FIRE))
            return input_fire_joy && !input_fire_key;
        scr_prev = scr_input;
        frame_wait();
        frame_no++;
    }
}

static void title_screen(void)
{
    control_joystick_mode = 0;  /* titulo ouve teclado e fogo */
    sector = 1;
    gen_terrain();
    for (scr_i = 0; scr_i < MAX_PICKUPS; scr_i++)
        pick_alive[scr_i] = 0;
    for (scr_i = 0; scr_i < MAX_OBSTACLES; scr_i++)
        obs_alive[scr_i] = 0;
    for (scr_i = 0; scr_i < MAX_ENEMIES; scr_i++)
        en_alive[scr_i] = 0;
    place_pickup(0, 72, PICK_FUEL);
    place_pickup(1, 104, PICK_GEM);
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_scene();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "CAVERNS", COL_YELLOW, 2);
    draw_text_c(12, "OF VENUS", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    rect_fast(0, 24, 128, 9, COL_BLUE);
    draw_text_c(26, "COLETE TESOUROS E COMBUSTIVEL", COL_YELLOW, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    ship_x = 18; ship_y = 38;
    en_x[0] = 92; en_y[0] = 34;
#else
    rect_fast(0, 0, 128, 46, COL_BLUE);
    draw_text_c(3, "CAVERNS", COL_YELLOW, 3);
    draw_text_c(21, "OF VENUS", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    rect_fast(0, 166, 128, 26, COL_BLUE);
    draw_text_c(168, "COLETE TESOUROS E COMBUSTIVEL", COL_YELLOW, 1);
    draw_text_c(176, "Q SOBE A DESCE OP M ATIRA", COL_GREEN, 1);
    draw_text_c(184, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    ship_x = 18; ship_y = 98;
    en_x[0] = 92; en_y[0] = 86;
#endif
    draw_pickup(0);
    draw_pickup(1);
    draw_enemy(0);
    draw_ship(ship_x, ship_y);
    control_joystick_mode = wait_fire();
    sound_off();
}

static void game_over_screen(void)
{
    control_joystick_mode = 0;
#ifdef GR_MODE
    rect_fast(14, 10, 100, 46, COL_GREEN);
    rect_fast(16, 12, 96, 42, COL_BLUE);
    draw_text_c(15, "FIM DE JOGO", COL_YELLOW, 1);
    draw_text(30, 24, "PONTOS", COL_GREEN, 1);
    draw_num(58, 24, score, 5, COL_YELLOW);
    draw_text(30, 31, "RECORDE", COL_GREEN, 1);
    draw_num(58, 31, hi_score, 5, COL_YELLOW);
    draw_text(30, 38, "NIVEL", COL_GREEN, 1);
    draw_num(58, 38, sector, 2, COL_YELLOW);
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
    draw_num(58, 114, sector, 2, COL_YELLOW);
    draw_text_c(124, "FOGO VOLTA", COL_GREEN, 1);
#endif
    (void)wait_fire();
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
        sector = 1;
        distance = 0;
        sector_dist = 0;
        scroll_acc = 0;
        crashed = 0;
        treasures_collected = 0;
        fuel_collected = 0;
        obstacles_destroyed = 0;
        enemies_destroyed = 0;
        shots_fired = 0;
        fuel = FUEL_START;
        out_of_fuel = 0;
        next_extra = 10000;
        gen_terrain();
        for (gm_i = 0; gm_i < MAX_PICKUPS; gm_i++)
            pick_alive[gm_i] = 0;
        for (gm_i = 0; gm_i < MAX_OBSTACLES; gm_i++)
            obs_alive[gm_i] = 0;
        place_pickup(0, 72, PICK_FUEL);
        place_pickup(1, 104, PICK_GEM);
        spawn_count = 2;
        obs_spawn_count = 0;
        next_pick_in = 80;
        next_obs_in = 100;
        next_enemy_in = 130;
        invuln_frames = 40;
        mirror_score();
        while (lives > 0) {
            play_life();
            if (lives > 0) {
                if (fuel < 450)
                    fuel = 450;
                invuln_frames = 70;
            }
        }
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
