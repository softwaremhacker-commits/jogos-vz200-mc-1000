/*
 * BASE DEFENDER MC-1000 - conversao para o CCE MC-1000
 * -----------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Base Defender" do catalogo de
 * software do Dick Smith Electronics VZ-200 e as regras
 * genericas do genero de defesa de base / defesa antiaerea
 * (na linha de um Missile Command simplificado: uma bateria
 * central defende as instalacoes da base de bombardeiros,
 * bombas e misseis que descem). A mecanica exata do
 * programa original nao foi consultada; esta e uma
 * implementacao original recriando as regras genericas do
 * genero: codigo, desenhos, cenario e sons sao originais,
 * escritos do zero em C (z88dk, alvo +mc1000); nenhum
 * codigo ou grafico de nenhum programa original foi
 * copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: instalacoes, inimigos, mira e
 *    HUD reescalados. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Moon
 * Patrol / City Blitz, ja no aparelho): modo de jogo do
 * MC-1000 (fita principal com -subtype=gaming, TLOAD,
 * origem 0x0100, entrada 0x0200, pagina 0x0100-0x01FF
 * reinicializada, placar espelhado em MC_SCOREA/MC_SCOREB,
 * IRQ da ROM nao encadeada, IRQ propria de 368 Hz so
 * contando ticks), MC6847 com VRAM direta em 0x8000 e
 * CSS=0 (0=verde solo/instalacoes, 1=amarelo bateria/HUD,
 * 2=azul ceu, 3=vermelho inimigos e alertas), desenho
 * incremental (cenario desenhado uma vez; so mira, misseis,
 * explosoes e inimigos sao apagados pelo fundo procedural
 * e redesenhados quando mudam), AY-3-8910 direto com reg7
 * reescrito a cada varredura da matriz, e joystick 1 em
 * paralelo a linha Y1 (cima=I, baixo=Q, esquerda=Y,
 * direita=1, fogo=9): quem comeca escolhe o modo -- fogo =
 * joystick, M/espaco = teclado (O/P/Q/A move a mira,
 * M/espaco dispara). Nao misture os dois no meio da partida.
 *
 * Regras (um jogador):
 *  - A bateria central dispara misseis para o ponto da
 *    mira; ao chegar, o missel explode numa bola de fogo
 *    que cresce e encolhe, destruindo o que estiver dentro
 *    (bombardeiro +100, missel inimigo +75, bomba +50).
 *    Ate 3 misseis do jogador no ar ao mesmo tempo.
 *  - Bombardeiros descem em zigue-zague, bombas caem
 *    mirando uma instalacao e misseis inimigos descem
 *    rapido na diagonal. O que alcanca o solo danifica a
 *    instalacao proxima (2 impactos destroem uma) ou
 *    avaria a bateria por alguns segundos se cair nela.
 *  - Sobreviver a cota de inimigos da onda rende bonus
 *    pelas instalacoes de pe e repara uma instalacao.
 *    Ondas seguintes: mais inimigos, mais rapidos e
 *    disparados com menos intervalo.
 *  - Fim de jogo quando as 6 instalacoes sao destruidas.
 *    A cada 5000 pontos, uma instalacao e reparada.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define IN_LEFT   1
#define IN_RIGHT  2
#define IN_JUMP   4             /* mira para cima */
#define IN_DOWN   8             /* mira para baixo */
#define IN_FIRE   16

#define COL_GREEN   0           /* solo, instalacoes */
#define COL_YELLOW  1           /* bateria, mira, HUD */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* inimigos, alertas */

#define NBases      6           /* instalacoes defendidas */
#define NENEMY      6
#define NMISSILE    3
#define NEXPLOSION  3
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define GROUND_Y    56
#define INST_H      8
#define MUZZLE_Y    (GROUND_Y - 6)
#define CROSS_SPEED 3
#define MISSILE_SPEED 5
#define EXP_RMAX    8
#define HUD_Y1      1
#define HUD_Y2      8
#define MSG_X       62
#define MSG_Y       8
#define MSG_W       66
#define BOMB_VY     13
#define MISSILE_VY  18
#define BOMBER_VY   9
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define GROUND_Y    178
#define INST_H      16
#define MUZZLE_Y    (GROUND_Y - 11)
#define CROSS_SPEED 3
#define MISSILE_SPEED 7
#define EXP_RMAX    15
#define HUD_Y1      2
#define HUD_Y2      11
#define MSG_X       2
#define MSG_Y       18
#define MSG_W       110
#define BOMB_VY     34
#define MISSILE_VY  48
#define BOMBER_VY   21
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int score;
int wave;                       /* onda atual, 1.. */
int bases_alive;                /* instalacoes nao destruidas */
unsigned char base_hp[NBases];            /* 2 inteira 1 danificada 0 fora */
int cross_x, cross_y;           /* mira */
int quota;                      /* inimigos da onda */
int spawned_count;
int enemies_active;
int enemies_destroyed;
int missiles_fired;
int bases_lost;
int waves_cleared;
int cannon_disabled;            /* quadros sem poder disparar */
unsigned char enemy_active[NENEMY];
unsigned char enemy_type[NENEMY];         /* 0 bombardeiro 1 bomba 2 missel */
int enemy_x[NENEMY], enemy_y[NENEMY];
unsigned char missile_active[NMISSILE];
unsigned char explosion_active[NEXPLOSION];
int explosion_x[NEXPLOSION], explosion_y[NEXPLOSION];
unsigned char explosion_r[NEXPLOSION];
int game_state;                 /* 0 titulo 1 jogo 3 fim */
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_repair;
static unsigned int rng_state;
static int prev_input;
static int fire_cool;
static int spawn_timer;
static char msg_buf[22];
static int msg_timer;
static int sfx_frames;
static int sfx_kind; /* 1 lancamento 2 explosao 3 acerto
                        4 fanfarra 5 impacto 6 reparo */

/* posicao fixa das instalacoes (canto esquerdo, largura 14) */
static const int inst_x[NBases] = { 2, 20, 38, 78, 96, 112 };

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
 * Canal A: efeitos. Ruido no canal C: explosoes e
 * impactos. Mixer 0x5C: IOA saida, IOB entrada, tons A/B
 * ligados, ruido so no C; a varredura da matriz reescreve
 * o mesmo valor. */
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
    sfx_frames = (kind == 1) ? 12 : (kind == 2) ? 30 :
                 (kind == 3) ? 12 : (kind == 4) ? 48 :
                 (kind == 5) ? 20 : 16;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt)
{
    if (sfx_frames > 0) {
        sfx_period = 200; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1) {        /* missel subindo */
            sfx_period = 420 - (12 - sfx_frames) * 26;
            sfx_vol = 8;
        } else if (sfx_kind == 2) { /* explosao */
            sfx_period = 560 - sfx_frames * 13; sfx_vol = 12;
        } else if (sfx_kind == 3) { /* inimigo destruido */
            static const unsigned char n3[3] = { 150, 110, 76 };
            sfx_period = n3[(12 - sfx_frames) >> 2]; sfx_vol = 10;
        } else if (sfx_kind == 4) { /* fanfarra da onda */
            static const unsigned char n4[6] = { 255, 191, 152, 127, 95, 76 };
            sfx_period = n4[(48 - sfx_frames) >> 3]; sfx_vol = 11;
        } else if (sfx_kind == 5) { /* impacto na base */
            sfx_period = 300 + (20 - sfx_frames) * 8;
            sfx_vol = 11;
        } else {                    /* reparo */
            static const unsigned char n6[4] = { 191, 152, 127, 95 };
            sfx_period = n6[(16 - sfx_frames) >> 2]; sfx_vol = 9;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if ((sfx_kind == 2 || sfx_kind == 5) && sfx_frames > 0)
        ay_noise(sfx_kind == 2 ? 7 : 11,
                 sfx_kind == 2 ? 13 : 10);
    else
        ay_noise(16, 0);
    ay_tone(1, 0, 0);
}

/* ---------------- entrada: matriz direta pelo AY ---------
 * Y1 (0xFD): A=01 I/joy-cima=02 Q/joy-baixo=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08
 * Neste jogo: direcoes movem a mira, fogo dispara. No modo
 * teclado Q sobe a mira; no modo joystick Q e o "baixo"
 * eletrico do joystick 1, entao desce. */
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


static void repair_one(void)
{
    int i;
    for (i = 0; i < NBases; i++)
        if (base_hp[i] == 1) {
            base_hp[i] = 2;
            return;
        }
    for (i = 0; i < NBases; i++)
        if (base_hp[i] == 0) {
            base_hp[i] = 1;
            return;
        }
}

static void add_score(int pts)
{
    score += pts;
    if (score > 30000) score = 30000;
    if (score >= next_repair) {
        next_repair += 5000;
        repair_one();
        set_msg("INSTALACAO REPARADA!");
        sfx_start(6);
    }
    mirror_score();
}

static int count_bases(void)
{
    int i, n;
    n = 0;
    for (i = 0; i < NBases; i++)
        if (base_hp[i] > 0)
            n++;
    bases_alive = n;
    return n;
}

/* ---------------- cenario: ceu, instalacoes, bateria ----
 * Fundo procedural: estrelas fixas e a lua; as instalacoes
 * tem tres desenhos proprios (predio, radar e hangar) e a
 * bateria central aponta para o lado da mira, para o
 * apagar/redesenhar ser exato. */
#define NSTAR 22
static unsigned char star_x[NSTAR], star_y[NSTAR];
static int bg_i;

static void init_stars(void)
{
    for (bg_i = 0; bg_i < NSTAR; bg_i++) {
        star_x[bg_i] = rnd(128);
#ifdef GR_MODE
        star_y[bg_i] = HUD_H + 1 + rnd(14);
#else
        star_y[bg_i] = HUD_H + 2 + rnd(70);
#endif
    }
}

static void draw_installation(int i)
{
    int x, top, h;
    x = inst_x[i];
    if (base_hp[i] <= 0) {          /* escombros */
        rect_fast(x + 1, GROUND_Y - 2, 12, 2, COL_RED);
        rect_fast(x + 4, GROUND_Y - 4, 5, 2, COL_RED);
        plot(x + 2, GROUND_Y - 4, COL_YELLOW);
        plot(x + 10, GROUND_Y - 3, COL_YELLOW);
        return;
    }
    h = base_hp[i] == 2 ? INST_H : INST_H * 2 / 3;
    top = GROUND_Y - h;
    if (i % 3 == 0) {               /* predio de comando */
        rect_fast(x + 2, top + 2, 10, h - 2, COL_RED);
        rect_fast(x + 1, top + 1, 12, 2, COL_YELLOW);
        rect_fast(x + 6, top - 2, 2, 3, COL_YELLOW);
        plot(x + 4, top + 5, COL_YELLOW);
        plot(x + 9, top + 5, COL_YELLOW);
        if (h > 10) {
            plot(x + 4, top + 10, COL_YELLOW);
            plot(x + 9, top + 10, COL_YELLOW);
        }
    } else if (i % 3 == 1) {        /* radar */
        rect_fast(x + 5, top + 4, 4, h - 4, COL_GREEN);
        rect_fast(x + 1, top + 1, 12, 3, COL_YELLOW);
        rect_fast(x + 3, top - 1, 8, 2, COL_YELLOW);
        plot(x + 7, top + 2, COL_RED);
        rect_fast(x + 2, GROUND_Y - 3, 10, 3, COL_RED);
    } else {                        /* hangar */
        rect_fast(x + 1, top + 3, 12, h - 3, COL_GREEN);
        rect_fast(x + 3, top + 1, 8, 2, COL_YELLOW);
        rect_fast(x + 5, top - 1, 4, 2, COL_YELLOW);
        rect_fast(x + 5, GROUND_Y - 5, 4, 5, COL_BLUE);
        plot(x + 2, top + 5, COL_RED);
        plot(x + 11, top + 5, COL_RED);
    }
    if (base_hp[i] == 1)            /* dano visivel */
        rect_fast(x + 3, top + 2, 3, 3, COL_BLUE);
}

static void draw_cannon(void)
{
    int dir;
    dir = cross_x < 52 ? -1 : cross_x > 76 ? 1 : 0;
#ifdef GR_MODE
    rect_fast(56, GROUND_Y - 3, 16, 3, COL_GREEN);
    rect_fast(59, GROUND_Y - 5, 10, 2, COL_YELLOW);
    rect_fast(63 + dir * 3, GROUND_Y - 7, 2, 3, COL_YELLOW);
    plot(64, GROUND_Y - 4, cannon_disabled > 0 ? COL_RED : COL_BLUE);
#else
    rect_fast(54, GROUND_Y - 5, 20, 5, COL_GREEN);
    rect_fast(58, GROUND_Y - 9, 12, 4, COL_YELLOW);
    rect_fast(63 + dir * 5, GROUND_Y - 14, 3, 6, COL_YELLOW);
    rect_fast(57, GROUND_Y - 3, 14, 1, COL_RED);
    plot(64, GROUND_Y - 7, cannon_disabled > 0 ? COL_RED : COL_BLUE);
    plot(60, GROUND_Y - 7, COL_BLUE);
    plot(68, GROUND_Y - 7, COL_BLUE);
#endif
}

static void draw_scene(void)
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
    for (bg_i = 0; bg_i < NBases; bg_i++)
        draw_installation(bg_i);
    draw_cannon();
}

static int eb_x, eb_y, eb_w, eb_h, eb_x2, eb_y2, eb_i;

/* apaga um retangulo repintando o fundo procedural (ceu,
 * estrelas, instalacoes, bateria e solo dentro dele) */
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
    }
    for (eb_i = 0; eb_i < NSTAR; eb_i++)
        if (star_x[eb_i] >= eb_x && star_x[eb_i] < eb_x2 &&
            star_y[eb_i] >= eb_y && star_y[eb_i] < eb_y2)
            plot(star_x[eb_i], star_y[eb_i], COL_YELLOW);
    if (eb_y2 > GROUND_Y - INST_H - 3)
        for (eb_i = 0; eb_i < NBases; eb_i++)
            if (inst_x[eb_i] + 14 > eb_x && inst_x[eb_i] < eb_x2)
                draw_installation(eb_i);
    if (eb_y2 > GROUND_Y - 16 && eb_x2 > 52 && eb_x < 76)
        draw_cannon();
}

/* ---------------- desenhos dos objetos (originais) ------- */
static const unsigned char enemy_wt[3] = { 13, 3, 7 };
#ifdef GR_MODE
static const unsigned char enemy_ht[3] = { 4, 4, 4 };
#else
static const unsigned char enemy_ht[3] = { 6, 7, 7 };
#endif
#define enemy_w(t) enemy_wt[t]
#define enemy_h(t) enemy_ht[t]

static void draw_enemy(int i)
{
    int x, y;
    x = enemy_x[i]; y = enemy_y[i];
    if (enemy_type[i] == 0) {       /* bombardeiro */
#ifdef GR_MODE
        rect_fast(x + 1, y + 1, 11, 2, COL_RED);
        rect_fast(x + 4, y, 5, 1, COL_YELLOW);
        rect_fast(x, y, 3, 2, COL_YELLOW);
        plot(x + 11, y + 3, COL_YELLOW);
#else
        rect_fast(x + 1, y + 2, 11, 3, COL_RED);
        rect_fast(x + 4, y, 5, 2, COL_YELLOW);
        rect_fast(x, y, 3, 3, COL_YELLOW);
        rect_fast(x + 5, y + 5, 4, 1, COL_YELLOW);
        plot(x + 11, y + 3, COL_YELLOW);
#endif
    } else if (enemy_type[i] == 1) { /* bomba caindo */
        rect_fast(x, y + 1, 3, enemy_h(1) - 1, COL_RED);
        plot(x, y, COL_YELLOW);
        plot(x + 2, y, COL_YELLOW);
        plot(x + 1, y + enemy_h(1) - 1, COL_YELLOW);
    } else {                        /* missel inimigo */
        rect_fast(x + 2, y + 1, 3, enemy_h(2) - 2, COL_RED);
        plot(x + 3, y + enemy_h(2) - 1, COL_YELLOW);
        plot(x + 1, y, COL_YELLOW);
        plot(x + 5, y, COL_YELLOW);
        plot(x + 3, y + 2, COL_YELLOW);
    }
}

static void draw_crosshair(void)
{
    rect_fast(cross_x - 3, cross_y, 2, 1, COL_YELLOW);
    rect_fast(cross_x + 2, cross_y, 2, 1, COL_YELLOW);
    rect_fast(cross_x, cross_y - 3, 1, 2, COL_YELLOW);
    rect_fast(cross_x, cross_y + 2, 1, 2, COL_YELLOW);
    plot(cross_x, cross_y, COL_YELLOW);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_wave, hud_last_bases;
static int hud_last_msg, hud_last_left;

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
    draw_text(2, HUD_Y1, "PONTOS", COL_YELLOW, 1);
    draw_text(56, HUD_Y1, "ONDA", COL_YELLOW, 1);
    draw_text(2, HUD_Y2, "BASES", COL_YELLOW, 1);
#ifndef GR_MODE
    draw_text(76, 11, "RECORDE", COL_GREEN, 1);
    draw_num(104, 11, hi_score, 5, COL_GREEN);
#endif
    hud_last_score = hud_last_wave = hud_last_bases = -1;
    hud_last_msg = hud_last_left = -1;
}

static void draw_hud(void)
{
    int left;
    left = quota - spawned_count + enemies_active;
    if (left < 0) left = 0;
    if (score != hud_last_score) {
        hud_last_score = score;
        rect_fast(26, HUD_Y1, 22, 5, COL_BLUE);
        draw_num(26, HUD_Y1, score, 5, COL_YELLOW);
    }
    if (wave != hud_last_wave) {
        hud_last_wave = wave;
        rect_fast(76, HUD_Y1, 10, 5, COL_BLUE);
        draw_num(76, HUD_Y1, wave, 2, COL_RED);
    }
    if (left != hud_last_left) {
        hud_last_left = left;
        rect_fast(92, HUD_Y1, 34, 5, COL_BLUE);
        draw_text(92, HUD_Y1, "RESTAM", COL_GREEN, 1);
        draw_num(118, HUD_Y1, left, 2, COL_YELLOW);
    }
    if (bases_alive != hud_last_bases) {
        hud_last_bases = bases_alive;
        rect_fast(24, HUD_Y2, 34, 5, COL_BLUE);
        for (hud_i = 0; hud_i < NBases; hud_i++)
            rect_fast(24 + hud_i * 6, HUD_Y2 + 1, 4, 3,
                      base_hp[hud_i] > 0 ? COL_GREEN : COL_RED);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(MSG_X, MSG_Y, MSG_W, 5, COL_BLUE);
        if (hud_i)
            draw_text(MSG_X, MSG_Y, msg_buf, COL_GREEN, 1);
    }
}

/* ---------------- logica do jogo ---------------- */
static int enemy_x16[NENEMY], enemy_y16[NENEMY];
static int enemy_vx16[NENEMY], enemy_vy16[NENEMY];
static unsigned char enemy_phase[NENEMY];
static int missile_x16[NMISSILE], missile_y16[NMISSILE];
static int missile_vx16[NMISSILE], missile_vy16[NMISSILE];
static int missile_tx[NMISSILE], missile_ty[NMISSILE];
static int missile_steps[NMISSILE];
static int explosion_phase[NEXPLOSION]; /* >0 crescendo <0 encolhendo */
static int pl_input, pl_dt, pl_step, pl_i, pl_j, pl_k;

static void start_explosion(int x, int y)
{
    for (pl_k = 0; pl_k < NEXPLOSION; pl_k++)
        if (!explosion_active[pl_k]) {
            explosion_active[pl_k] = 1;
            explosion_x[pl_k] = x;
            explosion_y[pl_k] = y;
            explosion_r[pl_k] = 2;
            explosion_phase[pl_k] = 1;
            return;
        }
}

static void fire_missile(void)
{
    int dx, dy, dist, steps;
    if (fire_cool > 0 || cannon_disabled > 0)
        return;
    for (pl_k = 0; pl_k < NMISSILE; pl_k++)
        if (!missile_active[pl_k]) {
            dx = cross_x - 64;
            dy = cross_y - MUZZLE_Y;
            dist = dx < 0 ? -dx : dx;
            pl_j = dy < 0 ? -dy : dy;
            if (pl_j > dist) dist = pl_j;
            steps = dist / MISSILE_SPEED + 1;
            missile_active[pl_k] = 1;
            missile_x16[pl_k] = 64 << 4;
            missile_y16[pl_k] = MUZZLE_Y << 4;
            missile_tx[pl_k] = cross_x;
            missile_ty[pl_k] = cross_y;
            missile_vx16[pl_k] = dx * 16 / steps;
            missile_vy16[pl_k] = dy * 16 / steps;
            missile_steps[pl_k] = steps;
            missiles_fired++;
            fire_cool = 5;
            sfx_start(1);
            return;
        }
}

static int pick_target_base(void)
{
    int tries, i;
    for (tries = 0; tries < 8; tries++) {
        i = rnd(NBases);
        if (base_hp[i] > 0)
            return i;
    }
    for (i = 0; i < NBases; i++)
        if (base_hp[i] > 0)
            return i;
    return 0;
}

static void spawn_enemy(void)
{
    int slot, type, target, tx, fall, vy;
    slot = -1;
    for (pl_k = 0; pl_k < NENEMY; pl_k++)
        if (!enemy_active[pl_k]) {
            slot = pl_k;
            break;
        }
    if (slot < 0)
        return;
    pl_j = rnd(100);
    type = pl_j < 45 ? 1 : pl_j < 78 ? 0 : 2;
    if (wave == 1 && type == 2)
        type = 1;
    target = pick_target_base();
    tx = inst_x[target] + 7;
    enemy_active[slot] = 1;
    enemy_type[slot] = type;
    enemy_phase[slot] = rnd(26);
    enemy_y[slot] = HUD_H + 1;
    enemy_y16[slot] = enemy_y[slot] << 4;
    if (type == 0) {                /* bombardeiro */
        enemy_x[slot] = 4 + rnd(108);
        vy = BOMBER_VY + wave * 2;
        if (vy > BOMBER_VY + 22) vy = BOMBER_VY + 22;
        enemy_vx16[slot] = rnd(2) ? 14 : -14;
    } else {                        /* bomba ou missel mirando */
        if (type == 1) {
            enemy_x[slot] = tx - 30 + rnd(61);
            vy = BOMB_VY + wave * 3;
            if (vy > BOMB_VY + 30) vy = BOMB_VY + 30;
        } else {
            enemy_x[slot] = rnd(2) ? 4 + rnd(30) : 94 + rnd(30);
            vy = MISSILE_VY + wave * 3;
            if (vy > MISSILE_VY + 30) vy = MISSILE_VY + 30;
        }
        if (enemy_x[slot] < 2) enemy_x[slot] = 2;
        if (enemy_x[slot] > 122) enemy_x[slot] = 122;
        fall = (GROUND_Y - enemy_y[slot]) * 16 / vy;
        if (fall < 1) fall = 1;
        enemy_vx16[slot] = (tx - enemy_x[slot]) * 16 / fall;
    }
    enemy_vy16[slot] = vy;
    enemy_x16[slot] = enemy_x[slot] << 4;
    spawned_count++;
}

static void enemy_impact(int i)
{
    int cx, best, bestd, d;
    cx = enemy_x[i] + enemy_w(enemy_type[i]) / 2;
    enemy_active[i] = 0;
    start_explosion(cx, GROUND_Y - 4);
    if (cx > 52 && cx < 76) {       /* caiu na bateria */
        cannon_disabled = 70;
        set_msg("BATERIA AVARIADA!");
        sfx_start(5);
        draw_cannon();
        return;
    }
    best = -1; bestd = 999;
    for (pl_k = 0; pl_k < NBases; pl_k++) {
        d = cx - (inst_x[pl_k] + 7);
        if (d < 0) d = -d;
        if (d < bestd) {
            bestd = d;
            best = pl_k;
        }
    }
    if (best >= 0 && bestd <= 16 && base_hp[best] > 0) {
        base_hp[best]--;
        if (base_hp[best] == 0) {
            bases_lost++;
            set_msg("INSTALACAO DESTRUIDA!");
        } else
            set_msg("INSTALACAO ATINGIDA!");
        draw_installation(best);
        hud_last_bases = -1;
    } else
        set_msg("IMPACTO NO SOLO!");
    sfx_start(5);
    count_bases();
}

/* um passo de fisica/mundo */
static void update_world(void)
{
    int i, j, dx, dy, r;
    if (fire_cool > 0) fire_cool--;
    if (cannon_disabled > 0) {
        cannon_disabled--;
        if (cannon_disabled == 0) {
            set_msg("BATERIA PRONTA!");
            draw_cannon();
        }
    }
    if (msg_timer > 0) msg_timer--;

    if (spawned_count < quota) {
        if (--spawn_timer <= 0) {
            spawn_enemy();
            spawn_timer = 52 - wave * 4;
            if (spawn_timer < 20) spawn_timer = 20;
            spawn_timer += rnd(14);
        }
    }

    /* misseis do jogador */
    for (i = 0; i < NMISSILE; i++)
        if (missile_active[i]) {
            missile_x16[i] += missile_vx16[i];
            missile_y16[i] += missile_vy16[i];
            if (--missile_steps[i] <= 0) {
                missile_active[i] = 0;
                start_explosion(missile_tx[i], missile_ty[i]);
                sfx_start(2);
            }
        }

    /* explosoes crescem, seguram e encolhem */
    for (i = 0; i < NEXPLOSION; i++)
        if (explosion_active[i]) {
            if (explosion_phase[i] > 0) {
                explosion_r[i] += 2;
                if (explosion_r[i] >= EXP_RMAX) {
                    explosion_r[i] = EXP_RMAX;
                    explosion_phase[i] = -6;
                }
            } else if (explosion_phase[i] < -1) {
                explosion_phase[i]++;
            } else if (explosion_r[i] <= 2) {
                explosion_r[i] = 0;
                explosion_active[i] = 0;
            } else
                explosion_r[i] -= 2;
        }

    /* inimigos descem */
    for (i = 0; i < NENEMY; i++)
        if (enemy_active[i]) {
            if (enemy_type[i] == 0 && ++enemy_phase[i] >= 26) {
                enemy_phase[i] = 0;
                enemy_vx16[i] = -enemy_vx16[i];
            }
            enemy_x16[i] += enemy_vx16[i];
            enemy_y16[i] += enemy_vy16[i];
            enemy_x[i] = enemy_x16[i] >> 4;
            enemy_y[i] = enemy_y16[i] >> 4;
            if (enemy_x[i] < 1) {
                enemy_x[i] = 1;
                enemy_x16[i] = 1 << 4;
                if (enemy_vx16[i] < 0) enemy_vx16[i] = -enemy_vx16[i];
            }
            if (enemy_x[i] > 114) {
                enemy_x[i] = 114;
                enemy_x16[i] = 114 << 4;
                if (enemy_vx16[i] > 0) enemy_vx16[i] = -enemy_vx16[i];
            }
            /* bola de fogo alcancou? */
            for (j = 0; j < NEXPLOSION; j++)
                if (explosion_active[j] && enemy_active[i]) {
                    dx = enemy_x[i] + enemy_w(enemy_type[i]) / 2
                         - explosion_x[j];
                    dy = enemy_y[i] + enemy_h(enemy_type[i]) / 2
                         - explosion_y[j];
                    r = explosion_r[j] + 3;
                    if (dx >= -r && dx <= r && dy >= -r && dy <= r &&
                        dx * dx + dy * dy <= r * r) {
                        enemy_active[i] = 0;
                        enemies_destroyed++;
                        add_score(enemy_type[i] == 0 ? 100 :
                                  enemy_type[i] == 2 ? 75 : 50);
                        sfx_start(3);
                    }
                }
            if (!enemy_active[i])
                continue;
            /* alcancou instalacao ou solo? */
            if (enemy_y[i] + enemy_h(enemy_type[i]) >= GROUND_Y) {
                enemy_impact(i);
                continue;
            }
            if (enemy_y[i] + enemy_h(enemy_type[i]) >=
                GROUND_Y - INST_H) {
                for (j = 0; j < NBases; j++)
                    if (base_hp[j] > 0 &&
                        enemy_x[i] + enemy_w(enemy_type[i]) > inst_x[j] &&
                        enemy_x[i] < inst_x[j] + 14) {
                        enemy_impact(i);
                        break;
                    }
            }
        }

    enemies_active = 0;
    for (i = 0; i < NENEMY; i++)
        if (enemy_active[i])
            enemies_active++;
    count_bases();
}

static void erase_movers(void)
{
    int i;
    erase_bg(cross_x - 4, cross_y - 4, 9, 9);
    for (i = 0; i < NENEMY; i++)
        if (enemy_active[i])
            erase_bg(enemy_x[i] - 1, enemy_y[i] - 1,
                     enemy_w(enemy_type[i]) + 2,
                     enemy_h(enemy_type[i]) + 2);
    for (i = 0; i < NMISSILE; i++)
        if (missile_active[i])
            erase_bg((missile_x16[i] >> 4) - 4,
                     (missile_y16[i] >> 4) - 4, 9, 9);
    for (i = 0; i < NEXPLOSION; i++)
        if (explosion_active[i])
            erase_bg(explosion_x[i] - EXP_RMAX - 1,
                     explosion_y[i] - EXP_RMAX - 1,
                     EXP_RMAX * 2 + 3, EXP_RMAX * 2 + 3);
}

/* retangulo recortado para nao invadir o HUD nem sair da tela
 * (a bola de fogo pode encostar no topo) */
static void clip_rect(int x, int y, int w, int h, unsigned char c)
{
    if (y < HUD_H) { h -= HUD_H - y; y = HUD_H; }
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (h > 0)
        rect_fast(x, y, w, h, c);
}

static void draw_movers(void)
{
    int i, x, y, r, r2, r3;
    for (i = 0; i < NEXPLOSION; i++)
        if (explosion_active[i] && explosion_r[i] > 0) {
            x = explosion_x[i]; y = explosion_y[i];
            r = explosion_r[i];
            r2 = r >> 1;
            r3 = r / 3;
            clip_rect(x - r, y - r3, r * 2 + 1, r3 * 2 + 1,
                      COL_RED);
            clip_rect(x - r3 * 2, y - r3 * 2,
                      r3 * 4 + 1, r3 * 4 + 1, COL_RED);
            if (r > 4)
                clip_rect(x - r2, y - r2, r + 1, r + 1,
                          COL_YELLOW);
            plot(x, y, COL_YELLOW);
        }
    for (i = 0; i < NENEMY; i++)
        if (enemy_active[i])
            draw_enemy(i);
    for (i = 0; i < NMISSILE; i++)
        if (missile_active[i]) {
            x = missile_x16[i] >> 4;
            y = missile_y16[i] >> 4;
            plot(x, y, COL_YELLOW);
            plot(x - (missile_vx16[i] >> 5),
                 y - (missile_vy16[i] >> 5), COL_RED);
            plot(x - (missile_vx16[i] >> 4),
                 y - (missile_vy16[i] >> 4), COL_RED);
        }
    draw_crosshair();
}

static void setup_wave(void)
{
    int i;
    quota = 10 + wave * 4;
    spawned_count = 0;
    enemies_active = 0;
    spawn_timer = 12;
    fire_cool = 0;
    cannon_disabled = 0;
    memset(enemy_active, 0, sizeof(enemy_active));
    memset(missile_active, 0, sizeof(missile_active));
    memset(explosion_active, 0, sizeof(explosion_active));
    (void)i;
    cross_x = 64;
#ifdef GR_MODE
    cross_y = 34;
#else
    cross_y = 96;
#endif
    draw_hud_frame();
    draw_scene();
    draw_movers();
    draw_hud();
}

static void wave_banner(int bonus)
{
#ifdef GR_MODE
    rect_fast(14, 12, 100, 34, COL_GREEN);
    rect_fast(16, 14, 96, 30, COL_BLUE);
    draw_text_c(18, "ONDA DEFENDIDA!", COL_YELLOW, 1);
    draw_text(38, 27, "BONUS", COL_GREEN, 1);
    draw_num(62, 27, bonus, 4, COL_YELLOW);
    draw_text_c(36, "REPARO FEITO", COL_GREEN, 1);
#else
    rect_fast(14, 64, 100, 52, COL_GREEN);
    rect_fast(16, 66, 96, 48, COL_BLUE);
    draw_text_c(74, "ONDA DEFENDIDA!", COL_YELLOW, 2);
    draw_text(38, 94, "BONUS", COL_GREEN, 1);
    draw_num(62, 94, bonus, 4, COL_YELLOW);
    draw_text_c(104, "REPARO FEITO", COL_GREEN, 1);
#endif
}

static void wait_frames(int n)
{
    int i;
    for (i = 0; i < n; i++) {
        pl_dt = frame_wait();
        frame_no++;
        sfx_tick(pl_dt);
        (void)read_input();
    }
    sound_off();
}

/* partida inteira; devolve quando a base cai */
static void play_game(void)
{
    int i, bonus, hp_sum;
    score = 0;
    wave = 1;
    enemies_destroyed = 0;
    missiles_fired = 0;
    bases_lost = 0;
    waves_cleared = 0;
    next_repair = 5000;
    msg_timer = 0;
    for (i = 0; i < NBases; i++)
        base_hp[i] = 2;
    count_bases();
    mirror_score();
    game_state = 1;
    init_stars();
    setup_wave();
    set_msg("DEFENDA A BASE!");
    hud_last_msg = -1;
    prev_input = 0xFFFF;

    for (;;) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        erase_movers();
        if (pl_input & IN_LEFT)  cross_x -= CROSS_SPEED * pl_dt;
        if (pl_input & IN_RIGHT) cross_x += CROSS_SPEED * pl_dt;
        if (pl_input & IN_JUMP)  cross_y -= CROSS_SPEED * pl_dt;
        if (pl_input & IN_DOWN)  cross_y += CROSS_SPEED * pl_dt;
        if (cross_x < 4) cross_x = 4;
        if (cross_x > 123) cross_x = 123;
        if (cross_y < HUD_H + 4) cross_y = HUD_H + 4;
        if (cross_y > GROUND_Y - 6) cross_y = GROUND_Y - 6;
        if ((pl_input & IN_FIRE) && !(prev_input & IN_FIRE))
            fire_missile();
        prev_input = pl_input;

        for (pl_step = 0; pl_step < pl_dt; pl_step++)
            update_world();
        draw_cannon();
        draw_movers();
        draw_hud();
        sfx_tick(pl_dt);

        if (bases_alive <= 0)
            break;
        if (spawned_count >= quota && enemies_active == 0) {
            hp_sum = 0;
            for (i = 0; i < NBases; i++)
                hp_sum += base_hp[i];
            bonus = bases_alive * 100 + hp_sum * 25;
            waves_cleared++;
            add_score(bonus);
            repair_one();
            count_bases();
            sfx_start(4);
            wave_banner(bonus);
            draw_hud();
            wait_frames(60);
            wave++;
            setup_wave();
            strcpy(msg_buf, "ONDA ");
            msg_buf[5] = (char)('0' + (wave / 10) % 10);
            msg_buf[6] = (char)('0' + wave % 10);
            msg_buf[7] = 0;
            msg_timer = 70;
            hud_last_msg = -1;
            prev_input = 0xFFFF;
        }
    }
    /* base destruida: explosao final sobre as instalacoes */
    sfx_start(2);
    wait_frames(46);
    game_state = 3;
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_i;
static int scr_enemy_x, scr_enemy_y;

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    game_state = 0;
    cannon_disabled = 0;
    for (scr_i = 0; scr_i < NBases; scr_i++)
        base_hp[scr_i] = 2;
    count_bases();
    cross_x = 92;
#ifdef GR_MODE
    cross_y = 38;
    scr_enemy_y = 30;
#else
    cross_y = 118;
    scr_enemy_y = 96;
#endif
    scr_enemy_x = 16;
    init_stars();
    draw_scene();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 23, COL_BLUE);
    draw_text_c(2, "BASE DEFENDER", COL_YELLOW, 1);
    rect_fast(0, 10, 128, 1, COL_GREEN);
    draw_text_c(12, "DEFENDA AS INSTALACOES", COL_GREEN, 1);
    draw_text_c(18, "M COMECA O P Q A MIRA", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, 58, COL_BLUE);
    draw_text_c(4, "BASE", COL_YELLOW, 3);
    draw_text_c(22, "DEFENDER", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "DEFENDA AS INSTALACOES", COL_YELLOW, 1);
    draw_text_c(51, "BOMBARDEIROS BOMBAS MISSEIS", COL_GREEN, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "O P Q A MIRA - M DISPARA", COL_GREEN, 1);
#endif
    enemy_active[0] = 1;
    enemy_type[0] = 0;
    enemy_x[0] = scr_enemy_x;
    enemy_y[0] = scr_enemy_y;
    draw_enemy(0);
    draw_crosshair();
    for (;;) {
        scr_input = read_input();
        if ((scr_input & IN_FIRE) && !(scr_prev & IN_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 1) == 0) {  /* bombardeiro no titulo */
            erase_bg(enemy_x[0] - 1, enemy_y[0] - 1, 15, 8);
            scr_enemy_x += 2;
            if (scr_enemy_x > 112)
                scr_enemy_x = 2;
            enemy_x[0] = scr_enemy_x;
            draw_enemy(0);
            draw_crosshair();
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
    draw_text_c(15, "BASE DESTRUIDA", COL_YELLOW, 1);
    draw_text(30, 24, "PONTOS", COL_GREEN, 1);
    draw_num(62, 24, score, 5, COL_YELLOW);
    draw_text(30, 31, "RECORDE", COL_GREEN, 1);
    draw_num(62, 31, hi_score, 5, COL_YELLOW);
    draw_text(30, 38, "ONDA", COL_GREEN, 1);
    draw_num(62, 38, wave, 2, COL_YELLOW);
    draw_text_c(47, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "BASE DESTRUIDA", COL_YELLOW, 1);
    draw_text(30, 86, "PONTOS", COL_GREEN, 1);
    draw_num(62, 86, score, 5, COL_YELLOW);
    draw_text(30, 96, "RECORDE", COL_GREEN, 1);
    draw_num(62, 96, hi_score, 5, COL_YELLOW);
    draw_text(30, 106, "ONDA", COL_GREEN, 1);
    draw_num(62, 106, wave, 2, COL_YELLOW);
    draw_text_c(126, "FOGO VOLTA", COL_GREEN, 1);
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
