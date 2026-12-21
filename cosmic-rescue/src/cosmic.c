/*
 * COSMIC RESCUE MC-1000 - conversao para o CCE MC-1000
 * ----------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo, segunda
 * sequencia. Base declarada: o titulo "Cosmic Rescue" do
 * catalogo de software do Dick Smith Electronics VZ-200 e as
 * regras genericas do genero Scramble (nave voando sobre
 * terreno rolante, tiro para a frente, bomba em arco,
 * combustivel que drena e so reabastece destruindo tanques,
 * alvos no solo, foguetes que sobem, setores cada vez mais
 * rapidos e montanhosos). Codigo, desenhos, terreno e sons
 * sao originais, escritos do zero em C (z88dk, alvo
 * +mc1000); nenhum codigo ou grafico do programa do VZ-200
 * (nem de nenhum Scramble) foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: HUD compacto de duas linhas,
 *    terreno e velocidades verticais reescalados, sem a linha
 *    de mensagens do HUD. Regras, controles e sons identicos.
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
 *  - MC6847, VRAM direta em 0x8000, CSS=0: 0=verde
 *    (terreno), 1=amarelo (nave, HUD, tiros), 2=azul (ceu),
 *    3=vermelho (tanques, inimigos, bombas, alertas).
 *  - Rolagem do terreno por deslocamento de bytes da VRAM
 *    (4 px por passo, em assembly): o terreno e os alvos do
 *    solo ja desenhados andam junto; so as 4 colunas novas
 *    da direita sao geradas e desenhadas. Sprites moveis
 *    (nave, tiros, bombas, cacas, foguetes) sao apagados
 *    restaurando o fundo (ceu/terreno/alvo) e redesenhados
 *    so na posicao nova -- sem apagar a tela toda.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (direcoes voam, fogo atira E
 *    bombardeia, pois o joystick tem um botao so);
 *    M/espaco = teclado (Q/A sobe/desce, O/P lados,
 *    M atira, espaco bombardeia). Sem isso Q (mesmo ponto
 *    do "baixo" do joystick) cancelaria a subida.
 *
 * Regras (um jogador):
 *  - A nave voa para a direita sobre terreno montanhoso que
 *    rola sem parar; encostar no terreno, num alvo, num
 *    caca ou num foguete destroi a nave (3 iniciais, extra
 *    a cada 10000). Ao renascer, alguns segundos de
 *    invulnerabilidade piscando.
 *  - Tiro reto para a frente e bomba que cai em arco para a
 *    frente (explosao com raio de dano). Alvos do solo:
 *    tanque de combustivel (50 pts e +280 de combustivel),
 *    lancador de foguetes (100; lanca foguetes que sobem
 *    perseguindo a nave, 50 se abatidos) e cupula (150).
 *    Cacas inimigos cruzam o ceu (100).
 *  - O combustivel drena o tempo todo; zerado, a nave perde
 *    sustentacao e cai (so volta se uma bomba ja lancada
 *    destruir um tanque a tempo).
 *  - Cada setor tem 1024 px de voo: ao completar, bonus de
 *    500 e +200 de combustivel; os setores seguintes rolam
 *    mais rapido, com montanhas mais altas, mais cacas e
 *    drenagem de combustivel maior.
 */

#include <stdint.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16
#define MOVE_BOMB  32

#define COL_GREEN   0           /* terreno */
#define COL_YELLOW  1           /* nave, HUD, tiros */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* tanques, inimigos, alertas */

#define SHIP_W      14
#define SHIP_H      8
#define FUEL_MAX    999
#define FUEL_START  700
#define FUEL_TANK   280
#define FUEL_LOW    180
#define SECTOR_LEN  1024
#define MAX_BULLETS 4
#define MAX_BOMBS   2
#define MAX_ENEMIES 3
#define MAX_TARGETS 5
#define MAX_MISSILES 3
#define TGT_FUEL    1
#define TGT_ROCKET  2
#define TGT_DOME    3
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define GROUND_TOP  44          /* montanha mais alta (y menor) */
#define GROUND_MAX  60
#define GROUND_START 52
#define GROUND_SLOPE16 4        /* 0,25 px por coluna */
#define SHIP_DY16   24          /* 1,5 px por quadro */
#define SHIP_START_Y 22
#define BOMB_GRAV_EVERY 3
#define BOMB_VY_CAP 3
#define MISSILE_VY  2
#define FUEL_BAR_W  48
#define FUEL_DIV    21
#define BANNER_Y    20
#define HUD_Y1      1
#define HUD_Y2      8
#define FUEL_X      18
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define GROUND_TOP  138
#define GROUND_MAX  184
#define GROUND_START 162
#define GROUND_SLOPE16 8        /* 0,5 px por coluna */
#define SHIP_DY16   32          /* 2 px por quadro */
#define SHIP_START_Y 60
#define BOMB_GRAV_EVERY 2
#define BOMB_VY_CAP 6
#define MISSILE_VY  3
#define FUEL_BAR_W  64
#define FUEL_DIV    16
#define BANNER_Y    70
#define HUD_Y1      2
#define HUD_Y2      10
#define FUEL_X      20
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);
static void restore_bg_rect(int x, int y, int w, int h, int skip_tgt);
static void draw_target(int i);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;             /* pixels */
int fuel;
int score;
int lives;
int sector;
int distance;                   /* px voados no total */
int crashed;                    /* naves perdidas */
int targets_destroyed;
int enemies_destroyed;
int shots_fired;
int bombs_dropped;
int n_bullets, n_bombs;
int out_of_fuel;
int tgt_x[MAX_TARGETS], tgt_y[MAX_TARGETS];
int tgt_type[MAX_TARGETS], tgt_alive[MAX_TARGETS];
int en_x[MAX_ENEMIES], en_y[MAX_ENEMIES], en_alive[5];
unsigned char ground_y[128];

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
int ship_x16, ship_y16;
int sector_dist;
static int scroll_acc;          /* oitavos de quadro p/ passo */
static int ground_cur16, ground_tgt, ground_seg_left;
static int invuln_frames;
static int sink_vel;
static int fire_cool, bomb_cool;
static int spawn_count;
static int next_target_in;      /* px ate o proximo alvo */
static int next_enemy_in;       /* quadros ate o proximo caca */
static int msg_kind, msg_frames;/* 1 setor 2 comb. baixo 3 sem comb. */

static int bul_x[MAX_BULLETS], bul_y[MAX_BULLETS], bul_alive[5];
static int bom_x[MAX_BOMBS], bom_y[MAX_BOMBS];
static int bom_vx[MAX_BOMBS], bom_vy[MAX_BOMBS], bom_alive[5];
int en_base_y[MAX_ENEMIES];
static int en_phase[MAX_ENEMIES];
static int tgt_cool[MAX_TARGETS];
static int mis_x[MAX_MISSILES], mis_y[MAX_MISSILES];
static int mis_alive[5];
static int boom_x, boom_y, boom_t;

static int iabs(int v) { return v < 0 ? -v : v; }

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
static int sfx_kind;    /* 1 tiro 2 bomba 3 explosao 4 tanque
                           5 alerta 6 setor/extra 7 foguete */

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

static const int sfx_len[8]  = { 0, 4, 12, 26, 30, 6, 44, 16 };
static const int sfx_base[8] = { 0, 60, 180, 560, 270, 760, 270, 420 };
static const int sfx_step[8] = { 0, 22, 45, -14, -5, 0, -4, -18 };
static const int sfx_vol[8]  = { 0, 8, 7, 12, 10, 8, 11, 6 };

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
static int input_bomb_key;      /* espaco */
static int ri_input;
static unsigned char ri_y1;
static const unsigned char *ri_kp;

static int read_input(void)
{
    static const unsigned char keys[12] = {
        0x7F, 0x02, MOVE_LEFT,      /* O */
        0xFE, 0x04, MOVE_RIGHT,     /* P */
        0xDF, 0x02, MOVE_FIRE,      /* M */
        0xEF, 0x08, MOVE_BOMB       /* espaco */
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
    input_bomb_key = 0;
    for (ri_kp = keys; ri_kp < keys + 12; ri_kp += 3)
        if (scan_line(ri_kp[0]) & ri_kp[1]) {
            if (control_joystick_mode &&
                (ri_kp[2] == MOVE_FIRE || ri_kp[2] == MOVE_BOMB ||
                 ri_kp[2] == MOVE_LEFT || ri_kp[2] == MOVE_RIGHT))
                continue;   /* no joystick, so a alavanca voa */
            ri_input |= ri_kp[2];
            if (ri_kp[2] == MOVE_FIRE)
                input_fire_key = 1;
            if (ri_kp[2] == MOVE_BOMB)
                input_bomb_key = 1;
        }
    if (input_fire_joy) {
        ri_input |= MOVE_FIRE;
        if (control_joystick_mode)
            ri_input |= MOVE_BOMB;  /* um botao: atira e bombardeia */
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

/* ---------------- terreno ----------------
 * ground_y[x] = y da superficie na coluna x. O perfil anda
 * em direcao a uma altura-alvo sorteada a cada trecho, com
 * inclinacao limitada; a cada passo de rolagem as colunas
 * andam 4 px e 4 novas nascem na direita. */
static int gt_i, gt_top;

static int ground_top_limit(void)
{
    /* nao usar gt_i aqui: e o contador de gen_columns */
#ifdef GR_MODE
    return GROUND_TOP - (sector - 1 > 4 ? 4 : sector - 1) * 2;
#else
    return GROUND_TOP - (sector - 1 > 4 ? 4 : sector - 1) * 4;
#endif
}

static void gen_columns(int x0, int n)
{
    for (gt_i = 0; gt_i < n; gt_i++) {
        if (--ground_seg_left <= 0) {
            gt_top = ground_top_limit();
            ground_tgt = gt_top + rnd(GROUND_MAX - gt_top + 1);
            ground_seg_left = 24 + rnd(40);
        }
        if (ground_cur16 < ground_tgt << 4) {
            ground_cur16 += GROUND_SLOPE16;
            if (ground_cur16 > ground_tgt << 4)
                ground_cur16 = ground_tgt << 4;
        } else if (ground_cur16 > ground_tgt << 4) {
            ground_cur16 -= GROUND_SLOPE16;
            if (ground_cur16 < ground_tgt << 4)
                ground_cur16 = ground_tgt << 4;
        }
        ground_y[x0 + gt_i] = (unsigned char)(ground_cur16 >> 4);
    }
}

static void gen_terrain(void)
{
    ground_cur16 = GROUND_START << 4;
    ground_tgt = GROUND_START;
    ground_seg_left = 16;
    gen_columns(0, 128);
}

/* desenha o fundo (ceu/terreno) de um retangulo, restaurando
 * tambem qualquer alvo do solo que ele cubra (menos o alvo
 * skip_tgt, usado ao apagar o proprio alvo destruido) */
static int rb_x, rb_y, rb_w, rb_h, rb_i, rb_gy, rb_top, rb_bot;
static int rb_sky_only;

static int tgt_h(int i)
{
    return tgt_type[i] == TGT_ROCKET ? 9 :
           tgt_type[i] == TGT_FUEL ? 8 : 7;
}

static void restore_bg_rect(int x, int y, int w, int h, int skip_tgt)
{
    rb_x = x; rb_y = y; rb_w = w; rb_h = h;
    if (rb_y < HUD_H) { rb_h -= HUD_H - rb_y; rb_y = HUD_H; }
    if (rb_y + rb_h > SCREEN_H) rb_h = SCREEN_H - rb_y;
    if (rb_h <= 0 || rb_w <= 0)
        return;
    /* caminho rapido: retangulo todo no ceu e sem alvo embaixo */
    rb_sky_only = 1;
    for (rb_i = 0; rb_i < rb_w; rb_i++) {
        rb_x = x + rb_i;
        if (rb_x >= 0 && rb_x < 128 && rb_y + rb_h > ground_y[rb_x])
            rb_sky_only = 0;
    }
    for (rb_i = 0; rb_i < MAX_TARGETS; rb_i++)
        if (rb_i != skip_tgt && tgt_alive[rb_i] &&
            overlap(x, y, w, h, tgt_x[rb_i], tgt_y[rb_i], 10,
                    tgt_h(rb_i)))
            rb_sky_only = 0;
    if (rb_sky_only) {
        rect_fast(x, rb_y, w, rb_h, COL_BLUE);
        return;
    }
    for (rb_i = 0; rb_i < w; rb_i++) {
        rb_x = x + rb_i;
        if (rb_x < 0 || rb_x >= 128)
            continue;
        rb_gy = ground_y[rb_x];
        rb_top = rb_y;
        rb_bot = rb_y + rb_h;
        if (rb_top < rb_gy) {
            rect_fast(rb_x, rb_top, 1,
                      (rb_bot < rb_gy ? rb_bot : rb_gy) - rb_top,
                      COL_BLUE);
        }
        if (rb_bot > rb_gy) {
            if (rb_top <= rb_gy)
                plot(rb_x, rb_gy, COL_YELLOW);
            rb_top = rb_top > rb_gy + 1 ? rb_top : rb_gy + 1;
            if (rb_bot > rb_top)
                rect_fast(rb_x, rb_top, 1, rb_bot - rb_top,
                          COL_GREEN);
        }
    }
    for (rb_i = 0; rb_i < MAX_TARGETS; rb_i++)
        if (rb_i != skip_tgt && tgt_alive[rb_i] &&
            overlap(x, y, w, h, tgt_x[rb_i], tgt_y[rb_i], 10,
                    tgt_h(rb_i)))
            draw_target(rb_i);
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
    0,0,3,3,COL_RED, 2,3,9,3,COL_YELLOW, 11,4,3,1,COL_YELLOW,
    6,1,4,2,COL_BLUE, 4,6,5,2,COL_RED, 0,0,0,0,0
};
static const signed char fuel_rects[] = {
    0,2,10,6,COL_RED, 3,0,4,2,COL_YELLOW, 0,0,0,0,0
};
static const signed char rocket_rects[] = {
    0,6,10,3,COL_YELLOW, 4,1,3,6,COL_RED, 5,0,1,1,COL_YELLOW,
    2,5,2,2,COL_RED, 7,5,2,2,COL_RED, 0,0,0,0,0
};
static const signed char dome_rects[] = {
    2,0,6,2,COL_RED, 0,2,10,5,COL_RED, 4,4,3,3,COL_YELLOW,
    0,0,0,0,0
};
static const signed char enemy_rects[] = {
    3,0,6,2,COL_RED, 0,2,12,3,COL_YELLOW, 2,3,1,1,COL_BLUE,
    5,3,1,1,COL_BLUE, 8,3,1,1,COL_BLUE, 4,5,4,1,COL_RED,
    0,0,0,0,0
};

static void draw_ship(int x, int y)
{
    draw_rects(ship_rects, x, y);
    if (frame_no & 1)                          /* chama */
        rect_fast(x - 3, y + 4, 3, 1, COL_RED);
    else
        rect_fast(x - 2, y + 4, 2, 1, COL_YELLOW);
}

static void draw_target(int i)
{
    draw_rects(tgt_type[i] == TGT_FUEL ? fuel_rects :
               tgt_type[i] == TGT_ROCKET ? rocket_rects : dome_rects,
               tgt_x[i], tgt_y[i]);
    if (tgt_type[i] == TGT_FUEL)
        draw_text(tgt_x[i] + 3, tgt_y[i] + 3, "F", COL_YELLOW, 1);
}

static void draw_enemy(int i)
{
    draw_rects(enemy_rects, en_x[i], en_y[i]);
}

static int ds_x, ds_i;

static void draw_scene(void)
{
    rect_fast(0, HUD_H, 128, SCREEN_H - HUD_H, COL_BLUE);
    rng_state ^= 0x5A5AU;
    for (ds_i = 0; ds_i < 36; ds_i++) {
        ds_x = rnd(128);
        plot(ds_x, HUD_H + 2 + rnd(ground_y[ds_x] - HUD_H - 4 > 4 ?
             ground_y[ds_x] - HUD_H - 4 : 4), COL_YELLOW);
    }
    for (ds_x = 0; ds_x < 128; ds_x++) {
        rect_fast(ds_x, ground_y[ds_x] + 1, 1,
                  SCREEN_H - ground_y[ds_x] - 1, COL_GREEN);
        plot(ds_x, ground_y[ds_x], COL_YELLOW);
    }
    for (ds_i = 0; ds_i < MAX_TARGETS; ds_i++)
        if (tgt_alive[ds_i])
            draw_target(ds_i);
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
    draw_text(52, HUD_Y1, "SETOR", COL_YELLOW, 1);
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
            draw_text(2, 17, "SETOR", COL_GREEN, 1);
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
        bul_alive[ent_i] = bom_alive[ent_i] = en_alive[ent_i] =
            mis_alive[ent_i] = 0;
    boom_t = 0;
    n_bullets = n_bombs = 0;
}

static void add_boom(int x, int y)
{
    boom_x = x;
    boom_y = y;
    boom_t = 12;
}

/* coloca um alvo no solo achatando o terreno sob ele */
static void place_target(int i, int x, int type)
{
    tgt_x[i] = x;
    tgt_type[i] = type;
    tgt_alive[i] = 1;
    tgt_cool[i] = 50;
    ent_k = ground_y[x];
    for (ent_j = x; ent_j < x + 10 && ent_j < 128; ent_j++)
        ground_y[ent_j] = (unsigned char)ent_k;
    tgt_y[i] = ent_k - tgt_h(i);
}

static void spawn_target_right(void)
{
    ent_i = find_slot(tgt_alive, MAX_TARGETS);
    if (ent_i < 0)
        return;
    spawn_count++;
    ent_j = (spawn_count % 3 == 0 || rnd(4) == 0) ?
            TGT_FUEL : (rnd(2) ? TGT_ROCKET : TGT_DOME);
    place_target(ent_i, 118, ent_j);
    ground_cur16 = ground_y[118] << 4;
    restore_bg_rect(118, HUD_H, 10, SCREEN_H - HUD_H, ent_i);
    draw_target(ent_i);
}

static void spawn_enemy(void)
{
    ent_i = find_slot(en_alive, MAX_ENEMIES);
    if (ent_i < 0)
        return;
    ent_k = GROUND_TOP - HUD_H - 30;
    if (ent_k < 8) ent_k = 8;
    en_x[ent_i] = 116;
    en_base_y[ent_i] = HUD_H + 6 + rnd(ent_k);
    en_y[ent_i] = en_base_y[ent_i];
    en_phase[ent_i] = rnd(32);
    en_alive[ent_i] = 1;
}

static void destroy_target(int i)
{
    tgt_alive[i] = 0;
    targets_destroyed++;
    restore_bg_rect(tgt_x[i], tgt_y[i], 10, tgt_h(i), i);
    add_boom(tgt_x[i] + 5, tgt_y[i] + 4);
    if (tgt_type[i] == TGT_FUEL) {
        fuel += FUEL_TANK;
        if (fuel > FUEL_MAX) fuel = FUEL_MAX;
    }
    add_score(tgt_type[i] == TGT_FUEL ? 50 :
              tgt_type[i] == TGT_ROCKET ? 100 : 150);
    sfx_start(tgt_type[i] == TGT_FUEL ? 4 : 3);
}

static void destroy_enemy(int i)
{
    en_alive[i] = 0;
    enemies_destroyed++;
    add_boom(en_x[i] + 6, en_y[i] + 3);
    add_score(100);
    sfx_start(3);
}

/* apaga os sprites moveis restaurando o fundo; os alvos do
 * solo ficam (andam com a rolagem da VRAM) */
static int ship_drawn;

static void erase_list(int *xs, int *ys, int *alive, int n,
                       int w, int h)
{
    for (ent_i = 0; ent_i < n; ent_i++)
        if (alive[ent_i])
            restore_bg_rect(xs[ent_i], ys[ent_i], w, h, -1);
}

static void erase_dynamics(void)
{
    if (ship_drawn) {
        restore_bg_rect(ship_x - 3, ship_y, SHIP_W + 3, SHIP_H, -1);
        ship_drawn = 0;
    }
    erase_list(bul_x, bul_y, bul_alive, MAX_BULLETS, 5, 2);
    erase_list(bom_x, bom_y, bom_alive, MAX_BOMBS, 4, 4);
    erase_list(en_x, en_y, en_alive, MAX_ENEMIES, 12, 6);
    erase_list(mis_x, mis_y, mis_alive, MAX_MISSILES, 3, 7);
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
    /* alvos do solo ja estao na VRAM e rolam com ela */
    for (ent_i = 0; ent_i < MAX_ENEMIES; ent_i++)
        if (en_alive[ent_i])
            draw_enemy(ent_i);
    for (ent_i = 0; ent_i < MAX_MISSILES; ent_i++)
        if (mis_alive[ent_i]) {
            rect_fast(mis_x[ent_i], mis_y[ent_i] + 2, 3, 5,
                      COL_YELLOW);
            plot(mis_x[ent_i] + 1, mis_y[ent_i], COL_RED);
            rect_fast(mis_x[ent_i], mis_y[ent_i] + 1, 3, 1, COL_RED);
        }
    for (ent_i = 0; ent_i < MAX_BULLETS; ent_i++)
        if (bul_alive[ent_i]) {
            rect_fast(bul_x[ent_i], bul_y[ent_i], 4, 2, COL_YELLOW);
            rect_fast(bul_x[ent_i] + 4, bul_y[ent_i], 1, 2, COL_RED);
        }
    for (ent_i = 0; ent_i < MAX_BOMBS; ent_i++)
        if (bom_alive[ent_i]) {
            rect_fast(bom_x[ent_i], bom_y[ent_i] + 1, 4, 3, COL_RED);
            rect_fast(bom_x[ent_i] + 1, bom_y[ent_i], 2, 1,
                      COL_YELLOW);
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
    for (sc_i = 0; sc_i < 124; sc_i++)
        ground_y[sc_i] = ground_y[sc_i + 4];
    gen_columns(124, 4);
    restore_bg_rect(124, HUD_H, 4, SCREEN_H - HUD_H, -1);
    if (rnd(5) == 0) {
        sc_i = 124 + rnd(4);
        plot(sc_i, HUD_H + 2 + rnd(ground_y[sc_i] - HUD_H - 4 > 4 ?
             ground_y[sc_i] - HUD_H - 4 : 4), COL_YELLOW);
    }
    for (sc_i = 0; sc_i < MAX_TARGETS; sc_i++)
        if (tgt_alive[sc_i]) {
            tgt_x[sc_i] -= 4;
            if (tgt_x[sc_i] + 10 <= 0)
                tgt_alive[sc_i] = 0;
        }
    if (boom_t > 0)
        boom_x -= 4;
    distance += 4;
    sector_dist += 4;
    next_target_in -= 4;
    if (next_target_in <= 0) {
        spawn_target_right();
        next_target_in = 96 + rnd(48);
    }
}

/* ---------------- uma vida ---------------- */
static int pl_input, pl_dt, pl_step, pl_i, pl_j, pl_dead;
static int pl_dx, pl_dy, pl_speed8;

static int ship_hits_world(void)
{
    for (pl_i = ship_x + 2; pl_i < ship_x + 12; pl_i++)
        if (pl_i >= 0 && pl_i < 128 &&
            ship_y + SHIP_H > ground_y[pl_i])
            return 1;
    if (invuln_frames > 0)
        return 0;
    for (pl_i = 0; pl_i < MAX_TARGETS; pl_i++)
        if (tgt_alive[pl_i] &&
            overlap(ship_x + 2, ship_y + 1, 10, 6,
                    tgt_x[pl_i], tgt_y[pl_i], 10, tgt_h(pl_i)))
            return 1;
    for (pl_i = 0; pl_i < MAX_ENEMIES; pl_i++)
        if (en_alive[pl_i] &&
            overlap(ship_x + 2, ship_y + 1, 10, 6,
                    en_x[pl_i], en_y[pl_i], 12, 6))
            return 1;
    for (pl_i = 0; pl_i < MAX_MISSILES; pl_i++)
        if (mis_alive[pl_i] &&
            overlap(ship_x + 2, ship_y + 1, 10, 6,
                    mis_x[pl_i], mis_y[pl_i], 3, 7))
            return 1;
    return 0;
}

static void bullet_collisions(void)
{
    for (pl_i = 0; pl_i < MAX_BULLETS; pl_i++) {
        if (!bul_alive[pl_i])
            continue;
        for (pl_j = 0; pl_j < MAX_TARGETS && bul_alive[pl_i]; pl_j++)
            if (tgt_alive[pl_j] &&
                overlap(bul_x[pl_i], bul_y[pl_i], 5, 2,
                        tgt_x[pl_j], tgt_y[pl_j], 10, tgt_h(pl_j))) {
                bul_alive[pl_i] = 0;
                destroy_target(pl_j);
            }
        for (pl_j = 0; pl_j < MAX_ENEMIES && bul_alive[pl_i]; pl_j++)
            if (en_alive[pl_j] &&
                overlap(bul_x[pl_i], bul_y[pl_i], 5, 2,
                        en_x[pl_j], en_y[pl_j], 12, 6)) {
                bul_alive[pl_i] = 0;
                destroy_enemy(pl_j);
            }
        for (pl_j = 0; pl_j < MAX_MISSILES && bul_alive[pl_i]; pl_j++)
            if (mis_alive[pl_j] &&
                overlap(bul_x[pl_i], bul_y[pl_i], 5, 2,
                        mis_x[pl_j], mis_y[pl_j], 3, 7)) {
                bul_alive[pl_i] = 0;
                mis_alive[pl_j] = 0;
                add_boom(mis_x[pl_j] + 1, mis_y[pl_j] + 3);
                add_score(50);
                sfx_start(3);
            }
    }
}

static void bomb_collisions(void)
{
    for (pl_i = 0; pl_i < MAX_BOMBS; pl_i++) {
        if (!bom_alive[pl_i])
            continue;
        pl_dead = 0;
        for (pl_j = 0; pl_j < MAX_TARGETS; pl_j++)
            if (tgt_alive[pl_j] &&
                overlap(bom_x[pl_i], bom_y[pl_i], 4, 4,
                        tgt_x[pl_j], tgt_y[pl_j], 10, tgt_h(pl_j)))
                pl_dead = 1;
        for (pl_j = 0; pl_j < MAX_ENEMIES; pl_j++)
            if (en_alive[pl_j] &&
                overlap(bom_x[pl_i], bom_y[pl_i], 4, 4,
                        en_x[pl_j], en_y[pl_j], 12, 6)) {
                destroy_enemy(pl_j);
                pl_dead = 1;
            }
        if (bom_x[pl_i] + 2 >= 0 && bom_x[pl_i] + 2 < 128 &&
            bom_y[pl_i] + 4 >= ground_y[bom_x[pl_i] + 2])
            pl_dead = 1;
        if (pl_dead) {
            bom_alive[pl_i] = 0;
            add_boom(bom_x[pl_i] + 2, bom_y[pl_i] + 2);
            sfx_start(3);
            /* raio de dano da explosao */
            for (pl_j = 0; pl_j < MAX_TARGETS; pl_j++)
                if (tgt_alive[pl_j] &&
                    iabs(tgt_x[pl_j] + 5 - (bom_x[pl_i] + 2)) <= 14 &&
                    iabs(tgt_y[pl_j] + 4 - (bom_y[pl_i] + 2)) <= 14)
                    destroy_target(pl_j);
        }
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
    ship_x = 18;
    ship_y = SHIP_START_Y;
    ship_drawn = 0;
    sink_vel = 0;
    fire_cool = bomb_cool = 0;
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
        if (bomb_cool > 0) bomb_cool -= pl_dt;

        /* voo da nave */
        pl_dx = 0;
        pl_dy = 0;
        if (pl_input & MOVE_LEFT) pl_dx -= 32;
        if (pl_input & MOVE_RIGHT) pl_dx += 32;
        if (!out_of_fuel) {
            if (pl_input & MOVE_UP) pl_dy -= SHIP_DY16;
            if (pl_input & MOVE_DOWN) pl_dy += SHIP_DY16;
            sink_vel = 0;
        } else {
            sink_vel += 2 * pl_dt;
            if (sink_vel > SHIP_DY16 + 16)
                sink_vel = SHIP_DY16 + 16;
            pl_dy = sink_vel;
        }
        ship_x16 += pl_dx * pl_dt;
        ship_y16 += pl_dy * pl_dt;
        if (ship_x16 < 4 << 4) ship_x16 = 4 << 4;
        if (ship_x16 > 104 << 4) ship_x16 = 104 << 4;
        if (ship_y16 < (HUD_H + 2) << 4)
            ship_y16 = (HUD_H + 2) << 4;
        if (ship_y16 > (SCREEN_H - SHIP_H) << 4)
            ship_y16 = (SCREEN_H - SHIP_H) << 4;
        ship_x = ship_x16 >> 4;
        ship_y = ship_y16 >> 4;

        /* tiro e bomba */
        if ((pl_input & MOVE_FIRE) && fire_cool <= 0 &&
            (pl_i = find_slot(bul_alive, MAX_BULLETS)) >= 0) {
            bul_alive[pl_i] = 1;
            bul_x[pl_i] = ship_x + SHIP_W;
            bul_y[pl_i] = ship_y + 3;
            fire_cool = 5;
            shots_fired++;
            sfx_start(1);
        }
        if ((pl_input & MOVE_BOMB) && bomb_cool <= 0 &&
            (pl_i = find_slot(bom_alive, MAX_BOMBS)) >= 0) {
            bom_alive[pl_i] = 1;
            bom_x[pl_i] = ship_x + 8;
            bom_y[pl_i] = ship_y + SHIP_H;
            bom_vx[pl_i] = 3;
            bom_vy[pl_i] = 1;
            bomb_cool = 14;
            bombs_dropped++;
            sfx_start(2);
        }

        /* projeteis, cacas e foguetes */
        for (pl_step = 0; pl_step < pl_dt; pl_step++) {
            for (pl_i = 0; pl_i < MAX_BULLETS; pl_i++)
                if (bul_alive[pl_i]) {
                    bul_x[pl_i] += 5;
                    if (bul_x[pl_i] > 126)
                        bul_alive[pl_i] = 0;
                }
            for (pl_i = 0; pl_i < MAX_BOMBS; pl_i++)
                if (bom_alive[pl_i]) {
                    bom_x[pl_i] += bom_vx[pl_i];
                    bom_y[pl_i] += bom_vy[pl_i];
                    if (((frame_no + pl_step) % BOMB_GRAV_EVERY) == 0 &&
                        bom_vy[pl_i] < BOMB_VY_CAP)
                        bom_vy[pl_i]++;
                    if (bom_vx[pl_i] > 1 &&
                        ((frame_no + pl_step) & 3) == 0)
                        bom_vx[pl_i]--;
                    if (bom_x[pl_i] > 126)
                        bom_alive[pl_i] = 0;
                }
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
            for (pl_i = 0; pl_i < MAX_MISSILES; pl_i++)
                if (mis_alive[pl_i]) {
                    mis_y[pl_i] -= MISSILE_VY;
                    if (((frame_no + pl_step) % 3) == 0) {
                        if (mis_x[pl_i] < ship_x + 6) mis_x[pl_i]++;
                        else if (mis_x[pl_i] > ship_x + 6)
                            mis_x[pl_i]--;
                    }
                    if (mis_y[pl_i] < HUD_H + 2)
                        mis_alive[pl_i] = 0;
                }
        }
        if (boom_t > 0)
            boom_t -= pl_dt;

        /* nascimentos */
        next_enemy_in -= pl_dt;
        if (next_enemy_in <= 0) {
            spawn_enemy();
            pl_i = 90 - sector * 7;
            if (pl_i < 40) pl_i = 40;
            next_enemy_in = pl_i + rnd(50);
        }
        for (pl_i = 0; pl_i < MAX_TARGETS; pl_i++)
            if (tgt_alive[pl_i] && tgt_type[pl_i] == TGT_ROCKET) {
                if (tgt_cool[pl_i] > 0)
                    tgt_cool[pl_i] -= pl_dt;
                if (tgt_cool[pl_i] <= 0 && tgt_x[pl_i] > ship_x &&
                    tgt_x[pl_i] - ship_x < 60 &&
                    (pl_j = find_slot(mis_alive, MAX_MISSILES)) >= 0) {
                    mis_alive[pl_j] = 1;
                    mis_x[pl_j] = tgt_x[pl_i] + 4;
                    mis_y[pl_j] = tgt_y[pl_i] - 7;
                    tgt_cool[pl_i] = 100 + rnd(60);
                    sfx_start(7);
                }
            }

        /* rolagem do terreno */
        pl_speed8 = 8 + (sector - 1 > 4 ? 4 : sector - 1) * 2;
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
            msg_kind = 1;
            msg_frames = 90;
            hud_last_msg = -1;
            add_score(500);
            sfx_start(6);
        }

        bullet_collisions();
        bomb_collisions();
        n_bullets = n_bombs = 0;
        for (pl_i = 0; pl_i < MAX_BULLETS; pl_i++)
            if (bul_alive[pl_i]) n_bullets++;
        for (pl_i = 0; pl_i < MAX_BOMBS; pl_i++)
            if (bom_alive[pl_i]) n_bombs++;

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
        if ((input_fire_joy || input_fire_key || input_bomb_key) &&
            !(scr_prev & (MOVE_FIRE | MOVE_BOMB)))
            return input_fire_joy && !input_fire_key &&
                   !input_bomb_key;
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
    for (scr_i = 0; scr_i < MAX_TARGETS; scr_i++)
        tgt_alive[scr_i] = 0;
    place_target(0, 84, TGT_FUEL);
    place_target(1, 108, TGT_DOME);
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_scene();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "COSMIC", COL_YELLOW, 2);
    draw_text_c(12, "RESCUE", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    draw_text_c(26, "DESTRUA TANQUES P/ COMBUSTIVEL", COL_YELLOW, 1);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    ship_x = 18; ship_y = 36;
#else
    rect_fast(0, 0, 128, 46, COL_BLUE);
    draw_text_c(3, "COSMIC", COL_YELLOW, 3);
    draw_text_c(21, "RESCUE", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(46, "DESTRUA TANQUES P/ COMBUSTIVEL", COL_YELLOW, 1);
    draw_text_c(54, "QAOP VOAM M ATIRA ESPACO BOMBA", COL_GREEN, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "FOGO ATIRA E BOMBA NO JOYSTICK", COL_GREEN, 1);
    ship_x = 18; ship_y = 92;
    en_x[0] = 92; en_y[0] = 84;
    draw_enemy(0);
#endif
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
    draw_text(30, 38, "SETOR", COL_GREEN, 1);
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
    draw_text(30, 114, "SETOR", COL_GREEN, 1);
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
        targets_destroyed = 0;
        enemies_destroyed = 0;
        shots_fired = 0;
        bombs_dropped = 0;
        fuel = FUEL_START;
        out_of_fuel = 0;
        next_extra = 10000;
        gen_terrain();
        for (gm_i = 0; gm_i < MAX_TARGETS; gm_i++)
            tgt_alive[gm_i] = 0;
        place_target(0, 72, TGT_FUEL);
        place_target(1, 106, TGT_ROCKET);
        spawn_count = 2;
        next_target_in = 80;
        next_enemy_in = 110;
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
