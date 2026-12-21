/*
 * HOPPY MC-1000 - conversao homebrew para o CCE MC-1000
 * -----------------------------------------------------
 * Base declarada: "Hoppy", titulo do catalogo Dick Smith
 * Electronics (DSE) para o VZ-200, e as regras genericas do
 * genero de atravessar rua e rio pulando entre faixas
 * (transito embaixo, troncos/tartarugas em cima, ninhos na
 * margem oposta). Implementacao original, escrita do zero em
 * C (z88dk, alvo +mc1000): nenhum codigo, grafico ou som do
 * original (nem de Frogger) foi copiado; desenhos, faixas,
 * ritmos e sons sao proprios, feitos para o MC-1000.
 *
 * Duas versoes de video do mesmo jogo (ver README):
 *  - CG6: 128x192, 4 cores, 6 kB de VRAM (porta 0x80=0x98).
 *  - GR: 64x64 pontos logicos, 4 cores, desenhados com pixel
 *    dobrado no modo GR do MC-1000 (GM2 do MC6847, 128x64
 *    fisicos, 2 kB de VRAM, porta 0x80=0x88), compilada com
 *    -DGR_MODE. Mesmas regras, controles e ritmo; muda so a
 *    resolucao do desenho (faixas e sapo mais grossos, HUD
 *    simplificado).
 *
 * Motor no padrao dos portes MC-1000 do Marcelo (Freeway v2,
 * HERO, River Raid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina de variaveis 0x0100-0x01FF reinicializada na
 *    partida (musica/shape desligados com 0xFF, MC_JOB/MC_JOBM
 *    = RET, placar espelhado em MC_SCOREA/MC_SCOREB) e IRQ da
 *    ROM NAO encadeada; IRQ propria de 368 Hz so conta ticks.
 *  - MC6847 em CG6: 128x192, 4 cores, VRAM direta em 0x8000,
 *    porta 0x80 = 0x98 (CG6, CSS=0: verde/amarelo/azul/
 *    vermelho). Verde = margens, canteiro e sapo; azul = agua
 *    e paineis; amarelo = troncos, faixas da rua e HUD;
 *    vermelho = olhos do sapo, carros e o xadrez azul/vermelho
 *    que faz o asfalto escuro da rua.
 *  - Desenho incremental: o fundo (margens, rio, rua com
 *    xadrez e tracejado) e pintado uma vez; a cada quadro so
 *    os retangulos anteriores dos objetos e do sapo sao
 *    repintados com o fundo da faixa e os objetos redesenhados
 *    na posicao nova. Nada de apagar a tela inteira.
 *  - AY-3-8910 direto (0x20 endereco, 0x40 leitura, 0x60
 *    escrita), reg7 reescrito a cada varredura da matriz.
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (cima/baixo/lados); M/espaco =
 *    teclado (Q sobe, A desce, O/P lados). Sem isso Q geraria
 *    sobe+desce e cancelaria.
 *
 * Regras (um jogador):
 *  - Pulos de uma faixa (ou 8 px para o lado) por vez.
 *  - Rua: 5 faixas de carros/caminhoes; encostar perde vida.
 *  - Canteiro central seguro. Rio: 5 faixas de troncos e uma
 *    de tartarugas que mergulham; cair na agua perde vida, e
 *    o tronco/tartaruga carrega o sapo (sair da tela tambem
 *    perde vida).
 *  - Chegar a um dos 5 ninhos da margem oposta pontua e volta
 *    ao inicio; ninho ocupado ou margem fora do ninho perde
 *    vida. Completar os 5 sobe de fase (mais rapido, menos
 *    tempo). Tempo por sapo com barra embaixo; zerar perde
 *    vida. Pontos: avancar de faixa 10, ninho 50 + segundos
 *    restantes, fase completa 500. Vida extra a cada 5000.
 *    3 vidas iniciais.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0
#define COL_YELLOW  1
#define COL_BLUE    2
#define COL_RED     3

#define ROWS        13          /* 0 inicio .. 12 ninhos */
#define LANES       10          /* 0-4 rua, 5-9 rio */
#define MAXOBJ      28
#define HOP_FRAMES  4

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);
static void rect_hw(int x, int y, int w, int h, unsigned char c);
#ifndef GR_MODE
static void fill_rect(int x, int y, int w, int h,
                      unsigned char pat0, unsigned char pat1);
extern const unsigned char pat_tab[4];
#endif

/* estado exposto (o smoke test le pelo .map) */
int frog_x, frog_y;
int frog_row;
int score;
int lives;
int level_no;
int nests_filled;
int deaths;
int hops;
int time_left;
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static int max_row;
static int nests[5];
static int hopping, hop_t, hop_fx, hop_fy, hop_tx, hop_ty;
static int hop_trow, carry_acc;
static int prev_input, hop_pause;

/* rect_fast em assembly, reaproveitado do Freeway v2; plot e
 * um rect_fast 1x1 (economia de codigo p/ caber nos 16 KB) */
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

_rect_hw:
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

#ifdef GR_MODE
/* GR: 64x64 pontos logicos; cada ponto logico ocupa 2 pixels
 * fisicos lado a lado no modo GM2 (128x64, 32 bytes/linha).
 * Byte de VRAM = 2 pontos logicos duplicados (2bpp cada). */
static int fg_x, fg_y, fg_w, fg_h, fg_bx0, fg_bx1, fg_row;
static unsigned char fg_pat, fg_mfirst, fg_mlast;
static unsigned char *fg_p;

static void fill_gr(int gx, int gy, int gw, int gh, unsigned char c)
{
    fg_x = gx; fg_y = gy; fg_w = gw; fg_h = gh;
    fg_pat = (unsigned char)(c * 0x55);
    if (fg_x < 0) { fg_w += fg_x; fg_x = 0; }
    if (fg_y < 0) { fg_h += fg_y; fg_y = 0; }
    if (fg_x + fg_w > 64) fg_w = 64 - fg_x;
    if (fg_y + fg_h > 64) fg_h = 64 - fg_y;
    if (fg_w <= 0 || fg_h <= 0) return;
    fg_bx0 = fg_x >> 1;
    fg_bx1 = (fg_x + fg_w - 1) >> 1;
    fg_mfirst = (fg_x & 1) ? 0x0F : 0xFF;
    fg_mlast = ((fg_x + fg_w) & 1) ? 0xF0 : 0xFF;
    if (fg_bx0 == fg_bx1) fg_mfirst &= fg_mlast;
    for (fg_row = 0; fg_row < fg_h; fg_row++) {
        fg_p = (unsigned char *)(0x8000 + (fg_y + fg_row) * 32 + fg_bx0);
        *fg_p = (unsigned char)((*fg_p & ~fg_mfirst) |
                                (fg_pat & fg_mfirst));
        if (fg_bx1 > fg_bx0) {
            if (fg_bx1 > fg_bx0 + 1)
                memset(fg_p + 1, fg_pat, fg_bx1 - fg_bx0 - 1);
            fg_p += fg_bx1 - fg_bx0;
            *fg_p = (unsigned char)((*fg_p & ~fg_mlast) |
                                    (fg_pat & fg_mlast));
        }
    }
}

/* coordenadas logicas do jogo (128x192) -> GR (64x64) */
static void rect_fast(int x, int y, int w, int h, unsigned char c)
{
    int gw = (w + 1) >> 1;
    int gh = (h + 2) / 3;
    if (gw < 1) gw = 1;
    if (gh < 1) gh = 1;
    fill_gr(x >> 1, y / 3, gw, gh, c);
}

static void plot(int x, int y, unsigned char c)
{
    fill_gr(x >> 1, y / 3, 1, 1, c);
}
#else
extern int fr_x;
extern unsigned char fr_y, fr_w, fr_h, fr_pat0, fr_pat1;
static void fill_rect_asm(void);
static void rect_fast(int x, int y, int w, int h, unsigned char c)
{
    fr_x = x;
    fr_y = (unsigned char)y;
    fr_w = (unsigned char)w;
    fr_h = (unsigned char)h;
    fr_pat0 = fr_pat1 = pat_tab[c & 3];
    fill_rect_asm();
}

static void plot(int x, int y, unsigned char c)
{
    rect_fast(x, y, 1, 1, c);
}
#endif

/* ---------------- fonte 3x5 original ---------------- */

struct glyph { char ch; unsigned int bits; };
static const struct glyph font[] = {
    {' ', 0x0000},
    {'0', 0x7B6F}, {'1', 0x2C97}, {'2', 0x73E7}, {'3', 0x72CF},
    {'4', 0x5BC9}, {'5', 0x79CF}, {'6', 0x79EF}, {'7', 0x7292},
    {'8', 0x7BEF}, {'9', 0x7BCF},
    {'A', 0x2BED}, {'B', 0x6BAE}, {'C', 0x3923}, {'D', 0x6B6E},
    {'E', 0x79A7}, {'F', 0x79A4}, {'G', 0x396B}, {'H', 0x5BED},
    {'I', 0x7497}, {'J', 0x126A}, {'K', 0x5BAD}, {'L', 0x4927},
    {'M', 0x5FED}, {'N', 0x5FFD}, {'O', 0x2B6A}, {'P', 0x6BA4},
    {'Q', 0x2B73}, {'R', 0x6BAD}, {'S', 0x388E}, {'T', 0x7492},
    {'U', 0x5B6F}, {'V', 0x5B6A}, {'Y', 0x5A92},
    {'-', 0x01C0}, {'!', 0x2482},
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

static void draw_num(int x, int y, int value, int digits,
                     unsigned char c)
{
    for (dn_i = digits - 1; dn_i >= 0; dn_i--) {
        dn_buf[dn_i] = (char)('0' + value % 10);
        value /= 10;
    }
    dn_buf[digits] = 0;
    draw_text(x, y, dn_buf, c, 1);
}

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
 * Canal A: efeitos. Ruido no canal C: mergulho/morte.
 * Mixer 0x5C: IOA saida, IOB entrada, tom A ligado, tom C
 * desligado, ruido so no C; a varredura reescreve o mesmo
 * valor no reg7, entao som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 pulo 2 morte 3 ninho 4 fase 5 bip */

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
    if (sfx_frames > 0 && sfx_kind >= 2 && sfx_kind <= 4 &&
        kind == 1)
        return;
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 5 : (kind == 2) ? 30 :
                 (kind == 3) ? 26 : (kind == 4) ? 44 : 6;
}

static int sfx_period, sfx_vol;

static void sfx_tick(int dt)
{
    if (sfx_frames > 0) {
        sfx_period = 95; sfx_vol = 10;
        sfx_frames -= dt;
        if (sfx_kind == 1)
            sfx_period = 420 - sfx_frames * 55;   /* pulo sobe */
        else if (sfx_kind == 2)
            sfx_period = 120 + (30 - sfx_frames) * 16;
        else if (sfx_kind == 3) {
            static const int notes3[4] = { 255, 191, 152, 127 };
            sfx_period = notes3[(26 - sfx_frames) >> 3 > 3 ? 3 :
                                (26 - sfx_frames) >> 3];
        } else if (sfx_kind == 4) {
            static const int notes4[6] = { 255, 191, 152, 127, 95, 95 };
            sfx_period = notes4[(44 - sfx_frames) >> 3];
            sfx_vol = 11;
        }
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_vol);
    }
    if (sfx_kind == 2 && sfx_frames > 0)
        ay_noise(9, 12);
    else
        ay_noise(16, 0);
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
    next_frame += 18;                   /* ~20 fps */
    if ((int)(ticks - next_frame) > 18)
        next_frame = ticks;
    while ((int)(ticks - next_frame) < 0) {
        if (++fw_guard > 20000U) {
            next_frame = ticks;
            break;
        }
    }
}

/* sprites do sapo (tests/gen_sprites.py), desenhos originais */
static const unsigned char spr_frog[] = {
    0x30,0x30,0x0C,0x0C,0x3C,0x00,0x3C,0x00,
    0x0F,0x00,0xF0,0x00,0x3F,0x00,0xFC,0x00,
    0xFF,0x04,0xFF,0x10,0xFF,0x00,0xFF,0x00,
    0x3C,0x00,0x3C,0x00,0xF0,0x00,0x0F,0x00,
};
static const unsigned char spr_frog_hop[] = {
    0x30,0x30,0x0C,0x0C,0x3C,0x00,0x3C,0x00,
    0x0F,0x00,0xF0,0x00,0x0F,0x00,0xF0,0x00,
    0x0F,0x01,0xF0,0x40,0x0F,0x00,0xF0,0x00,
    0x30,0x00,0x0C,0x00,0xC0,0x00,0x03,0x00,
};
static void blit_sprite(int x, int y, int wb, int h,
                        const unsigned char *spr, int mirror);
#asm
_blit_sprite:
    push ix
    ld ix,0
    add ix,sp
    ld a,(ix+4)         ; mirror
    ld (bs_mirror),a
    ld l,(ix+6)         ; spr
    ld h,(ix+7)
    ld (bs_spr),hl
    ld a,(ix+8)         ; h
    ld (bs_h),a
    ld a,(ix+10)        ; wb
    ld (bs_wb),a
    ld l,(ix+12)        ; y
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$8000
    add hl,de
    ld a,(ix+14)        ; x
    ld b,a
    srl a
    srl a
    ld e,a
    ld d,0
    add hl,de
    ld (bs_dst),hl
    ld a,b
    and 3
    add a,a
    ld (bs_shift),a
    pop ix
bs_row:
    xor a
    ld (bs_pm),a
    ld (bs_pd),a
    ld (bs_col),a
bs_col_loop:
    xor a
    ld (bs_m),a
    ld (bs_d),a
    ld a,(bs_col)
    ld b,a
    ld a,(bs_wb)
    cp b
    jr z,bs_have
    jr c,bs_have
    ld a,(bs_mirror)
    or a
    jr z,bs_idx_ok
    ld a,(bs_wb)
    dec a
    sub b
    ld b,a
bs_idx_ok:
    ld a,b
    add a,a
    ld e,a
    ld d,0
    ld hl,(bs_spr)
    add hl,de
    ld a,(hl)
    ld (bs_m),a
    inc hl
    ld a,(hl)
    ld (bs_d),a
    ld a,(bs_mirror)
    or a
    jr z,bs_have
    ld a,(bs_m)
    call bs_mirror_byte
    ld (bs_m),a
    ld a,(bs_d)
    call bs_mirror_byte
    ld (bs_d),a
bs_have:
    ld a,(bs_shift)
    or a
    jr z,bs_noshift
    ld b,a
    ld a,(bs_m)
    call bs_shr
    ld c,a
    ld a,(bs_shift)
    ld b,a
    ld a,8
    sub b
    ld b,a
    ld a,(bs_pm)
    call bs_shl
    or c
    ld (bs_om),a
    ld a,(bs_shift)
    ld b,a
    ld a,(bs_d)
    call bs_shr
    ld c,a
    ld a,(bs_shift)
    ld b,a
    ld a,8
    sub b
    ld b,a
    ld a,(bs_pd)
    call bs_shl
    or c
    ld (bs_od),a
    jr bs_write
bs_noshift:
    ld a,(bs_m)
    ld (bs_om),a
    ld a,(bs_d)
    ld (bs_od),a
bs_write:
    ld a,(bs_om)
    or a
    jr z,bs_next
    ld hl,(bs_dst)
    ld a,(bs_col)
    ld e,a
    ld d,0
    add hl,de
    ld a,(bs_om)
    cpl
    and (hl)
    ld b,a
    ld a,(bs_od)
    or b
    ld (hl),a
bs_next:
    ld a,(bs_m)
    ld (bs_pm),a
    ld a,(bs_d)
    ld (bs_pd),a
    ld a,(bs_col)
    inc a
    ld (bs_col),a
    ld b,a
    ld a,(bs_wb)
    cp b
    jp nc,bs_col_loop
    ld hl,(bs_spr)
    ld a,(bs_wb)
    add a,a
    ld e,a
    ld d,0
    add hl,de
    ld (bs_spr),hl
    ld hl,(bs_dst)
    ld de,32
    add hl,de
    ld (bs_dst),hl
    ld a,(bs_h)
    dec a
    ld (bs_h),a
    jp nz,bs_row
    ret
bs_mirror_byte:
    ld b,a
    srl a
    srl a
    and $33
    ld c,a
    ld a,b
    sla a
    sla a
    and $CC
    or c
    rlca
    rlca
    rlca
    rlca
    ret
bs_shr:
    srl a
    djnz bs_shr
    ret
bs_shl:
    sla a
    djnz bs_shl
    ret
bs_dst: dw 0
bs_spr: dw 0
bs_wb: db 0
bs_h: db 0
bs_shift: db 0
bs_mirror: db 0
bs_col: db 0
bs_m: db 0
bs_d: db 0
bs_pm: db 0
bs_pd: db 0
bs_om: db 0
bs_od: db 0
#endasm



/* fill_rect: retangulo CG6 com padrao alternado por linha
 * (pat0/pat1; iguais = solido, EA/AE = xadrez da rua).
 * Parametros em globais fr_*; recorta x em 0..127. */
int fr_x;
unsigned char fr_y, fr_w, fr_h, fr_pat0, fr_pat1;
static void fill_rect_asm(void);
#asm
_fill_rect_asm:
    ld hl,(_fr_x)
    bit 7,h
    jr z,fr_xok
    ld a,(_fr_w)
    ld e,a
    ld d,0
    add hl,de
    bit 7,h
    ret nz
    ld a,h
    or l
    ret z
    ld a,l
    ld (_fr_w),a
    ld hl,0
    ld (_fr_x),hl
fr_xok:
    ld a,(_fr_x)
    cp 128
    ret nc
    ld b,a
    ld a,(_fr_w)
    or a
    ret z
    add a,b
    cp 129
    jr c,fr_wok
    ld a,128
    sub b
    ld (_fr_w),a
fr_wok:
    ld a,(_fr_h)
    or a
    ret z
    ld a,(_fr_x)
    and 3
    ld e,a
    ld d,0
    ld hl,fr_m1tab
    add hl,de
    ld a,(hl)
    ld (fr_mfirst),a
    ld a,(_fr_x)
    ld b,a
    ld a,(_fr_w)
    add a,b
    and 3
    ld e,a
    ld hl,fr_m2tab
    add hl,de
    ld a,(hl)
    ld (fr_mlast),a
    ld a,(_fr_x)
    srl a
    srl a
    ld (fr_bx0),a
    ld b,a
    ld a,(_fr_x)
    ld c,a
    ld a,(_fr_w)
    add a,c
    dec a
    srl a
    srl a
    sub b
    ld (fr_n),a             ; bytes-1
    ld a,(_fr_y)
    ld l,a
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$8000
    add hl,de
    ld a,(fr_bx0)
    ld e,a
    ld d,0
    add hl,de
    ld (fr_dst),hl
    ld a,(_fr_pat0)
    ld (fr_pat),a
    ld a,(_fr_pat0)
    ld b,a
    ld a,(_fr_pat1)
    xor b
    ld (fr_patxor),a
    ld a,(_fr_h)
    ld (fr_rows),a
fr_row:
    ld hl,(fr_dst)
    ld a,(fr_n)
    or a
    jr z,fr_single
    ld a,(fr_mfirst)
    ld b,a
    cpl
    and (hl)
    ld c,a
    ld a,(fr_pat)
    and b
    or c
    ld (hl),a
    inc hl
    ld a,(fr_n)
    dec a
    jr z,fr_last
    ld b,a
    ld a,(fr_pat)
fr_mid:
    ld (hl),a
    inc hl
    djnz fr_mid
fr_last:
    ld a,(fr_mlast)
    ld b,a
    cpl
    and (hl)
    ld c,a
    ld a,(fr_pat)
    and b
    or c
    ld (hl),a
    jr fr_next
fr_single:
    ld a,(fr_mfirst)
    ld b,a
    ld a,(fr_mlast)
    and b
    ld b,a
    cpl
    and (hl)
    ld c,a
    ld a,(fr_pat)
    and b
    or c
    ld (hl),a
fr_next:
    ld hl,(fr_dst)
    ld de,32
    add hl,de
    ld (fr_dst),hl
    ld a,(fr_pat)
    ld b,a
    ld a,(fr_patxor)
    xor b
    ld (fr_pat),a
    ld a,(fr_rows)
    dec a
    ld (fr_rows),a
    jr nz,fr_row
    ret
fr_m1tab: db $FF,$3F,$0F,$03
fr_m2tab: db $FF,$C0,$F0,$FC
fr_dst: dw 0
fr_bx0: db 0
fr_n: db 0
fr_rows: db 0
fr_mfirst: db 0
fr_mlast: db 0
fr_pat: db 0
fr_patxor: db 0
#endasm

#ifndef GR_MODE
const unsigned char pat_tab[4] = { 0x00, 0x55, 0xAA, 0xFF };
static void fill_rect(int x, int y, int w, int h,
                      unsigned char pat0, unsigned char pat1)
{
    fr_x = x;
    fr_y = (unsigned char)y;
    fr_w = (unsigned char)w;
    fr_h = (unsigned char)h;
    fr_pat0 = pat0;
    fr_pat1 = pat1;
    fill_rect_asm();
}
#endif

/* sapo: sprite 8x8 no CG6, desenho 4x3 pontos no GR */
static void draw_frog(int x, int y, int hopping)
{
#ifdef GR_MODE
    int gx = x >> 1, gy = y / 3;
    (void)hopping;
    fill_gr(gx, gy + 1, 4, 2, COL_GREEN);
    fill_gr(gx + 1, gy + 2, 2, 1, COL_YELLOW);
    fill_gr(gx, gy, 1, 1, COL_RED);
    fill_gr(gx + 3, gy, 1, 1, COL_RED);
#else
    blit_sprite(x, y, 2, 8, hopping ? spr_frog_hop : spr_frog, 0);
#endif
}

#ifdef GR_MODE
/* texto nativo do GR (64x64): fonte 3x5, avanco 4*escala */
static void draw_text_gr(int gx, int gy, const char *str,
                         unsigned char c, int scale)
{
    const char *s;
    const struct glyph *g;
    int r, col;
    unsigned int mask;
    for (s = str; *s; s++) {
        g = font;
        while (g->ch && g->ch != *s) g++;
        mask = 0x4000;
        for (r = 0; r < 5; r++)
            for (col = 0; col < 3; col++, mask >>= 1)
                if (g->bits & mask)
                    fill_gr(gx + col * scale, gy + r * scale,
                            scale, scale, c);
        gx += scale << 2;
    }
}

static void draw_text_c_gr(int gy, const char *str,
                           unsigned char c, int scale)
{
    draw_text_gr((64 - ((int)strlen(str) * 4 * scale - scale)) >> 1,
                 gy, str, c, scale);
}

static void draw_num_gr(int gx, int gy, int value, int digits,
                        unsigned char c)
{
    char buf[6];
    int i;
    for (i = digits - 1; i >= 0; i--) {
        buf[i] = (char)('0' + value % 10);
        value /= 10;
    }
    buf[digits] = 0;
    draw_text_gr(gx, gy, buf, c, 1);
}
#endif

/* ---------------- fundo e faixas ----------------
 * y: 0-15 HUD, 16-31 ninhos, 32-91 rio (5 faixas de 12),
 * 92-103 canteiro, 104-163 rua (5 faixas de 12), 164-175
 * margem de partida, 176-191 painel do tempo.
 * Linha do sapo r: y = 166 - 12*r (r=0 partida, 6 canteiro,
 * 12 ninhos). Faixa 0-4 = rua de baixo p/ cima (topo
 * 152-12*i), faixa 5-9 = rio de baixo p/ cima (topo
 * 80-12*(i-5)). */
static int row_y(int r) { return 166 - r * 12; }
#define lane_top(lane) ((lane) < 5 ? 152 - (lane) * 12 \
                                   : 80 - ((lane) - 5) * 12)

/* byte de fundo da linha y na coluna de byte bx (4 px) */
static unsigned char bg_byte(int y, int bx)
{
    if (y < 16) return 0xAA;            /* HUD azul */
    if (y < 32) return 0x00;            /* ninhos: verde */
    if (y < 92) return 0xAA;            /* rio azul */
    if (y < 104) return 0x00;           /* canteiro verde */
    if (y < 164)                        /* rua: xadrez azul/vermelho */
        return (y & 1) ? 0xAF : 0xFA;  /* tracejado: ver bg_rect */
    if (y < 176) return 0x00;           /* partida verde */
    return 0xAA;                        /* painel azul */
}

/* repinta o fundo num retangulo (apagar incremental).
 * CG6: retangulo expandido p/ alinhamento de byte e linhas
 * preenchidas com memset/memcpy (o laco em C por byte custava
 * segundos na tela de titulo). GR: mesmo desenho em pontos
 * logicos 64x64. */
#ifdef GR_MODE
static const unsigned char checker_gr[34] = {
    0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,
    0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,
    0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,
    0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,0xFA,0xAF,
    0xFA,0xAF
};
static const unsigned char dash_gr[36] = {
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA
};

static void bg_rect(int x, int y, int w, int h)
{
    int gx = x >> 1, gy = y / 3;
    int gw = (w + 1) >> 1, gh = (h + 2) / 3;
    int x2, bx0, nbytes, row, ly;
    unsigned char *p;
    if (gw < 1) gw = 1;
    if (gh < 1) gh = 1;
    if (gx + gw <= 0 || gx >= 64 || gy < 0) return;
    if (gx < 0) { gw += gx; gx = 0; }
    x2 = gx + gw;
    if (x2 > 64) x2 = 64;
    gx &= ~1;
    x2 = (x2 + 1) & ~1;
    if (x2 > 64) x2 = 64;
    if (gy + gh > 64) gh = 64 - gy;
    bx0 = gx >> 1;
    nbytes = (x2 - gx) >> 1;
    for (row = 0; row < gh; row++) {
        ly = (gy + row) * 3;
        p = (unsigned char *)(0x8000 + (gy + row) * 32 + bx0);
        if (ly >= 104 && ly < 164) {
            if (gy + row == 39 || gy + row == 43 ||
                gy + row == 47 || gy + row == 51)
                memcpy(p, dash_gr + (bx0 & 3), nbytes);
            else
                memcpy(p, checker_gr + ((bx0 + gy + row) & 1),
                       nbytes);
        } else {
            memset(p, (ly >= 16 && ly < 32) || (ly >= 92 && ly < 104) ||
                      (ly >= 164 && ly < 176) ? 0x00 : 0xAA, nbytes);
        }
    }
}
#else
static const unsigned char dash_pat[36] = {
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA, 0x55,0x55,0xFA,0xFA,
    0x55,0x55,0xFA,0xFA
};

static void bg_rect(int x, int y, int w, int h)
{
    int x2, bx0, nbytes, row, yy;
    if (x + w <= 0 || x >= 128 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    x2 = x + w;
    if (x2 > 128) x2 = 128;
    x &= ~3;
    x2 = (x2 + 3) & ~3;
    if (x2 > 128) x2 = 128;
    bx0 = x >> 2;
    nbytes = (x2 - x) >> 2;
    for (row = 0; row < h; row++) {
        yy = y + row;
        if (yy == 115 || yy == 127 || yy == 139 || yy == 151)
            memcpy((unsigned char *)(0x8000 + yy * 32 + bx0),
                   dash_pat + (bx0 & 3), nbytes);
        else
            memset((unsigned char *)(0x8000 + yy * 32 + bx0),
                   bg_byte(yy, 0), nbytes);
    }
}
#endif

/* ---------------- objetos das faixas ---------------- */
#define OBJ_CAR    0
#define OBJ_LOG    1
#define OBJ_TURTLE 2

struct obj {
    int type, lane, x16, len, dir, speed;
    int prev_x, prev_y, active;
    int y, col, vel;
};
static int lane_first[LANES], lane_count[LANES];
struct obj objs[MAXOBJ];
static struct obj *cur_o;

/* faixa: tipo, direcao, velocidade base (1/16 px/quadro),
 * comprimento, quantidade, espacamento, cor do corpo */
struct lane_def {
    unsigned char type, dir, speed, len, count, spacing, col;
};
static const struct lane_def lane_defs[LANES] = {
    /* rua, de baixo para cima */
    {OBJ_CAR, 0, 11, 16, 2, 64, COL_RED},
    {OBJ_CAR, 1, 15, 24, 2, 64, COL_YELLOW},
    {OBJ_CAR, 0, 13, 16, 2, 64, COL_GREEN},
    {OBJ_CAR, 1, 19, 16, 2, 64, COL_RED},
    {OBJ_CAR, 0, 17, 24, 2, 64, COL_YELLOW},
    /* rio, de baixo para cima (faixa 6 = tartarugas) */
    {OBJ_LOG,    1,  9, 32, 2, 64, COL_YELLOW},
    {OBJ_TURTLE, 0, 10, 16, 2, 64, COL_GREEN},
    {OBJ_LOG,    1, 12, 24, 2, 64, COL_YELLOW},
    {OBJ_LOG,    0, 11, 32, 2, 64, COL_YELLOW},
    {OBJ_LOG,    1, 14, 24, 2, 64, COL_YELLOW},
};

static int level_bonus(void)
{
    int b = (level_no - 1) * 2;
    return b > 10 ? 10 : b;
}

static void init_objs(void)
{
    int lane, k, n = 0;
    memset(objs, 0, sizeof(objs));
    for (lane = 0; lane < LANES; lane++) {
        const struct lane_def *d = &lane_defs[lane];
        lane_first[lane] = n;
        lane_count[lane] = d->count;
        for (k = 0; k < d->count && n < MAXOBJ; k++, n++) {
            cur_o = &objs[n];
            cur_o->type = d->type;
            cur_o->lane = lane;
            cur_o->len = d->len;
            cur_o->dir = d->dir ? 1 : -1;
            cur_o->speed = d->speed;
            cur_o->x16 = ((lane * 29 + k * d->spacing) % 160 - 16) << 4;
            cur_o->y = lane_top(lane) + 1;
            cur_o->col = d->col;
            cur_o->vel = cur_o->dir * (cur_o->speed + level_bonus());
            cur_o->prev_x = -64;
            cur_o->prev_y = cur_o->y;
            cur_o->active = 1;
        }
    }
}

#define obj_x(o) ((o)->x16 >> 4)

/* tartarugas mergulham em ciclo: 0 fora, 1 avisando, 2 mergulhada */
static int turtle_state(struct obj *o)
{
    int ph = (frame_no + o->lane * 37 +
              ((o->x16 >> 8) & 63)) & 255;
    if (o->type != OBJ_TURTLE) return 0;
    return ph > 225 ? 2 : ph > 205 ? 1 : 0;
}

static void move_objs(int dt)
{
    int i;
    cur_o = objs;
    for (i = 0; i < MAXOBJ; i++, cur_o++) {
        if (!cur_o->active) continue;
        cur_o->x16 += dt == 1 ? cur_o->vel :
                      dt == 2 ? cur_o->vel + cur_o->vel :
                                cur_o->vel + cur_o->vel + cur_o->vel;
        if (cur_o->dir > 0 && obj_x(cur_o) > 128)
            cur_o->x16 = -(cur_o->len << 4);
        if (cur_o->dir < 0 && obj_x(cur_o) + cur_o->len < 0)
            cur_o->x16 = 128 << 4;
    }
}

/* ---------------- desenho dos objetos ---------------- */
static int dr_x, dr_y, dr_i, dr_len, dr_dir, dr_col, dr_type;

static void draw_car(void)
{
#ifdef GR_MODE
    int gx = dr_x >> 1, gy = dr_y / 3, gw = dr_len >> 1;
    fill_gr(gx, gy + 1, gw, 2, (unsigned char)dr_col);
    if (dr_len > 16)
        fill_gr(gx + (dr_dir > 0 ? 0 : gw - 6), gy, 6, 1, COL_YELLOW);
    else
        fill_gr(gx + 2, gy, 4, 1, COL_BLUE);
    fill_gr(gx + 1, gy + 3, gw - 2, 1, COL_BLUE);
#else
    rect_fast(dr_x, dr_y + 2, dr_len, 6,
              (unsigned char)dr_col);                   /* corpo */
    if (dr_len > 16)                                    /* caminhao */
        rect_fast(dr_x + (dr_dir > 0 ? 1 : dr_len - 13),
                  dr_y, 12, 4, COL_YELLOW);             /* carga */
    else
        rect_fast(dr_x + 4, dr_y, 8, 4, COL_BLUE);      /* cabine */
    rect_fast(dr_x + 2, dr_y + 8, dr_len - 4, 2, COL_BLUE);
                                                        /* rodas/base */
#endif
}

static void draw_log(void)
{
#ifdef GR_MODE
    fill_gr(dr_x >> 1, dr_y / 3, dr_len >> 1, 3, COL_YELLOW);
    fill_gr(dr_x >> 1, dr_y / 3 + 1, dr_len >> 1, 1, COL_GREEN);
#else
    rect_fast(dr_x, dr_y + 1, dr_len, 8, COL_YELLOW);
    rect_fast(dr_x, dr_y + 4, dr_len, 2, COL_GREEN);    /* veio */
#endif
}

static void draw_turtles(void)
{
    int st = turtle_state(cur_o);
#ifdef GR_MODE
    {
        int gx = dr_x >> 1, gy = dr_y / 3;
        if (st == 2) {
            fill_gr(gx + 1, gy + 1, 2, 1, COL_GREEN);
            fill_gr(gx + 5, gy + 2, 2, 1, COL_GREEN);
            return;
        }
        fill_gr(gx, gy + (st == 1 ? 1 : 0), 3, 3 - (st == 1), COL_GREEN);
        fill_gr(gx + 4, gy + (st == 1 ? 1 : 0), 3, 3 - (st == 1),
                COL_GREEN);
    }
#else
    dr_x = dr_x; dr_y = dr_y;
    if (st == 2) {                                      /* mergulhada */
        for (dr_i = 0; dr_i < dr_len; dr_i += 4)
            plot(dr_x + dr_i + 1, dr_y + 4 + (dr_i & 4 ? 1 : 0),
                 COL_GREEN);                            /* ondinhas */
        return;
    }
    for (dr_i = 0; dr_i < 2; dr_i++) {
        int tx = dr_x + dr_i * 8;
        int ty = dr_y + (st == 1 ? 3 : 1);
        rect_fast(tx + 1, ty + 1, 6, 6, COL_GREEN);     /* casco */
    }
#endif
}

static void draw_obj(void)
{
    if (dr_type == OBJ_CAR) draw_car();
    else if (dr_type == OBJ_LOG) draw_log();
    else draw_turtles();
}

/* ninhos, flores do canteiro e grama (redesenhados apos apagar) */
static const unsigned char nest_x[5] = { 8, 32, 56, 80, 104 };

static void draw_nests_deco(void)
{
    int i;
    for (i = 0; i < 5; i++) {
        int nx = nest_x[i];
        rect_fast(nx - 3, 18, 14, 1, COL_YELLOW);
        rect_fast(nx - 3, 30, 14, 1, COL_YELLOW);
        rect_fast(nx - 3, 18, 1, 13, COL_YELLOW);
        rect_fast(nx + 10, 18, 1, 13, COL_YELLOW);
        if (nests[i])
            draw_frog(nx, 22, 0);
    }
    for (i = 0; i < 8; i++) {                           /* flores */
        plot(6 + i * 16, 96 + (i & 1) * 4, COL_YELLOW);
        plot(14 + i * 16, 100 - (i & 1) * 4, COL_RED);
        plot(10 + i * 16, 168 + (i & 1) * 4, COL_YELLOW);
    }
}

/* ---------------- HUD e painel do tempo ---------------- */
static int hud_score, hud_lives, hud_level, hud_time, hud_force;
static int hud_time_w;

static void mirror_score(void)
{
    int a = score / 10, b = hi_score / 10;
    *(volatile unsigned char *)0x0123 =
        (unsigned char)(a > 255 ? 255 : a);
    *(volatile unsigned char *)0x0124 =
        (unsigned char)(b > 255 ? 255 : b);
}

static void add_score(int points)
{
    score += points;
    if (score > 30000)
        score = 30000;
    if (score >= next_extra) {
        next_extra = next_extra >= 30000 ? 32767
                                         : next_extra + 5000;
        if (lives < 6)
            lives++;
        sfx_start(4);
    }
}

static void hud_num(int x, int y, int value, int digits)
{
    rect_fast(x, y, digits << 2, 5, COL_BLUE);
    draw_num(x, y, value, digits, COL_YELLOW);
}

static void draw_hud(void)
{
#ifdef GR_MODE
    /* HUD do GR: pontos, fase e sapos das vidas, sem rotulos */
    if (hud_force) {
        fill_gr(0, 0, 64, 6, COL_BLUE);
        fill_gr(0, 5, 64, 1, COL_GREEN);
        draw_text_gr(22, 0, "F", COL_GREEN, 1);
        hud_score = hud_lives = hud_level = -1;
    }
    if (score != hud_score) {
        hud_score = score;
        fill_gr(0, 0, 23, 5, COL_BLUE);
        draw_num_gr(1, 0, score, 5, COL_YELLOW);
        mirror_score();
    }
    if (level_no != hud_level) {
        hud_level = level_no;
        fill_gr(26, 0, 8, 5, COL_BLUE);
        draw_num_gr(26, 0, level_no > 99 ? 99 : level_no, 2,
                    COL_YELLOW);
    }
    if (lives != hud_lives) {
        int i;
        hud_lives = lives;
        fill_gr(35, 0, 29, 5, COL_BLUE);
        for (i = 0; i < lives && i < 5; i++)
            draw_frog(72 + i * 10, 0, 0);
    }
#else
    if (hud_force) {
        rect_fast(0, 0, 128, 16, COL_BLUE);
        rect_fast(0, 15, 128, 1, COL_GREEN);
        {
            static const struct txt labels[] = {
                {2, 5, COL_GREEN, 1, "PONTOS"},
                {58, 5, COL_GREEN, 1, "FASE"},
                {92, 5, COL_GREEN, 1, "VIDAS"}
            };
            draw_texts(labels, 3);
        }
        hud_score = hud_lives = hud_level = -1;
    }
    if (score != hud_score) {
        hud_score = score;
        hud_num(28, 5, score, 5);
        mirror_score();
    }
    if (level_no != hud_level) {
        hud_level = level_no;
        hud_num(78, 5, level_no > 99 ? 99 : level_no, 2);
    }
    if (lives != hud_lives) {
        hud_lives = lives;
        hud_num(116, 5, lives, 1);
    }
#endif
}

static int time_max;

static void draw_time_panel(void)
{
    int w;
#ifdef GR_MODE
    if (hud_force) {
        fill_gr(0, 58, 64, 6, COL_BLUE);
        fill_gr(0, 58, 64, 1, COL_GREEN);
        fill_gr(1, 60, 62, 3, COL_GREEN);
        hud_time = -1;
        hud_time_w = -1;
    }
    if (time_left != hud_time && (hud_force || time_left <= 200 ||
        (time_left & 15) == 0)) {
        hud_time = time_left;
        w = time_max > 0 ? ((time_left >> 4) * 60) / (time_max >> 4) : 0;
        if (w == hud_time_w && time_left > 200) return;
        hud_time_w = w;
        if (w > 60) w = 60;
        if (w < 0) w = 0;
        fill_gr(2, 61, 60, 1, COL_BLUE);
        if (w > 0)
            fill_gr(2, 61, w, 1,
                    time_left > 200 ? COL_YELLOW : COL_RED);
    }
#else
    if (hud_force) {
        rect_fast(0, 176, 128, 16, COL_BLUE);
        rect_fast(0, 176, 128, 1, COL_GREEN);
        draw_text(2, 182, "TEMPO", COL_GREEN, 1);
        rect_fast(26, 181, 96, 7, COL_GREEN);
        hud_time = -1;
        hud_time_w = -1;
    }
    if (time_left != hud_time && (hud_force || time_left <= 200 ||
        (time_left & 15) == 0)) {
        hud_time = time_left;
        w = time_max > 0 ? ((time_left >> 4) * 94) / (time_max >> 4) : 0;
        if (w == hud_time_w && time_left > 200) return;
        hud_time_w = w;
        if (w > 94) w = 94;
        if (w < 0) w = 0;
        rect_fast(27, 182, 94, 5, COL_BLUE);
        if (w > 0)
            rect_fast(27, 182, w, 5,
                      time_left > 200 ? COL_YELLOW : COL_RED);
    }
#endif
}

static void draw_background(void)
{
    bg_rect(0, 16, 128, 160);
    draw_nests_deco();
    hud_force = 1;
    draw_hud();
    draw_time_panel();
    hud_force = 0;
}

/* quadro: apaga posicoes anteriores, desenha as novas */
static int prev_frog_x, prev_frog_y;

static void erase_rect(int x, int y, int w, int h)
{
    /* faixa solida: um retangulo; rua em xadrez ou retangulo
     * cruzando fronteira de faixa: bg_rect */
    if ((y >= 104 && y < 164) ||
        (y < 32 && y + h > 32) || (y < 92 && y + h > 92) ||
        (y < 104 && y + h > 104) || (y < 164 && y + h > 164) ||
        (y < 176 && y + h > 176))
        bg_rect(x, y, w, h);
    else if (y >= 32 && y < 92)
        rect_fast(x, y, w, h, COL_BLUE);
    else if (y >= 16 && y < 176)
        rect_fast(x, y, w, h, COL_GREEN);
    else
        rect_fast(x, y, w, h, COL_BLUE);
}

static void draw_scene(void)
{
    int i;
    cur_o = objs;
    for (i = 0; i < MAXOBJ; i++, cur_o++) {
        if (!cur_o->active) continue;
#ifdef GR_MODE
        if (cur_o->lane < 5)
            bg_rect(cur_o->prev_x, cur_o->prev_y, cur_o->len, 10);
        else
            fill_gr(cur_o->prev_x >> 1, cur_o->prev_y / 3,
                    (cur_o->len >> 1) + 1, 4, COL_BLUE);
#else
        if (cur_o->lane < 5)    /* rua: xadrez */
            fill_rect(cur_o->prev_x, cur_o->prev_y, cur_o->len, 10,
                      (cur_o->prev_y & 1) ? 0xAF : 0xFA,
                      (cur_o->prev_y & 1) ? 0xFA : 0xAF);
        else                    /* rio: azul solido */
            fill_rect(cur_o->prev_x, cur_o->prev_y, cur_o->len, 10,
                      0xAA, 0xAA);
#endif
    }
    erase_rect(prev_frog_x, prev_frog_y, 8, 8);
    /* ninhos/flores so sao apagados pelo sapo: redesenha so
     * quando ele se moveu (a maioria dos quadros, nao) */
    if (frog_x != prev_frog_x || frog_y != prev_frog_y)
        draw_nests_deco();
    cur_o = objs;
    for (i = 0; i < MAXOBJ; i++, cur_o++) {
        if (!cur_o->active) continue;
        dr_x = obj_x(cur_o);
        dr_y = cur_o->y;
        dr_len = cur_o->len;
        dr_dir = cur_o->dir;
        dr_col = cur_o->col;
        dr_type = cur_o->type;
        draw_obj();
        cur_o->prev_x = dr_x;
        cur_o->prev_y = dr_y;
    }
    if (frog_x >= 0 && frog_x <= 120)
        draw_frog(frog_x, frog_y, hopping);
    prev_frog_x = frog_x;
    prev_frog_y = frog_y;
    draw_hud();
    draw_time_panel();
}

/* ---------------- regras ---------------- */
static void reset_frog(void)
{
    frog_row = 0;
    frog_x = 60;
    frog_y = row_y(0);
    prev_frog_x = frog_x;
    prev_frog_y = frog_y;
    max_row = 0;
    hopping = 0;
    hop_pause = 0;
    carry_acc = 0;
    time_max = 1200 - (level_no - 1) * 100;
    if (time_max < 700) time_max = 700;
    time_left = time_max;
}

/* apoio no rio: objeto que carrega o sapo, ou 0 */
static struct obj *support_obj(void)
{
    int i, cx = frog_x + 4;
    int lane = frog_row - 7 + 5;        /* linhas 7-11 -> faixas 5-9 */
    for (i = lane_first[lane];
         i < lane_first[lane] + lane_count[lane]; i++) {
        cur_o = &objs[i];
        if (!cur_o->active) continue;
        if (turtle_state(cur_o) == 2) continue;
        if (cx >= obj_x(cur_o) + 1 &&
            cx <= obj_x(cur_o) + cur_o->len - 2)
            return cur_o;
    }
    return 0;
}

/* resultado do quadro: 0 segue, 1 morreu, 2 ninho, 3 fase completa */
static int uw_result, uw_input, uw_dt;

static void land_check(void)
{
    int i;
    if (frog_row == 12) {                       /* margem dos ninhos */
        for (i = 0; i < 5; i++)
            if (!nests[i] && frog_x >= nest_x[i] - 5 &&
                frog_x <= nest_x[i] + 5) {
                nests[i] = 1;
                nests_filled++;
                add_score(50 + time_left / 20);
                uw_result = nests_filled >= 5 ? 3 : 2;
                return;
            }
        uw_result = 1;
        return;
    }
    if (frog_row >= 7 && frog_row <= 11 && !support_obj())
        uw_result = 1;                          /* caiu na agua */
}

static void start_hop(int dx, int drow)
{
    int tx = frog_x + dx;
    int trow = frog_row + drow;
    if (tx < 0 || tx > 120 || trow < 0 || trow > 12) return;
    hopping = 1;
    hop_t = 0;
    hop_fx = frog_x; hop_fy = frog_y;
    hop_tx = tx; hop_trow = trow;
    hop_ty = row_y(trow);
    hops++;
    sfx_start(1);
}

static void update_world(void)
{
    int step, i;
    uw_result = 0;
    for (step = 0; step < uw_dt && !uw_result; step++) {
        frame_no++;
        move_objs(1);
        if (time_left > 0) time_left--;
        if (time_left <= 0) { uw_result = 1; break; }
        if (time_left == 200) sfx_start(5);

        if (hopping) {
            hop_t++;
            frog_x = hop_fx + (hop_tx - hop_fx) * hop_t / HOP_FRAMES;
            frog_y = hop_fy + (hop_ty - hop_fy) * hop_t / HOP_FRAMES;
            if (hop_t >= HOP_FRAMES) {
                hopping = 0;
                hop_pause = 2;
                frog_x = hop_tx;
                frog_row = hop_trow;
                frog_y = row_y(frog_row);
                if (frog_row > max_row) {
                    add_score(10 * (frog_row - max_row));
                    max_row = frog_row;
                }
                land_check();
            }
            continue;
        }

        /* novo pulo primeiro: da para escapar do carro/agua
         * pulando no ultimo instante */
        if (hop_pause > 0) hop_pause--;
        if (hop_pause == 0) {
            int dir = uw_input & (MOVE_UP | MOVE_DOWN |
                                  MOVE_LEFT | MOVE_RIGHT);
            if (dir) {
                if (dir & MOVE_UP) start_hop(0, 1);
                else if (dir & MOVE_DOWN) start_hop(0, -1);
                else if (dir & MOVE_LEFT) start_hop(-8, 0);
                else if (dir & MOVE_RIGHT) start_hop(8, 0);
                if (hopping) continue;
            }
        }

        /* parado: carro atropela, tronco carrega, agua afoga */
        if (frog_row >= 1 && frog_row <= 5) {
            int lane = frog_row - 1;
            for (i = lane_first[lane];
                 i < lane_first[lane] + lane_count[lane]; i++) {
                cur_o = &objs[i];
                if (!cur_o->active) continue;
                if (frog_x + 1 < obj_x(cur_o) + cur_o->len - 1 &&
                    obj_x(cur_o) + 1 < frog_x + 7) {
                    uw_result = 1;
                    break;
                }
            }
            if (uw_result) break;
        } else if (frog_row >= 7 && frog_row <= 11) {
            struct obj *sup = support_obj();
            if (!sup) { uw_result = 1; break; }
            carry_acc += sup->vel;
            while (carry_acc >= 16) { frog_x++; carry_acc -= 16; }
            while (carry_acc <= -16) { frog_x--; carry_acc += 16; }
            if (frog_x < 0 || frog_x > 120) {
                uw_result = 1;
                break;
            }
        }

    }
    prev_input = uw_input;
}

static int pg_i;
static unsigned int pg_last, pg_now;

static void death_animation(void)
{
    sfx_start(2);
    for (pg_i = 0; pg_i < 18; pg_i++) {
        move_objs(1);
        frame_no++;
        draw_scene();
        if (frog_x >= 0 && frog_x <= 120) {
            int s = pg_i < 6 ? pg_i : 6;
            rect_fast(frog_x - s, frog_y - s, 8 + s * 2, 1, COL_RED);
            rect_fast(frog_x - s, frog_y + 7 + s, 8 + s * 2, 1,
                      COL_RED);
            rect_fast(frog_x + 3, frog_y + 3, 2, 2, COL_RED);
        }
        sfx_tick(1);
        frame_wait();
    }
    sound_off();
}

static void nest_animation(int complete)
{
    sfx_start(complete ? 4 : 3);
    for (pg_i = 0; pg_i < (complete ? 30 : 16); pg_i++) {
        move_objs(1);
        frame_no++;
        draw_scene();
        sfx_tick(1);
        frame_wait();
    }
    sound_off();
}

static void play_game(void)
{
    int i;
    for (i = 0; i < 5; i++) nests[i] = 0;
    nests_filled = 0;
    init_objs();
    reset_frog();
    draw_background();
    draw_scene();
    pg_last = ticks;
    while (lives > 0) {
        pg_now = ticks;
        uw_dt = (int)((pg_now - pg_last + 9U) / 18U);
        pg_last = pg_now;
        if (uw_dt < 1) uw_dt = 1;
        if (uw_dt > 3) uw_dt = 3;

        uw_input = read_input();
        update_world();
        draw_scene();
        sfx_tick(uw_dt);
        frame_wait();

        if (uw_result == 1) {                   /* morreu */
            lives--;
            deaths++;
            draw_hud();
            death_animation();
            if (lives <= 0) return;
            reset_frog();
            draw_background();
            draw_scene();
            pg_last = ticks;
        } else if (uw_result == 2) {            /* ninho */
            nest_animation(0);
            reset_frog();
            draw_background();
            draw_scene();
            pg_last = ticks;
        } else if (uw_result == 3) {            /* fase completa */
            add_score(500);
            nest_animation(1);
            level_no++;
            for (i = 0; i < 5; i++) nests[i] = 0;
            nests_filled = 0;
            init_objs();
            reset_frog();
            draw_background();
            draw_scene();
            pg_last = ticks;
        }
    }
}

/* ---------------- titulo e fim de jogo ---------------- */
static int scr_input, scr_prev;

static void title_screen(void)
{
    int i;
    scr_prev = 0xFFFF;
    level_no = 1;
    lives = 3;
    for (i = 0; i < 5; i++) nests[i] = 0;
    nests_filled = 0;
    init_objs();
    reset_frog();
    time_left = time_max;
    draw_background();
    draw_scene();
#ifdef GR_MODE
    fill_gr(8, 10, 48, 16, COL_BLUE);
    fill_gr(8, 10, 48, 1, COL_YELLOW);
    fill_gr(8, 25, 48, 1, COL_YELLOW);
    draw_text_c_gr(12, "HOPPY", COL_YELLOW, 2);
    fill_gr(4, 29, 56, 20, COL_BLUE);
    draw_text_c_gr(30, "M TECLADO", COL_YELLOW, 1);
    draw_text_c_gr(37, "FOGO JOYSTICK", COL_GREEN, 1);
    draw_text_c_gr(44, "Q A O P PULAM", COL_GREEN, 1);
#else
    rect_fast(24, 40, 80, 44, COL_BLUE);
    rect_fast(24, 40, 80, 1, COL_YELLOW);
    rect_fast(24, 83, 80, 1, COL_YELLOW);
    draw_text_c(46, "HOPPY", COL_YELLOW, 3);
    draw_frog(60, 66, 0);
    rect_fast(0, 176, 128, 16, COL_BLUE);
    rect_fast(0, 176, 128, 1, COL_GREEN);
    draw_text_c(178, "M TECLADO - FOGO JOYSTICK", COL_YELLOW, 1);
    draw_text_c(185, "Q A O P PULAM", COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = scr_input;
        move_objs(1);
        frame_no++;
        if ((frame_no & 15) == 0) {
#ifdef GR_MODE
            fill_gr(30, 22, 4, 3, COL_BLUE);
            draw_frog(60, 66, (frame_no & 16) ? 1 : 0);
#else
            rect_fast(60, 66, 8, 8, COL_BLUE);
            draw_frog(60, 66 + ((frame_no >> 4) & 1),
                      (frame_no & 16) ? 1 : 0);
#endif
        }
        frame_wait();
    }
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef GR_MODE
    fill_gr(6, 18, 52, 28, COL_GREEN);
    fill_gr(7, 19, 50, 26, COL_BLUE);
    draw_text_c_gr(21, "FIM DE JOGO", COL_YELLOW, 1);
    draw_text_gr(12, 29, "PONTOS", COL_GREEN, 1);
    draw_num_gr(38, 29, score, 5, COL_YELLOW);
    draw_text_gr(12, 36, "RECORDE", COL_GREEN, 1);
    draw_num_gr(42, 36, hi_score, 5, COL_YELLOW);
    draw_text_c_gr(42, "FOGO VOLTA", COL_GREEN, 1);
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
    draw_num(58, 94, score, 5, COL_YELLOW);
    draw_num(58, 104, hi_score, 5, COL_YELLOW);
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
    __asm__("\tdi\n");
    gaming_mode_init();
    #ifdef GR_MODE
    z80_outp(0x80, 0x88);           /* MC6847 GR/GM2, CSS=0 */
#else
    z80_outp(0x80, 0x98);           /* MC6847 CG6/GM6, CSS=0 */
#endif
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
        level_no = 1;
        next_extra = 5000;
        deaths = 0;
        hops = 0;
        play_game();
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
