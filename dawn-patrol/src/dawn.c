/*
 * DAWN PATROL MC-1000 - conversao para o CCE MC-1000
 * ---------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Dawn Patrol" do catalogo de software
 * do Dick Smith Electronics VZ-200 (jogo de helicoptero, no
 * estilo Chopper/Choplifter) e as regras genericas do genero:
 * voar com inercia, atirar nos predios para libertar os
 * refens, pousar para embarca-los, leva-los de volta a base,
 * desviar de tanques e cacas e cuidar do combustivel.
 * Codigo, desenhos, cenario e sons sao originais, escritos
 * do zero em C (z88dk, alvo +mc1000); nenhum codigo ou
 * grafico de nenhum programa original foi copiado ou
 * consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: helicoptero, predios, tanques
 *    e HUD reescalados. Regras, controles e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander / Moon
 * Patrol, ja no aparelho): modo de jogo do MC-1000 (fita
 * principal com -subtype=gaming, TLOAD, origem 0x0100,
 * entrada 0x0200, pagina 0x0100-0x01FF reinicializada,
 * placar espelhado em MC_SCOREA/MC_SCOREB, IRQ da ROM nao
 * encadeada, IRQ propria de 368 Hz so contando ticks),
 * MC6847 com VRAM direta em 0x8000 e CSS=0 (0=verde solo/
 * colinas, 1=amarelo helicoptero/HUD/sol, 2=azul ceu,
 * 3=vermelho inimigos/alertas), desenho incremental
 * (cenario desenhado uma vez; a camera rola o fundo em
 * passos de 4 px deslocando a VRAM e pintando so a faixa
 * nova; objetos moveis apagados pelo fundo procedural e
 * redesenhados quando mudam), AY-3-8910 direto com reg7
 * reescrito a cada varredura da matriz, e joystick 1 em
 * paralelo a linha Y1 (sobe=I, desce=Q, esquerda=Y,
 * direita=1, fogo=9): quem comeca escolhe o modo -- fogo =
 * joystick (direcoes voam, fogo atira), M/espaco = teclado
 * (Q sobe, A desce, O/P esquerda/direita, M/espaco atira).
 * Sem isso Q (mesmo ponto do "baixo" do joystick) brigaria
 * com a subida.
 *
 * Regras (um jogador):
 *  - Mundo de 448 px com camera: base a esquerda, tres
 *    predios com 4 refens cada a direita.
 *  - Atire num predio ate derruba-lo: os refens saem e
 *    esperam. Pouse perto (devagar!) e eles correm para
 *    embarcar, ate 6 a bordo. Volte e pouse na base para
 *    entrega-los (+100 cada) e reabastecer.
 *  - Tanques patrulham e atiram no helicoptero (+50 se
 *    destruidos); cacas cruzam o ceu (+100). Bater no solo
 *    rapido demais, num predio, num tanque ou num caca, ou
 *    levar um tiro de tanque, perde um helicoptero (e os
 *    refens a bordo). Combustivel acaba: sem motor, desce;
 *    pousado longe da base e sem combustivel, perde o
 *    helicoptero tambem.
 *  - Salvar (ou perder) os 12 refens fecha a missao, com
 *    bonus, e comeca outra mais dificil. 3 helicopteros,
 *    extra a cada 5000 pontos.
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
#define COL_YELLOW  1           /* helicoptero, HUD, sol */
#define COL_BLUE    2           /* ceu */
#define COL_RED     3           /* inimigos, alertas, predios */

#define WORLD_W     448
#define CAM_MAX     (WORLD_W - 128)
#define HELI_W      22
#define CAPACITY    6
#define NBUILD      3
#define PER_BUILD   4
#define MAXHOST     (NBUILD * PER_BUILD)
#define MAXTANK     4
#define MAXBUL      6
#define MAXSHELL    4
#define FUEL_MAX    1024
#define BASE_X0     18          /* heliporto da base */
#define BASE_X1     56
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define GROUND_Y    50
#define HELI_H      9
#define BUILD_H     12
#define BUILD_W     26
#define TANK_H      5
#define HOST_H      6
#define GRAVITY     2
#define THRUST      5
#define VY_MAX      40
#define LAND_VY     26
#define JET_H       5
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define GROUND_Y    166
#define HELI_H      14
#define BUILD_H     24
#define BUILD_W     28
#define TANK_H      8
#define HOST_H      10
#define GRAVITY     3
#define THRUST      7
#define VY_MAX      56
#define LAND_VY     38
#define JET_H       7
#endif

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int heli_x, heli_y;             /* canto sup. esq., mundo/tela */
int heli_x16, heli_y16;         /* 1/16 px */
int vel_x, vel_y;               /* 1/16 px por quadro */
int on_ground;
int facing;                     /* 1 direita, -1 esquerda */
int cam_x;
int score;
int lives;
int mission;                    /* 1, 2, 3... */
int fuel;
int aboard;                     /* refens a bordo */
int rescued;                    /* entregues nesta missao */
int rescued_total;              /* entregues na partida */
int hostages_dead;
int crashed;
int tanks_shot;
int jets_shot;
int buildings_down;
int hostages_boarded;
int shots_fired;
int jet_in;                     /* quadros p/ proximo caca */
int jet_active, jet_x, jet_y, jet_dir;
int bld_x[NBUILD];
signed char bld_hp[NBUILD];
unsigned char host_state[MAXHOST];        /* 0 dentro 1 espera 2 corre
                                   3 a bordo 4 salvo 5 morto */
int host_x[MAXHOST];
unsigned char tank_active[MAXTANK];
int tank_x[MAXTANK];
signed char tank_dir[MAXTANK];
int tank_home[MAXTANK];
unsigned char tank_cool[MAXTANK];
int invuln_frames;
int game_state;                 /* 0 titulo 1 jogo 2 batida 3 fim */
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;
static int fire_cool;
static int prev_input;
static int msg_timer;
static char msg_buf[24];
static unsigned char bul_active[MAXBUL];
static int bul_x[MAXBUL], bul_y[MAXBUL];
static signed char bul_vx[MAXBUL], bul_vy[MAXBUL];
static unsigned char shell_active[MAXSHELL];
static int shell_x[MAXSHELL], shell_y[MAXSHELL];
static signed char shell_vx[MAXSHELL];
static int shell_vy[MAXSHELL];
static int unload_cool;
static int stranded_frames;
static int mission_done;        /* 1 = fechar missao no quadro */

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
 * Canal A: efeitos. Canal B: rotor (periodo pelo empuxo).
 * Ruido no canal C: explosao. Mixer 0x5C: IOA saida, IOB
 * entrada, tons A/B ligados, ruido so no C; a varredura da
 * matriz reescreve o mesmo valor, som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind; /* 1 tiro 2 explosao 3 embarque 4 fanfarra
                        5 acerto 6 pouso */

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
        sfx_frames -= dt;
        /* 1 tiro 2 explosao 3 embarque 4 fanfarra 5 acerto
           6 pouso: periodo por formula, sem tabelas */
        sfx_period = sfx_kind == 1 ? 90 + (7 - sfx_frames) * 55 :
                     sfx_kind == 2 ? 640 - sfx_frames * 13 :
                     sfx_kind == 3 ? 420 - (12 - sfx_frames) * 26 :
                     sfx_kind == 4 ? 255 - ((44 - sfx_frames) >> 3) * 32 :
                     sfx_kind == 5 ? 152 - (14 - sfx_frames) * 6 :
                     480;
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : 10);
    }
    ay_noise(7, sfx_kind == 2 && sfx_frames > 0 ? 13 : 0);
    /* rotor: mais agudo subindo, grave descendo */
    ay_tone(1, engine && sfx_kind != 2 ? 300 + vel_y * 2 : 0,
            engine && sfx_kind != 2 ? 3 : 0);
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
    strcpy(msg_buf, s);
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


/* rolagem da camera: desloca a area de jogo 1 byte (4 px)
 * para a esquerda/direita; o HUD fica parado. */
#ifdef GR_MODE
#asm
_scroll_vram_left:
    ld hl,$81C1
    ld de,$81C0
    ld b,50
scroll_lrow:
    push bc
    ld bc,31
    ldir
    inc hl
    inc de
    pop bc
    djnz scroll_lrow
    ret
_scroll_vram_right:
    ld hl,$81DE
    ld de,$81DF
    ld b,50
scroll_rrow:
    push bc
    ld bc,31
    lddr
    ld bc,33
    add hl,bc
    ld bc,32
    ex de,hl
    add hl,bc
    ex de,hl
    pop bc
    djnz scroll_rrow
    ret
#endasm
#else
#asm
_scroll_vram_left:
    ld hl,$8301
    ld de,$8300
    ld b,168
scroll_lrow:
    push bc
    ld bc,31
    ldir
    inc hl
    inc de
    pop bc
    djnz scroll_lrow
    ret
_scroll_vram_right:
    ld hl,$831E
    ld de,$831F
    ld b,168
scroll_rrow:
    push bc
    ld bc,31
    lddr
    ld bc,33
    add hl,bc
    ld bc,32
    ex de,hl
    add hl,bc
    ex de,hl
    pop bc
    djnz scroll_rrow
    ret
#endasm
#endif
static void scroll_vram_left(void);
static void scroll_vram_right(void);

/* ---------------- cenario: colinas, nuvens, sol ----------
 * Fundo procedural em coordenadas do mundo: colinas verdes,
 * nuvens amarelas e o sol nascendo perto do horizonte. O
 * apagar de um objeto repinta so o fundo sob ele; a rolagem
 * desloca a VRAM e pinta so a faixa nova da borda. */
#define NHILL 5
#define NCLOUD 6
#define SUN_X 96
#ifdef GR_MODE
#define SUN_Y (GROUND_Y - 13)
static const unsigned char hill_x[NHILL] = { 16, 38, 62, 84, 104 };
static const unsigned char hill_w[NHILL] = { 66, 88, 70, 96, 58 };
static const unsigned char hill_h[NHILL] = { 4, 6, 5, 7, 4 };
static const unsigned char cloud_x[NCLOUD] = { 6, 26, 49, 67, 87, 105 };
static const unsigned char cloud_y[NCLOUD] = { 17, 21, 16, 20, 17, 22 };
static const signed char sun_rects[] = {
    2,0,10,2,COL_YELLOW, 0,2,14,3,COL_YELLOW,
    2,5,10,2,COL_YELLOW, 5,2,4,3,COL_RED, 0,0,0,0,0
};
static const signed char cloud_rects[] = {
    2,0,8,1,COL_YELLOW, 0,1,13,1,COL_YELLOW, 0,0,0,0,0
};
#else
#define SUN_Y (GROUND_Y - 34)
static const unsigned char hill_x[NHILL] = { 16, 38, 62, 84, 104 };
static const unsigned char hill_w[NHILL] = { 66, 88, 70, 96, 58 };
static const unsigned char hill_h[NHILL] = { 10, 16, 12, 18, 10 };
static const unsigned char cloud_x[NCLOUD] = { 6, 26, 49, 67, 87, 105 };
static const unsigned char cloud_y[NCLOUD] = { 38, 56, 34, 50, 40, 62 };
static const signed char sun_rects[] = {
    4,0,16,5,COL_YELLOW, 0,5,24,9,COL_YELLOW,
    4,14,16,5,COL_YELLOW, 9,6,6,7,COL_RED, 0,0,0,0,0
};
static const signed char cloud_rects[] = {
    3,0,10,2,COL_YELLOW, 0,2,17,2,COL_YELLOW, 0,0,0,0,0
};
#endif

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

static int eb_x, eb_y, eb_w, eb_h, eb_x2, eb_y2, eb_i;

/* apaga um retangulo (tela) repintando ceu/solo; colinas, sol
 * e nuvens sao redesenhados por draw_objects a cada quadro */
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
}

static void draw_objects(void);

static void draw_scene(void)
{
    erase_bg(0, HUD_H, 128, SCREEN_H - HUD_H);
}

/* ---------------- desenhos dos objetos (originais) -------
 * Sprites como tabelas de retangulos dx,dy,w,h,cor (w=0
 * termina): compacto, e o mesmo desenho espelha pelo rumo. */
static int dr_i, dr_sx;

static void draw_rects_m(const signed char *tbl, int x, int y,
                         int mirror, int width)
{
    dr_tbl = tbl;
    while (dr_tbl[2]) {
        rect_fast(x + (mirror ? width - dr_tbl[0] - dr_tbl[2]
                              : dr_tbl[0]),
                  y + dr_tbl[1], dr_tbl[2], dr_tbl[3],
                  (unsigned char)dr_tbl[4]);
        dr_tbl += 5;
    }
}

#ifdef GR_MODE
static const signed char heli_rects[] = {
    9,1,3,1,COL_YELLOW, 4,2,13,4,COL_YELLOW,
    12,2,5,2,COL_BLUE, 4,5,13,1,COL_RED,
    0,3,5,1,COL_YELLOW, 0,1,2,3,COL_RED,
    15,6,3,1,COL_RED, 5,7,2,1,COL_YELLOW,
    12,7,2,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char tank_rects[] = {
    1,1,12,2,COL_RED, 4,0,6,1,COL_YELLOW,
    0,3,14,2,COL_BLUE, 0,0,0,0,0
};
static const signed char host_rects[] = {
    1,0,2,2,COL_YELLOW, 1,2,2,2,COL_YELLOW, 0,0,0,0,0
};
static const signed char jet_rects[] = {
    0,2,14,2,COL_RED, 11,1,4,2,COL_YELLOW,
    5,0,3,2,COL_RED, 0,0,3,2,COL_YELLOW, 0,0,0,0,0
};
static const signed char bld_rects[] = {
    0,2,26,12,COL_RED, -1,0,28,2,COL_YELLOW,
    3,5,3,3,COL_BLUE, 9,5,3,3,COL_BLUE,
    15,5,3,3,COL_BLUE, 21,5,3,3,COL_BLUE,
    11,8,5,6,COL_BLUE, 0,0,0,0,0
};
static const signed char rubble_rects[] = {
    0,11,26,3,COL_RED, 3,9,8,2,COL_RED,
    16,10,6,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char base_rects[] = {
    0,9,18,15,COL_GREEN, -1,7,20,2,COL_YELLOW,
    2,12,3,3,COL_BLUE, 8,12,3,3,COL_BLUE,
    14,12,3,3,COL_BLUE, 7,18,4,6,COL_BLUE,
    16,0,1,8,COL_YELLOW, 0,0,0,0,0
};
#else
static const signed char heli_rects[] = {
    9,1,3,2,COL_YELLOW, 4,3,14,7,COL_YELLOW,
    12,3,6,4,COL_BLUE, 4,8,14,2,COL_RED,
    0,5,5,2,COL_YELLOW, 0,2,2,5,COL_RED,
    16,9,4,1,COL_RED, 5,11,2,2,COL_YELLOW,
    13,11,2,2,COL_YELLOW, 0,0,0,0,0
};
static const signed char tank_rects[] = {
    1,2,12,3,COL_RED, 4,0,6,2,COL_YELLOW,
    0,5,14,3,COL_BLUE, 2,6,1,1,COL_YELLOW,
    5,6,1,1,COL_YELLOW, 8,6,1,1,COL_YELLOW,
    11,6,1,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char host_rects[] = {
    1,0,2,3,COL_YELLOW, 1,3,2,5,COL_YELLOW, 0,0,0,0,0
};
static const signed char jet_rects[] = {
    0,2,14,2,COL_RED, 11,1,4,2,COL_YELLOW,
    5,0,3,2,COL_RED, 0,0,3,2,COL_YELLOW,
    4,4,5,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char bld_rects[] = {
    0,2,28,24,COL_RED, -1,0,30,2,COL_YELLOW,
    3,5,3,3,COL_BLUE, 9,5,3,3,COL_BLUE,
    15,5,3,3,COL_BLUE, 21,5,3,3,COL_BLUE,
    3,13,3,3,COL_BLUE, 9,13,3,3,COL_BLUE,
    15,13,3,3,COL_BLUE, 21,13,3,3,COL_BLUE,
    12,20,5,6,COL_BLUE, 0,0,0,0,0
};
static const signed char rubble_rects[] = {
    0,21,28,3,COL_RED, 3,19,8,2,COL_RED,
    18,20,6,1,COL_YELLOW, 0,0,0,0,0
};
static const signed char base_rects[] = {
    0,9,18,27,COL_GREEN, -1,7,20,2,COL_YELLOW,
    2,12,3,3,COL_BLUE, 8,12,3,3,COL_BLUE,
    14,12,3,3,COL_BLUE, 7,30,4,6,COL_BLUE,
    16,0,1,8,COL_YELLOW, 0,0,0,0,0
};
#endif

static void draw_heli(void)
{
    dr_sx = heli_x - cam_x;
    if (frame_no & 1)                       /* rotor */
        rect_fast(dr_sx - 3, heli_y, 28, 1, COL_YELLOW);
    else
        rect_fast(dr_sx + 2, heli_y, 18, 1, COL_YELLOW);
    draw_rects_m(heli_rects, dr_sx, heli_y, facing < 0, HELI_W);
    rect_fast(dr_sx + 3, heli_y + HELI_H - 1, 16, 1, COL_YELLOW);
}

static void draw_base(void)
{
    dr_sx = -cam_x;
    if (dr_sx + BASE_X1 < 0 || dr_sx > 127)
        return;
    draw_rects(base_rects, dr_sx, GROUND_Y - BUILD_H - 12);
    rect_fast(dr_sx + 17, GROUND_Y - BUILD_H - 12, 5, 3,
              (frame_no & 8) ? COL_RED : COL_YELLOW);
    rect_fast(dr_sx + BASE_X0, GROUND_Y - 1,
              BASE_X1 - BASE_X0, 1, COL_YELLOW);
    draw_text(dr_sx + 31, GROUND_Y + 2, "H", COL_YELLOW, 1);
}

static void draw_building(int i)
{
    dr_sx = bld_x[i] - cam_x;
    if (dr_sx + BUILD_W < 0 || dr_sx > 127)
        return;
    if (bld_hp[i] > 0) {
        draw_rects(bld_rects, dr_sx, GROUND_Y - BUILD_H - 2);
        if (bld_hp[i] <= 2)                 /* rachaduras */
            rect_fast(dr_sx + 4, GROUND_Y - BUILD_H, 2,
                      BUILD_H - 2, COL_BLUE);
        if (bld_hp[i] <= 1)
            rect_fast(dr_sx + BUILD_W - 7, GROUND_Y - BUILD_H,
                      2, BUILD_H - 2, COL_BLUE);
    } else
        draw_rects(rubble_rects, dr_sx, GROUND_Y - BUILD_H - 2);
}

static void draw_tank(int i)
{
    dr_sx = tank_x[i] - cam_x;
    if (dr_sx + 14 < 0 || dr_sx > 127)
        return;
    draw_rects(tank_rects, dr_sx, GROUND_Y - TANK_H);
    if (heli_x > tank_x[i])                 /* canhao */
        rect_fast(dr_sx + 10, GROUND_Y - TANK_H + 1, 6, 1,
                  COL_YELLOW);
    else
        rect_fast(dr_sx - 2, GROUND_Y - TANK_H + 1, 6, 1,
                  COL_YELLOW);
}

static void draw_hostage(int i)
{
    dr_sx = host_x[i] - cam_x;
    if (dr_sx + 4 < 0 || dr_sx > 127)
        return;
    draw_rects(host_rects, dr_sx, GROUND_Y - HOST_H);
    if (host_state[i] == 2) {               /* correndo */
        plot(dr_sx + ((frame_no >> 1) & 1 ? 0 : 3),
             GROUND_Y - 1, COL_YELLOW);
        plot(dr_sx + ((frame_no >> 1) & 1 ? 3 : 0),
             GROUND_Y - 2, COL_YELLOW);
    } else {                                /* acenando */
        plot(dr_sx + 3, GROUND_Y - HOST_H +
             ((frame_no >> 2) & 1 ? 0 : 1), COL_RED);
        rect_fast(dr_sx, GROUND_Y - 2, 1, 2, COL_YELLOW);
        rect_fast(dr_sx + 3, GROUND_Y - 2, 1, 2, COL_YELLOW);
    }
}

static void draw_jet(void)
{
    draw_rects_m(jet_rects, jet_x - cam_x, jet_y,
                 jet_dir < 0, 14);
    plot(jet_x - cam_x + 7, jet_y + 2,
         (frame_no & 2) ? COL_YELLOW : COL_BLUE);
}

static void explosion(int sx, int y)
{
    rect_fast(sx + 2, y + 2, 18, HELI_H - 4, COL_RED);
    rect_fast(sx + 6, y, 10, HELI_H, COL_YELLOW);
    for (dr_i = 0; dr_i < 6; dr_i++)
        plot(sx + 2 + dr_i * 4, y - 3 + (dr_i & 1) * 3, COL_RED);
}

/* ---------------- HUD ---------------- */
static int hud_i;
static int hud_last_score, hud_last_mission, hud_last_lives;
static int hud_last_fuelw, hud_last_carga, hud_last_msg;
#ifdef GR_MODE
#define HUD_Y1 1
#define HUD_Y2 8
#define FUEL_X 20
#define FUEL_W 32
#else
#define HUD_Y1 2
#define HUD_Y2 11
#define FUEL_X 20
#define FUEL_W 32
#endif

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
    draw_text(2, HUD_Y1, "PONTOS", COL_YELLOW, 1);
    draw_text(54, HUD_Y1, "MISSAO", COL_YELLOW, 1);
    draw_text(2, HUD_Y2, "COMB", COL_YELLOW, 1);
#ifndef GR_MODE
    draw_text(84, HUD_Y2, "RECORDE", COL_GREEN, 1);
    draw_num(112, HUD_Y2, hi_score, 4, COL_GREEN);
#endif
    hud_last_score = hud_last_mission = hud_last_lives = -1;
    hud_last_fuelw = hud_last_carga = hud_last_msg = -1;
}

static void hud_num(int x, int val, int digits, int *last,
                    unsigned char c)
{
    if (val == *last)
        return;
    *last = val;
    rect_fast(x, HUD_Y1, digits * 4, 5, COL_BLUE);
    draw_num(x, HUD_Y1, val, digits, c);
}

static void draw_hud(void)
{
    hud_num(26, score, 5, &hud_last_score, COL_YELLOW);
    hud_num(78, mission, 2, &hud_last_mission, COL_RED);
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(96, HUD_Y1, 30, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 5; hud_i++) {
            rect_fast(96 + hud_i * 6, HUD_Y1 + 1, 5, 2,
                      COL_YELLOW);
            rect_fast(98 + hud_i * 6, HUD_Y1 + 3, 3, 1,
                      COL_YELLOW);
        }
    }
    hud_i = fuel >> 5;
    if (hud_i != hud_last_fuelw) {
        hud_last_fuelw = hud_i;
        rect_fast(FUEL_X, HUD_Y2, FUEL_W, 5, COL_GREEN);
        if (hud_i > 0)
            rect_fast(FUEL_X, HUD_Y2, hud_i, 5,
                      fuel < 200 ? COL_RED : COL_YELLOW);
    }
    hud_i = aboard * 100 + rescued;
    if (msg_timer > 0)
        hud_i = hud_last_carga;     /* mensagem ocupa o lugar */
    if (hud_i != hud_last_carga) {
        hud_last_carga = hud_i;
        rect_fast(FUEL_X + FUEL_W + 3, HUD_Y2, 30, 5, COL_BLUE);
        draw_num(FUEL_X + FUEL_W + 3, HUD_Y2, aboard, 1,
                 COL_YELLOW);
        draw_text(FUEL_X + FUEL_W + 7, HUD_Y2, "/", COL_GREEN, 1);
        draw_num(FUEL_X + FUEL_W + 11, HUD_Y2, rescued, 2,
                 COL_GREEN);
    }
    hud_i = msg_timer > 0 ? 1 : 0;
    if (hud_i != hud_last_msg) {
        hud_last_msg = hud_i;
        rect_fast(58, HUD_Y2, 70, 5, COL_BLUE);
        if (hud_i)
            draw_text(58, HUD_Y2, msg_buf, COL_GREEN, 1);
        else
            hud_last_carga = -1;
    }
}


/* ---------------- logica do jogo ---------------- */
static int pl_input, pl_dt, pl_step, pl_i, pl_j;
static int pl_crash;
static int drawn_heli_sx, drawn_heli_y;
static int drawn_jet_sx, drawn_jet_y;
static int cam_old;

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int overlap_x(int ax, int aw, int bx, int bw)
{
    return ax + aw > bx && ax < bx + bw;
}

static int hit_rect(int x, int y, int rx, int ry, int rw, int rh)
{
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static int heli_center(void)
{
    return heli_x + HELI_W / 2;
}

static int at_base(void)
{
    return on_ground && heli_center() >= BASE_X0 &&
           heli_center() <= BASE_X1;
}

static void jet_schedule(void)
{
    jet_in = clampi(520 - mission * 40, 260, 520) + rnd(300);
}

static void fire_bullet(void)
{
    if (fire_cool > 0 || on_ground)
        return;
    fire_cool = 8;
    shots_fired++;
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (!bul_active[pl_i]) {
            bul_active[pl_i] = 1;
            bul_x[pl_i] = heli_x + (facing > 0 ? HELI_W : -3);
            bul_y[pl_i] = heli_y + HELI_H - 5;
            bul_vx[pl_i] = facing * 5;
            bul_vy[pl_i] = (pl_input & IN_DOWN) ? 4 : 2;
            break;
        }
    sfx_start(1);
}

static void building_down(int i)
{
    buildings_down++;
    for (pl_j = 0; pl_j < PER_BUILD; pl_j++) {
        pl_i = i * PER_BUILD + pl_j;
        if (host_state[pl_i] == 0) {
            host_state[pl_i] = 1;
            host_x[pl_i] = bld_x[i] + BUILD_W + 3 + pl_j * 6;
        }
    }
    set_msg("REFENS LIVRES!");
    hud_last_msg = -1;
    sfx_start(4);
}

static void check_mission_end(void)
{
    if (rescued + hostages_dead >= MAXHOST && aboard == 0)
        mission_done = 1;
}

static void land_heli(void)
{
    on_ground = 1;
    heli_y16 = (GROUND_Y - HELI_H) << 4;
    heli_y = GROUND_Y - HELI_H;
    vel_y = 0;
    vel_x = 0;
    sfx_start(6);
    /* pousar em cima de refem mata o refem */
    for (pl_i = 0; pl_i < MAXHOST; pl_i++)
        if ((host_state[pl_i] == 1 || host_state[pl_i] == 2) &&
            host_x[pl_i] + 3 > heli_x + 2 &&
            host_x[pl_i] < heli_x + HELI_W - 2) {
            host_state[pl_i] = 5;
            hostages_dead++;
            set_msg("REFEM ATINGIDO!");
            hud_last_msg = -1;
        }
    check_mission_end();
}

/* um passo de fisica/mundo; poe pl_crash se bateu */
static void update_world(void)
{
    if (fire_cool > 0) fire_cool--;
    if (invuln_frames > 0) invuln_frames--;
    if (msg_timer > 0) msg_timer--;
    if (unload_cool > 0) unload_cool--;

    /* ---- helicoptero ---- */
    if (on_ground) {
        if ((pl_input & IN_UP) && fuel > 0) {
            on_ground = 0;
            vel_y = -20;
            stranded_frames = 0;
            sfx_start(3);
        } else if (at_base()) {
            fuel = clampi(fuel + 10, 0, FUEL_MAX);
            if (aboard > 0 && unload_cool == 0) {
                unload_cool = 14;
                aboard--;
                rescued++;
                rescued_total++;
                for (pl_i = 0; pl_i < MAXHOST; pl_i++)
                    if (host_state[pl_i] == 3) {
                        host_state[pl_i] = 4;
                        break;
                    }
                add_score(100);
                set_msg("ENTREGUE +100");
                hud_last_msg = -1;
                sfx_start(3);
                check_mission_end();
            }
        } else if (fuel <= 0) {
            if (++stranded_frames > 70) {
                set_msg("SEM COMBUSTIVEL!");
                hud_last_msg = -1;
                pl_crash = 1;
            }
        }
    } else {
        if ((frame_no & 1) == 0 && fuel > 0) {
            fuel--;
            if (fuel == 200) {
                set_msg("COMB BAIXO!");
                hud_last_msg = -1;
            }
        }
        if (pl_input & IN_LEFT) {
            vel_x -= 3;
            facing = -1;
        } else if (pl_input & IN_RIGHT) {
            vel_x += 3;
            facing = 1;
        } else if (vel_x > 0)
            vel_x--;
        else if (vel_x < 0)
            vel_x++;
        vel_x = clampi(vel_x, -36, 36);
        vel_y += GRAVITY;
        if ((pl_input & IN_UP) && fuel > 0)
            vel_y -= THRUST;
        if (pl_input & IN_DOWN)
            vel_y += 3;
        vel_y = clampi(vel_y, -VY_MAX, VY_MAX);
        heli_x16 += vel_x;
        heli_y16 += vel_y;
        if (heli_x16 < 0) { heli_x16 = 0; vel_x = 0; }
        if (heli_x16 > (WORLD_W - HELI_W) << 4) {
            heli_x16 = (WORLD_W - HELI_W) << 4;
            vel_x = 0;
        }
        if (heli_y16 < HUD_H << 4) {
            heli_y16 = HUD_H << 4;
            if (vel_y < 0) vel_y = 0;
        }
        heli_x = heli_x16 >> 4;
        heli_y = heli_y16 >> 4;
        /* pouso ou batida no solo */
        if (heli_y + HELI_H >= GROUND_Y) {
            if (vel_y > LAND_VY || vel_x > 28 || vel_x < -28)
                pl_crash = 1;
            else
                land_heli();
        }
        /* predios e quartel-general sao obstaculos */
        if (!pl_crash && invuln_frames == 0) {
            if (heli_x < 16 &&
                heli_y + HELI_H > GROUND_Y - BUILD_H)
                pl_crash = 1;
            for (pl_i = 0; pl_i < NBUILD && !pl_crash; pl_i++)
                if (bld_hp[pl_i] > 0 &&
                    overlap_x(heli_x + 3, HELI_W - 6,
                              bld_x[pl_i], BUILD_W) &&
                    heli_y + HELI_H > GROUND_Y - BUILD_H)
                    pl_crash = 1;
            for (pl_i = 0; pl_i < MAXTANK && !pl_crash; pl_i++)
                if (tank_active[pl_i] &&
                    overlap_x(heli_x + 3, HELI_W - 6,
                              tank_x[pl_i], 14) &&
                    heli_y + HELI_H > GROUND_Y - TANK_H)
                    pl_crash = 1;
        }
    }

    /* camera segue, em passos de 4 px */
    cam_x = clampi(heli_x - 53, 0, CAM_MAX) & ~3;

    /* ---- refens ---- */
    for (pl_i = 0; pl_i < MAXHOST; pl_i++) {
        if (host_state[pl_i] == 1) {
            if (on_ground && aboard < CAPACITY &&
                host_x[pl_i] > heli_center() - 46 &&
                host_x[pl_i] < heli_center() + 46)
                host_state[pl_i] = 2;
        } else if (host_state[pl_i] == 2) {
            if (!on_ground || aboard >= CAPACITY)
                host_state[pl_i] = 1;
            else if (host_x[pl_i] < heli_center() - 2)
                host_x[pl_i]++;
            else if (host_x[pl_i] > heli_center() + 2)
                host_x[pl_i]--;
            else {
                host_state[pl_i] = 3;
                aboard++;
                hostages_boarded++;
                sfx_start(3);
                if (aboard >= CAPACITY) {
                    set_msg("CARGA CHEIA! BASE");
                    hud_last_msg = -1;
                }
            }
        }
    }

    /* ---- tanques ---- */
    for (pl_i = 0; pl_i < MAXTANK; pl_i++) {
        if (!tank_active[pl_i])
            continue;
        if (mission >= 3 || (frame_no & 1))
            tank_x[pl_i] += tank_dir[pl_i];
        if (tank_x[pl_i] > tank_home[pl_i] + 26)
            tank_dir[pl_i] = -1;
        if (tank_x[pl_i] < tank_home[pl_i] - 26)
            tank_dir[pl_i] = 1;
        if (tank_cool[pl_i] > 0)
            tank_cool[pl_i]--;
        else if (invuln_frames == 0 &&
                 heli_x > tank_x[pl_i] - 105 &&
                 heli_x < tank_x[pl_i] + 105 &&
                 heli_y + HELI_H < GROUND_Y - 2) {
            for (pl_j = 0; pl_j < MAXSHELL; pl_j++)
                if (!shell_active[pl_j]) {
                    shell_active[pl_j] = 1;
                    shell_x[pl_j] = tank_x[pl_i] + 7;
                    shell_y[pl_j] = GROUND_Y - TANK_H - 2;
                    shell_vx[pl_j] =
                        heli_center() > tank_x[pl_i] + 7 ? 3 : -3;
                    shell_vy[pl_j] = clampi(-52 - mission * 4,
                                            -76, -52);
                    break;
                }
            tank_cool[pl_i] = clampi(95 - mission * 8, 45, 95)
                              + rnd(40);
        }
    }

    /* ---- caca ---- */
    if (!jet_active) {
        if (--jet_in <= 0) {
            jet_active = 1;
            jet_dir = rnd(2) ? 1 : -1;
            jet_x = jet_dir > 0 ? cam_x - 18 : cam_x + 140;
            jet_y = HUD_H + 4 + rnd(14);
            if (jet_x < 0) jet_x = 0;
            if (jet_x > WORLD_W - 16) jet_x = WORLD_W - 16;
        }
    } else {
        jet_x += jet_dir * 3;
        if (jet_x < cam_x - 24 || jet_x > cam_x + 152 ||
            jet_x < -16 || jet_x > WORLD_W) {
            jet_active = 0;
            jet_schedule();
        } else if (!pl_crash && invuln_frames == 0 &&
                   overlap_x(heli_x + 3, HELI_W - 6, jet_x, 14) &&
                   heli_y + HELI_H - 2 > jet_y &&
                   heli_y + 2 < jet_y + JET_H)
            pl_crash = 1;
    }

    /* ---- tiros do helicoptero ---- */
    for (pl_i = 0; pl_i < MAXBUL; pl_i++) {
        if (!bul_active[pl_i])
            continue;
        bul_x[pl_i] += bul_vx[pl_i];
        bul_y[pl_i] += bul_vy[pl_i];
        if (bul_x[pl_i] < 0 || bul_x[pl_i] > WORLD_W ||
            bul_y[pl_i] >= GROUND_Y) {
            if (bul_y[pl_i] >= GROUND_Y) {
            }
            bul_active[pl_i] = 0;
            continue;
        }
        if (jet_active && hit_rect(bul_x[pl_i], bul_y[pl_i],
                                   jet_x, jet_y, 14, JET_H)) {
            bul_active[pl_i] = 0;
            jet_active = 0;
            jet_schedule();
            jets_shot++;
            add_score(100);
            sfx_start(5);
            continue;
        }
        for (pl_j = 0; pl_j < MAXTANK; pl_j++)
            if (tank_active[pl_j] &&
                hit_rect(bul_x[pl_i], bul_y[pl_i], tank_x[pl_j],
                         GROUND_Y - TANK_H, 14, TANK_H)) {
                bul_active[pl_i] = 0;
                tank_active[pl_j] = 0;
                tanks_shot++;
                add_score(50);
                sfx_start(5);
                break;
            }
        if (!bul_active[pl_i])
            continue;
        for (pl_j = 0; pl_j < NBUILD; pl_j++)
            if (bld_hp[pl_j] > 0 &&
                hit_rect(bul_x[pl_i], bul_y[pl_i], bld_x[pl_j],
                         GROUND_Y - BUILD_H, BUILD_W, BUILD_H)) {
                bul_active[pl_i] = 0;
                if (--bld_hp[pl_j] <= 0)
                    building_down(pl_j);
                else
                    sfx_start(5);
                break;
            }
    }

    /* ---- tiros dos tanques ---- */
    for (pl_i = 0; pl_i < MAXSHELL; pl_i++) {
        if (!shell_active[pl_i])
            continue;
        shell_x[pl_i] += shell_vx[pl_i];
        shell_vy[pl_i] += 4;
        shell_y[pl_i] += shell_vy[pl_i] >> 4;
        if (shell_y[pl_i] >= GROUND_Y - 2 ||
            shell_x[pl_i] < 0 || shell_x[pl_i] > WORLD_W) {
            if (shell_y[pl_i] >= GROUND_Y - 2) {
            }
            shell_active[pl_i] = 0;
        } else if (!pl_crash && invuln_frames == 0 &&
                   hit_rect(shell_x[pl_i] + 1, shell_y[pl_i] + 1,
                            heli_x, heli_y, HELI_W, HELI_H))
            pl_crash = 1;
    }
}

/* apaga os objetos moveis nas posicoes desenhadas (camera
 * antiga); predios/base sao redesenhados por cima */
static void erase_world(int wx, int y, int w, int h)
{
    erase_bg(wx - cam_x, y, w, h);
}

static void erase_objects(void)
{
    erase_bg(drawn_heli_sx - 3, drawn_heli_y - 1, HELI_W + 6,
             HELI_H + 2);
    if (jet_active)
        erase_bg(drawn_jet_sx - 2, drawn_jet_y - 1, 18, JET_H + 2);
    for (pl_i = 0; pl_i < MAXTANK; pl_i++)
        if (tank_active[pl_i])
            erase_world(tank_x[pl_i] - 2, GROUND_Y - TANK_H - 1,
                     18, TANK_H + 1);
    for (pl_i = 0; pl_i < MAXHOST; pl_i++)
        if (host_state[pl_i] == 1 || host_state[pl_i] == 2)
            erase_world(host_x[pl_i] - 1, GROUND_Y - HOST_H,
                     6, HOST_H);
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (bul_active[pl_i])
            erase_world(bul_x[pl_i] - 5, bul_y[pl_i] - 3,
                     10, 6);
    for (pl_i = 0; pl_i < MAXSHELL; pl_i++)
        if (shell_active[pl_i])
            erase_world(shell_x[pl_i] - 3, shell_y[pl_i] - 4,
                     8, 8);
}

static void draw_objects(void)
{
    draw_rects(sun_rects, SUN_X - cam_x, SUN_Y);
    for (pl_i = 0; pl_i < NCLOUD; pl_i++)
        draw_rects(cloud_rects, (cloud_x[pl_i] << 2) - cam_x,
                   cloud_y[pl_i]);
    for (pl_i = 0; pl_i < NHILL; pl_i++)
        rect_fast((hill_x[pl_i] << 2) - cam_x, GROUND_Y - hill_h[pl_i],
                  hill_w[pl_i], hill_h[pl_i], COL_GREEN);
    draw_base();
    for (pl_i = 0; pl_i < NBUILD; pl_i++)
        draw_building(pl_i);
    for (pl_i = 0; pl_i < MAXTANK; pl_i++)
        if (tank_active[pl_i])
            draw_tank(pl_i);
    for (pl_i = 0; pl_i < MAXHOST; pl_i++)
        if (host_state[pl_i] == 1 || host_state[pl_i] == 2)
            draw_hostage(pl_i);
    if (jet_active) {
        draw_jet();
        drawn_jet_sx = jet_x - cam_x;
        drawn_jet_y = jet_y;
    }
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        if (bul_active[pl_i]) {
            rect_fast(bul_x[pl_i] - cam_x, bul_y[pl_i], 4, 1,
                      COL_YELLOW);
            plot(bul_x[pl_i] - cam_x + (bul_vx[pl_i] > 0 ? 4 : -1),
                 bul_y[pl_i], COL_RED);
        }
    for (pl_i = 0; pl_i < MAXSHELL; pl_i++)
        if (shell_active[pl_i]) {
            rect_fast(shell_x[pl_i] - cam_x, shell_y[pl_i], 2, 2,
                      COL_RED);
            plot(shell_x[pl_i] - cam_x, shell_y[pl_i] - 1,
                 COL_YELLOW);
        }
    /* invulneravel apos renascer: pisca */
    if (invuln_frames == 0 || (frame_no & 4))
        draw_heli();
    drawn_heli_sx = heli_x - cam_x;
    drawn_heli_y = heli_y;
}

static void reset_mission(void)
{
    rescued = 0;
    hostages_dead = 0;
    aboard = 0;
    mission_done = 0;
    for (pl_i = 0; pl_i < NBUILD; pl_i++) {
        bld_x[pl_i] = 196 + pl_i * 100;
        bld_hp[pl_i] = 4 + (mission > 2 ? 2 : mission - 1);
    }
    for (pl_i = 0; pl_i < MAXHOST; pl_i++) {
        host_state[pl_i] = 0;
        host_x[pl_i] = 200 + (pl_i / PER_BUILD) * 100;
    }
    for (pl_i = 0; pl_i < MAXTANK; pl_i++) {
        tank_home[pl_i] = 158 + pl_i * 90;
        tank_x[pl_i] = tank_home[pl_i];
        tank_dir[pl_i] = (pl_i & 1) ? -1 : 1;
        tank_active[pl_i] = pl_i < 1 + mission ? 1 : 0;
        tank_cool[pl_i] = 120 + pl_i * 60;
    }
    jet_active = 0;
    jet_in = 600;
}

static void reset_run(int fresh)
{
    for (pl_i = 0; pl_i < MAXBUL; pl_i++)
        bul_active[pl_i] = 0;
    for (pl_i = 0; pl_i < MAXSHELL; pl_i++)
        shell_active[pl_i] = 0;
    jet_active = 0;
    heli_x = 24;
    heli_y = GROUND_Y - HELI_H;
    heli_x16 = heli_x << 4;
    heli_y16 = heli_y << 4;
    vel_x = 0;
    vel_y = 0;
    on_ground = 1;
    facing = 1;
    cam_x = 0;
    fuel = FUEL_MAX;
    fire_cool = 0;
    unload_cool = 0;
    stranded_frames = 0;
    invuln_frames = fresh ? 0 : 70;
    prev_input = 0xFFFF;
    drawn_heli_sx = heli_x;
    drawn_heli_y = heli_y;
    drawn_jet_sx = -30;
    drawn_jet_y = HUD_H;
    draw_hud_frame();
    draw_scene();
    draw_objects();
    draw_hud();
}

/* partida inteira; devolve quando acabam os helicopteros */
static void play_game(void)
{
    score = 0;
    lives = 3;
    mission = 1;
    rescued_total = 0;
    crashed = 0;
    tanks_shot = 0;
    jets_shot = 0;
    buildings_down = 0;
    hostages_boarded = 0;
    shots_fired = 0;
    next_extra = 5000;
    msg_timer = 0;
    mirror_score();
    game_state = 1;
    reset_mission();
    reset_run(1);
    set_msg("RESGATE OS REFENS");
    hud_last_msg = -1;

    while (lives > 0) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        if (pl_input & IN_FIRE)
            fire_bullet();
        prev_input = pl_input;

        erase_objects();
        cam_old = cam_x;
        pl_crash = 0;
        for (pl_step = 0; pl_step < pl_dt && !pl_crash; pl_step++)
            update_world();
        /* rolagem da camera */
        pl_i = cam_x - cam_old;
        if (pl_i >= 4 || pl_i <= -4) {
            if (pl_i > 16 || pl_i < -16) {
                draw_scene();       /* salto: repinta o fundo */
            } else {
                while (pl_i >= 4) {
                    scroll_vram_left();
                    pl_i -= 4;
                }
                while (pl_i <= -4) {
                    scroll_vram_right();
                    pl_i += 4;
                }
                pl_i = cam_x - cam_old;
                if (pl_i > 0)
                    erase_bg(128 - pl_i, HUD_H, pl_i,
                             SCREEN_H - HUD_H);
                else
                    erase_bg(0, HUD_H, -pl_i, SCREEN_H - HUD_H);
            }
        }
        if (pl_crash) {
            game_state = 2;
            crashed++;
            lives--;
            if (aboard > 0) {
                hostages_dead += aboard;
                for (pl_i = 0; pl_i < MAXHOST; pl_i++)
                    if (host_state[pl_i] == 3)
                        host_state[pl_i] = 5;
                aboard = 0;
            }
            draw_objects();
            erase_bg(heli_x - cam_x - 3, heli_y - 1, HELI_W + 6,
                     HELI_H + 2);
            explosion(heli_x - cam_x, heli_y);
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
                check_mission_end();
                if (mission_done) {
                    mission++;
                    reset_mission();
                }
                reset_run(0);
                set_msg("PREPARE-SE!");
                hud_last_msg = -1;
            }
            continue;
        }
        if (mission_done) {
            pl_i = 300 + rescued * 25;
            mission++;
            add_score(pl_i);
            reset_mission();
            reset_run(0);
            set_msg("MISSAO CUMPRIDA!");
            hud_last_msg = -1;
            sfx_start(4);
            continue;
        }
        draw_objects();
        draw_hud();
        sfx_tick(pl_dt, on_ground ? 0 : 1);
    }
    game_state = 3;
}

/* ---------------- telas ---------------- */
static int scr_input, scr_armed, scr_i;
static int scr_jet_x;

static void title_screen(void)
{
    scr_armed = 0;
    game_state = 0;
    cam_x = 0;
    facing = 1;
    invuln_frames = 0;
    mission = 1;
    reset_mission();
    /* enfeite: predio derrubado com refens, tanque, heli */
    bld_hp[0] = 0;
    bld_x[0] = 88;
    for (scr_i = 0; scr_i < PER_BUILD; scr_i++) {
        host_state[scr_i] = 1;
        host_x[scr_i] = 66 + scr_i * 6;
    }
    tank_active[0] = 1;
    tank_x[0] = 104;
    heli_x = 26;
    heli_y = GROUND_Y - HELI_H - (SCREEN_H > 64 ? 34 : 12);
    heli_x16 = heli_x << 4;
    heli_y16 = heli_y << 4;
    on_ground = 0;
    jet_active = 1;
    jet_dir = -1;
    jet_y = HUD_H + (SCREEN_H > 64 ? 30 : 12);
    scr_jet_x = 96;
    jet_x = scr_jet_x;
    draw_scene();
    draw_objects();
#ifdef GR_MODE
    rect_fast(0, 0, 128, 24, COL_BLUE);
    draw_text_c(1, "DAWN", COL_YELLOW, 2);
    draw_text_c(12, "PATROL", COL_RED, 2);
    rect_fast(0, 23, 128, 1, COL_GREEN);
    rect_fast(0, 57, 128, 7, COL_BLUE);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
#else
    rect_fast(0, 0, 128, 48, COL_BLUE);
    draw_text_c(3, "DAWN", COL_YELLOW, 3);
    draw_text_c(21, "PATROL", COL_RED, 3);
    rect_fast(0, 40, 128, 1, COL_GREEN);
    draw_text_c(44, "RESGATE OS REFENS E VOLTE A BASE",
                COL_YELLOW, 1);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "Q A SOBE DESCE O P VOA M ATIRA",
                COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if (!(scr_input & IN_FIRE))
            scr_armed = 1;
        else if (scr_armed) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            jet_active = 0;
            return;
        }
        if ((frame_no & 1) == 0) {      /* caca cruzando */
            erase_bg(scr_jet_x - 2, jet_y - 1, 18, JET_H + 2);
            scr_jet_x -= 2;
            if (scr_jet_x < -18)
                scr_jet_x = 130;
            jet_x = scr_jet_x;
            draw_jet();
            drawn_jet_sx = scr_jet_x;
            drawn_jet_y = jet_y;
        }
        if ((frame_no & 3) == 0) {      /* rotor girando */
            erase_bg(heli_x - 3, heli_y - 1, HELI_W + 6,
                     HELI_H + 2);
            draw_heli();
        }
        frame_wait();
        frame_no++;
    }
}

static void game_over_screen(void)
{
    scr_armed = 0;
#ifdef GR_MODE
#define GO_Y 8
#define GO_S 1
#else
#define GO_Y 58
#define GO_S 2
#endif
    rect_fast(14, GO_Y, 100, 48 + GO_S * 14, COL_GREEN);
    rect_fast(16, GO_Y + 2, 96, 44 + GO_S * 14, COL_BLUE);
    draw_text_c(GO_Y + 5, "FIM DE JOGO", COL_YELLOW, GO_S);
    draw_text(28, GO_Y + 16 + GO_S * 6, "PONTOS", COL_GREEN, 1);
    draw_num(56, GO_Y + 16 + GO_S * 6, score, 5, COL_YELLOW);
    draw_text(28, GO_Y + 23 + GO_S * 6, "RECORDE", COL_GREEN, 1);
    draw_num(56, GO_Y + 23 + GO_S * 6, hi_score, 5, COL_YELLOW);
    draw_text(28, GO_Y + 30 + GO_S * 6, "SALVOS", COL_GREEN, 1);
    draw_num(56, GO_Y + 30 + GO_S * 6, rescued_total, 3,
             COL_YELLOW);
    draw_text_c(GO_Y + 38 + GO_S * 6, "FOGO VOLTA", COL_GREEN, 1);
    for (;;) {
        scr_input = read_input();
        if (!(scr_input & IN_FIRE))
            scr_armed = 1;
        else if (scr_armed)
            return;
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
