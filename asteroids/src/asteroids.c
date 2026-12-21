/*
 * ASTEROIDS MC-1000 - conversao para o CCE MC-1000
 * ------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo, segunda
 * sequencia. Base declarada: o titulo "Asteroids" do catalogo
 * de software do Dick Smith Electronics VZ-200 e as regras
 * genericas do genero (nave que gira e acelera com inercia,
 * tiros, asteroides grandes que se partem em medios e depois
 * pequenos, tela que da a volta nas bordas, ondas crescentes,
 * disco voador ocasional que atira na nave, hiperespaco).
 * Codigo, desenhos (contornos vetoriais proprios), formas dos
 * asteroides e sons sao originais, escritos do zero em C
 * (z88dk, alvo +mc1000); nenhum codigo ou grafico de nenhum
 * programa original foi copiado ou consultado.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: HUD compacto, nave e asteroides
 *    menores, velocidades verticais e contornos achatados pela
 *    metade (os pixels altos da GR esticam o desenho na tela
 *    de verdade), ondas comecando com um asteroide a menos.
 *    Regras, controles, pontuacao e sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander, testados no
 * MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847, VRAM direta em 0x8000, porta 0x80 = 0x98 (CG6)
 *    ou 0x88 (GR), CSS=0 nas duas: 0=verde (asteroides
 *    grandes/medios), 1=amarelo (nave, tiros, asteroides
 *    pequenos, HUD), 2=azul (espaco), 3=vermelho (disco
 *    voador, chama, alertas).
 *  - Desenho incremental de contornos: fundo e estrelas uma
 *    vez por partida; cada objeto apaga e redesenha so o
 *    proprio contorno quando muda de pixel, de angulo ou de
 *    forma. Objetos perto
 *    da borda sao desenhados tambem do outro lado (a tela da
 *    a volta). Fisica compensada pelo dt do quadro.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (esquerda/direita giram, cima
 *    acelera, baixo hiperespaco, fogo atira); M/espaco =
 *    teclado (O/P giram, Q acelera, M/espaco atira, A
 *    hiperespaco). Sem isso Q (mesmo ponto do "baixo" do
 *    joystick) viraria hiperespaco em vez de propulsor.
 *
 * Regras (um jogador):
 *  - A nave gira em 16 direcoes, acelera na direcao do bico e
 *    desliza com inercia (atrito leve); sai de um lado da
 *    tela e entra pelo outro, como asteroides, tiros e disco.
 *  - Tiro em asteroide grande (20 pontos) parte em dois
 *    medios (50), cada medio em dois pequenos (100). Limpar
 *    a onda traz a seguinte, com um asteroide grande a mais
 *    (ate o teto da versao) e deriva um pouco mais rapida.
 *  - Bater em asteroide, no disco ou levar tiro do disco
 *    perde uma nave (3 iniciais, extra a cada 10000). A nave
 *    renasce no centro quando o centro esta livre, piscando
 *    invulneravel por instantes.
 *  - O disco voador cruza a tela de tempos em tempos,
 *    balancando, atirando na direcao da nave com erro de
 *    mira; vale 200 pontos. Hiperespaco teleporta a nave
 *    para um ponto aleatorio, parada e invulneravel por
 *    instantes, com recarga de alguns segundos -- nesta
 *    versao sem o risco de explodir na chegada (simplificacao
 *    declarada).
 *  - Posicoes em 1/16 de pixel e velocidades limitadas; nas
 *    colisoes a diferenca e sempre reduzida pela volta da
 *    tela antes de elevar ao quadrado, para nao estourar o
 *    int de 16 bits.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* asteroides grandes/medios */
#define COL_YELLOW  1           /* nave, tiros, HUD */
#define COL_BLUE    2           /* espaco */
#define COL_RED     3           /* disco, chama, alertas */

#define MAX_AST     22
#define MAX_BULLET  8           /* tiros da nave e do disco */
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define SHIP_R      5
#define AST_R3      7
#define AST_R2      5
#define AST_R1      3
#define WAVE_START  3
#define WAVE_MAX    5
#define BULLET_LIFE 30
#define SAUCER_R    6
#define VY_CAP      22
#define STAR_COUNT  36
#define TITLE_TOP   28
#define TITLE_BOT   46
#define BANNER_Y    24
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define SHIP_R      6
#define AST_R3      11
#define AST_R2      8
#define AST_R1      5
#define WAVE_START  4
#define WAVE_MAX    6
#define BULLET_LIFE 38
#define SAUCER_R    7
#define VY_CAP      42
#define STAR_COUNT  72
#define TITLE_TOP   72
#define TITLE_BOT   156
#define BANNER_Y    84
#endif
#define PLAY_TOP    HUD_H
#define PLAY_H      (SCREEN_H - HUD_H)
#define CENTER_Y    (PLAY_TOP + PLAY_H / 2)
#define VX_CAP      42

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;             /* pixels */
int ship_x16, ship_y16;         /* 1/16 de pixel */
int ship_angle;                 /* 0 = bico para cima, horario */
int vel_x, vel_y;               /* 1/16 px por quadro */
int ship_alive;
int score;
int lives;
int level_no;                   /* onda */
int ast_count;
int ast_size[MAX_AST];          /* 0 livre 3 grande 2 medio 1 pequeno */
int ast_x16[MAX_AST], ast_y16[MAX_AST];
int ast_vx[MAX_AST], ast_vy[MAX_AST];
int bullets_active;
int shots_fired;
int hits;
int deaths;
int hyperspace_count;
int saucer_active;
int saucer_x, saucer_y;
int saucer_timer;
int invuln_timer;

static int hi_score;
static int frame_no;
static int next_extra;
static unsigned int rng_state;

/* 16 direcoes, 0 = cima, sentido horario; componentes x16.
 * Na GR a componente vertical vem achatada pela metade, como
 * os contornos: o pixel alto da GR estica o desenho. */
static const signed char dir_x[16] = {
    0, 6, 11, 15, 16, 15, 11, 6, 0, -6, -11, -15, -16, -15, -11, -6
};
#ifdef GR_MODE
static const signed char dir_y[16] = {
    -8, -7, -6, -3, 0, 3, 6, 7, 8, 7, 6, 3, 0, -3, -6, -7
};
static const signed char thrust_y[16] = {
    -2, -2, -1, -1, 0, 1, 1, 2, 2, 2, 1, 1, 0, -1, -1, -2
};
#else
static const signed char dir_y[16] = {
    -16, -15, -11, -6, 0, 6, 11, 15, 16, 15, 11, 6, 0, -6, -11, -15
};
static const signed char thrust_y[16] = {
    -3, -3, -2, -1, 0, 1, 2, 3, 3, 3, 2, 1, 0, -1, -2, -3
};
#endif
static const signed char thrust_x[16] = {
    0, 1, 2, 2, 3, 2, 2, 1, 0, -1, -2, -2, -3, -2, -2, -1
};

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

/* ponto via rect_fast (recorta x; os chamadores garantem
 * y dentro da tela ou da VRAM) */
static void plot(int x, int y, unsigned char c)
{
    rect_fast(x, y, 1, 1, c);
}

/* linha de Bresenham em assembly (contornos vetoriais):
 * line(x0,y0,x1,y1,c), ponto direto na VRAM com recorte
 * x 0..127, y 0..191 (na GR o desenho nunca passa de 63).
 * Coordenadas guardadas em byte com deslocamento +32 (os
 * contornos ficam entre -32 e 223), aritmetica de 8 bits. */
#asm
_line:
    push ix
    ld ix,0
    add ix,sp
    ld a,(ix+4)
    ld (ln_c),a
    ld a,(ix+6)
    add a,32
    ld (ln_y1),a
    ld a,(ix+8)
    add a,32
    ld (ln_x1),a
    ld a,(ix+10)
    add a,32
    ld (ln_y),a
    ld a,(ix+12)
    add a,32
    ld (ln_x),a
    pop ix
ln_core:
    ; ln_ptr (hl alternativo) = $7BF8 + y'*32 + x'/4
    ld a,(ln_y)
    ld l,a
    ld h,0
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld de,$7BF8
    add hl,de
    ld a,(ln_x)
    srl a
    srl a
    ld e,a
    ld d,0
    add hl,de
    exx
    ; b=x' c=y' d=dx e=dy h=err
    ld a,(ln_x)
    ld b,a
    ld a,(ln_y)
    ld c,a
    ld a,(ln_x1)
    sub b
    ld d,a
    ld a,1
    bit 7,d
    jr z,ln_dxok
    ld a,-1
    ld (ln_sx),a
    ld a,d
    neg
    ld d,a
    jr ln_dycalc
ln_dxok:
    ld (ln_sx),a
ln_dycalc:
    ld a,(ln_y1)
    sub c
    ld e,a
    ld a,1
    bit 7,e
    jr z,ln_dypos
    ld a,-1
    ld (ln_sy),a
    jr ln_err0
ln_dypos:
    ld (ln_sy),a
    ld a,e
    neg
    ld e,a
ln_err0:
    ld a,d
    add a,e
    ld h,a
ln_loop:
    call ln_plot
    ld a,(ln_x1)
    cp b
    jr nz,ln_step
    ld a,(ln_y1)
    cp c
    ret z
ln_step:
    ld a,h
    add a,a
    ld l,a
    ; if e2 >= dy: err += dy, x += sx
    sub e
    jp po,ln_cmp1
    xor $80
ln_cmp1:
    bit 7,a
    jr nz,ln_nox
    ld a,h
    add a,e
    ld h,a
    ld a,(ln_sx)
    bit 7,a
    jr nz,ln_xneg
    inc b
    ld a,b
    and 3
    jr nz,ln_nox
    exx
    inc hl
    exx
    jr ln_nox
ln_xneg:
    dec b
    ld a,b
    and 3
    cp 3
    jr nz,ln_nox
    exx
    dec hl
    exx
ln_nox:
    ; if e2 <= dx: err += dx, y += sy
    ld a,d
    sub l
    jp po,ln_cmp2
    xor $80
ln_cmp2:
    bit 7,a
    jp nz,ln_loop
    ld a,h
    add a,d
    ld h,a
    ld a,(ln_sy)
    bit 7,a
    jr nz,ln_yneg
    inc c
    exx
    ld de,32
    add hl,de
    exx
    jp ln_loop
ln_yneg:
    dec c
    exx
    ld de,-32
    add hl,de
    exx
    jp ln_loop
ln_plot:
    push hl
    ld a,b
    sub 32
    cp 128
    jr nc,ln_plot_out
    ld a,c
    ld hl,_clip_ymin
    cp (hl)
    jr c,ln_plot_out
    ld hl,_clip_ymax_ex
    cp (hl)
    jr nc,ln_plot_out
    pop hl
    ld a,h
    push af
    push bc
    push de
    exx
    push hl
    exx
    pop hl
    push hl
    ld a,b
    and 3
    ld e,a
    ld d,0
    ld hl,ln_mask
    add hl,de
    ld a,(hl)
    cpl
    ld b,a
    ld a,(ln_c)
    add a,a
    add a,a
    add a,e
    ld e,a
    ld hl,ln_pat
    add hl,de
    ld c,(hl)
    pop hl
    ld a,(hl)
    and b
    or c
    ld (hl),a
    pop de
    pop bc
    pop af
    ld h,a
    ret
ln_plot_out:
    pop hl
    ret
ln_mask: db $C0,$30,$0C,$03
ln_pat: db 0,0,0,0,$40,$10,$04,$01,$80,$20,$08,$02,$C0,$30,$0C,$03
ln_c: db 0
ln_x: db 0
ln_y: db 0
ln_x1: db 0
ln_y1: db 0
ln_dx: db 0
ln_dy: db 0
ln_sx: db 0
ln_sy: db 0
ln_err: db 0
ln_e2: db 0
#endasm
static void line(int x0, int y0, int x1, int y1, unsigned char c);
unsigned char clip_ymin, clip_ymax_ex;  /* +32, ymax exclusivo */

/* ---------------- fonte 3x5 original ---------------- */
struct glyph { char ch; unsigned int bits; };
static const struct glyph font[] = {
    {' ', 0x0000}, {'0', 0x7B6F}, {'1', 0x2C97}, {'2', 0x73E7},
    {'3', 0x72CF}, {'4', 0x5BC9}, {'5', 0x79CF}, {'6', 0x79EF},
    {'7', 0x7292}, {'8', 0x7BEF}, {'9', 0x7BCF}, {'A', 0x2BED},
    {'C', 0x3923}, {'D', 0x6B6E}, {'E', 0x79A7},
    {'F', 0x79A4}, {'G', 0x396B}, {'H', 0x5BED}, {'I', 0x7497},
    {'J', 0x126A}, {'K', 0x5BAD}, {'L', 0x4927}, {'M', 0x5FED},
    {'N', 0x5FFD}, {'O', 0x2B6A}, {'P', 0x6BA4}, {'Q', 0x2B73},
    {'R', 0x6BAD}, {'S', 0x388E}, {'T', 0x7492}, {'U', 0x5B6F},
    {'V', 0x5B6A}, {'X', 0x5AAD}, {'Y', 0x5A92},
    {'Z', 0x72A7}, {'-', 0x01C0}, {'!', 0x2482}, {'+', 0x05D0},
    {'<', 0x1511},
    {0, 0}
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
    for (dn_i = 0; str[dn_i]; dn_i++)
        ;
    draw_text((128 - (dn_i * 4 * scale - scale)) >> 1,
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
 * Canal A: efeitos. Canal B: disco voador (warble) ou ronco
 * grave do propulsor. Ruido no canal C: explosao, impacto e
 * propulsor. Mixer 0x5C: IOA saida, IOB entrada, tons A/B
 * ligados, ruido so no C; a varredura da matriz reescreve o
 * mesmo valor, som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 explosao nave 3 impacto rocha
                           4 vida extra 5 disco atingido 6 batida
                           de fundo 7 onda nova 8 hiperespaco */
static int sfx_alt;     /* batida de fundo alterna grave/aguda */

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

/* periodo = a + b * quadros restantes (tipos 4 e 7 sao
 * fanfarras por tabela de notas) */
static const unsigned char sfx_len[9] = { 0, 7, 36, 12, 44, 26, 6, 36, 16 };
static const int sfx_a[9] = { 0, 382, 680, 612, 0, 608, 640, 0, 68 };
static const signed char sfx_b[9] = { 0, -46, -14, -26, 0, -18, 0, 0, 22 };
static const unsigned char sfx_v[9] =
    { 0, 9, 12, 10, 11, 11, 9, 10, 9 };
static const unsigned char sfx_notes[6] = { 255, 191, 152, 127, 95, 95 };
static const unsigned char sfx_noise_p[9] =
    { 0, 0, 7, 11, 0, 9, 0, 0, 0 };
static const unsigned char sfx_noise_v[9] =
    { 0, 0, 13, 10, 0, 11, 0, 0, 0 };

static void sfx_start(int kind)
{
    if (sfx_frames > 0 && (sfx_kind == 2 || kind == 6) &&
        kind != 2)
        return;      /* explosao nao e cortada; batida nao corta */
    sfx_kind = kind;
    sfx_frames = sfx_len[kind];
    if (kind == 6)
        sfx_alt = !sfx_alt;
}

static int sfx_period;

static void sfx_tick(int dt, int thrusting)
{
    if (sfx_frames > 0) {
        sfx_frames -= dt;
        if (sfx_kind == 4 || sfx_kind == 7)
            sfx_period = sfx_notes[((sfx_len[sfx_kind] -
                                     sfx_frames) >> 3) +
                                   (sfx_kind == 7 ? 1 : 0)];
        else if (sfx_kind == 6)
            sfx_period = sfx_alt ? 760 : 640;
        else
            sfx_period = sfx_a[sfx_kind] +
                         sfx_b[sfx_kind] * sfx_frames;
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_v[sfx_kind]);
    }
    if (saucer_active)              /* warble do disco */
        ay_tone(1, (frame_no & 8) ? 118 : 142, 6);
    else if (thrusting)
        ay_tone(1, 420, 4);
    else
        ay_tone(1, 0, 0);
    if (sfx_frames > 0 && sfx_noise_v[sfx_kind])
        ay_noise(sfx_noise_p[sfx_kind], sfx_noise_v[sfx_kind]);
    else if (thrusting)
        ay_noise(13, 6);            /* rugido do propulsor */
    else
        ay_noise(16, 0);
}

/* ---------------- entrada: matriz direta pelo AY ----------------
 * Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08
 * Bits abstratos: LEFT/RIGHT giram, UP acelera, DOWN
 * hiperespaco, FIRE atira. No teclado Q e o propulsor; no
 * joystick Q e eletricamente o "baixo", ou seja hiperespaco,
 * e o propulsor e o "cima" (I). Quem comeca escolhe o modo. */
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
        0x7F, 0x02, MOVE_LEFT,      /* O gira esquerda */
        0xFE, 0x04, MOVE_RIGHT,     /* P gira direita */
        0xDF, 0x02, MOVE_FIRE,      /* M atira */
        0xEF, 0x08, MOVE_FIRE       /* espaco atira */
    };
    ri_input = 0;
    ri_y1 = scan_line(0xFD);
    if (ri_y1 & 0x02) ri_input |= MOVE_UP;   /* joystick sobe ou I */
    if (ri_y1 & 0x04)                /* Q = desce do joystick */
        ri_input |= control_joystick_mode ? MOVE_DOWN : MOVE_UP;
    if (ri_y1 & 0x01) ri_input |= MOVE_DOWN; /* A hiperespaco */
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

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

/* divisao por 16 truncando para zero, sem depender do
 * deslocamento de negativo */
static int div16(int v)
{
    return v >= 0 ? (v >> 4) : -((-v) >> 4);
}

/* diferencas com a volta da tela: o resultado fica pequeno
 * (dx ate 64, dy ate metade da altura util), entao o quadrado
 * nas colisoes nunca estoura o int de 16 bits */
static int wrap_top;                /* topo da area que da a volta */
static int wrap_h;                  /* altura dessa area */

static int wrap_dx(int d)
{
    if (d > 64) d -= 128;
    if (d < -64) d += 128;
    return d;
}

static int wrap_dy(int d)
{
    if (d > (wrap_h >> 1)) d -= wrap_h;
    if (d < -(wrap_h >> 1)) d += wrap_h;
    return d;
}

/* dy reescalado para comparar com dx: na GR o pixel e alto e
 * o contorno e achatado, entao a distancia vertical em pixels
 * vale o dobro na geometria do jogo */
static int dy_scaled(int d)
{
#ifdef GR_MODE
    return d << 1;
#else
    return d;
#endif
}

/* copias do outro lado da borda: objeto perto da margem e
 * desenhado tambem na margem oposta, como manda a volta */
static int off_dx[2], off_dy[2], off_nx, off_ny;

static void set_offsets(int px, int py)
{
    off_dx[0] = 0; off_nx = 1;
    if (px < 18) { off_dx[1] = 128; off_nx = 2; }
    else if (px > 110) { off_dx[1] = -128; off_nx = 2; }
    off_dy[0] = 0; off_ny = 1;
    if (py < wrap_top + 18) { off_dy[1] = wrap_h; off_ny = 2; }
    else if (py > wrap_top + wrap_h - 18) {
        off_dy[1] = -wrap_h; off_ny = 2;
    }
}

/* ---------------- objetos ---------------- */
static unsigned char ast_shape[MAX_AST];
static unsigned char ast_rot[MAX_AST];
static unsigned char ast_rot_t[MAX_AST];
static signed char ast_wvx[MAX_AST][7];
static signed char ast_wvy[MAX_AST][7];
static unsigned char ast_px[MAX_AST], ast_py[MAX_AST];
static unsigned char ast_drawn[MAX_AST];

static int bullet_x16[MAX_BULLET], bullet_y16[MAX_BULLET];
static int bullet_vx[MAX_BULLET], bullet_vy[MAX_BULLET];
static unsigned char bullet_life[MAX_BULLET];
static unsigned char bullet_enemy[MAX_BULLET];
static unsigned char bullet_px[MAX_BULLET], bullet_py[MAX_BULLET];
static unsigned char bullet_drawn[MAX_BULLET];

static int saucer_x16, saucer_y16, saucer_vx, saucer_vy;
static int saucer_wobble_t, saucer_fire_t;
static int saucer_px, saucer_py;
static unsigned char saucer_drawn;

static unsigned char ship_px, ship_py, ship_pangle, ship_pflame;
static unsigned char ship_drawn;
static int thrusting;

static const unsigned char ast_r_tab[4] =
    { 0, AST_R1, AST_R2, AST_R3 };

static int ast_radius(int size)
{
    return ast_r_tab[size];
}

/* quatro formas irregulares proprias: fator de raio (%) de
 * cada um dos 7 vertices */
static const unsigned char shape_factor[4][7] = {
    { 100, 78, 92, 70, 98, 82, 90 },
    { 84, 100, 72, 94, 76, 100, 80 },
    { 96, 72, 100, 84, 70, 92, 78 },
    { 76, 90, 80, 100, 86, 72, 98 }
};
static const unsigned char vert_angle[7] =
    { 0, 2, 4, 7, 9, 11, 14 };

static int cv_v, cv_a, cv_r;
static signed char *cv_wx, *cv_wy;
static const unsigned char *cv_f;

static void compute_ast_vertices(int i)
{
    cv_r = ast_radius(ast_size[i]);
    cv_wx = ast_wvx[i];
    cv_wy = ast_wvy[i];
    cv_f = shape_factor[ast_shape[i]];
    for (cv_v = 0; cv_v < 7; cv_v++) {
        cv_a = (ast_rot[i] + vert_angle[cv_v]) & 15;
        cv_wx[cv_v] = (signed char)
            (dir_x[cv_a] * cv_r * cv_f[cv_v] / 1600);
        cv_wy[cv_v] = (signed char)
            (dir_y[cv_a] * cv_r * cv_f[cv_v] / 1600);
    }
}

/* poligono de contorno com copias do outro lado da borda;
 * vertices relativos em signed char, fechado (ultimo liga no
 * primeiro). Serve para asteroide, nave, chama e disco. */
static signed char *poly_vx, *poly_vy;
static int poly_n, poly_px, poly_py, poly_ox, poly_oy;
static unsigned char poly_c;

/* draw_poly em assembly: percorre copias da borda e arestas
 * chamando o nucleo da linha direto, sem custo de chamada C
 * por aresta */
#asm
_draw_poly:
    ld hl,(_poly_px)
    push hl
    ld hl,(_poly_py)
    push hl
    call _set_offsets
    pop hl
    pop hl
    xor a
    ld (dp_oy),a
dp_oy_loop:
    ld a,(dp_oy)
    ld hl,_off_ny
    cp (hl)
    ret nc
    xor a
    ld (dp_ox),a
dp_ox_loop:
    ld a,(dp_ox)
    ld hl,_off_nx
    cp (hl)
    jp nc,dp_oy_next
    ld a,(dp_ox)
    add a,a
    ld e,a
    ld d,0
    ld hl,_off_dx
    add hl,de
    ld a,(hl)
    ld hl,_poly_px
    add a,(hl)
    add a,32
    ld (dp_bx),a
    ld a,(dp_oy)
    add a,a
    ld e,a
    ld d,0
    ld hl,_off_dy
    add hl,de
    ld a,(hl)
    ld hl,_poly_py
    add a,(hl)
    add a,32
    ld (dp_by),a
    xor a
    ld (dp_i),a
dp_i_loop:
    ld a,(dp_i)
    ld hl,_poly_n
    cp (hl)
    jp nc,dp_ox_next
    inc a
    cp (hl)
    jr c,dp_jok
    xor a
dp_jok:
    ld (dp_j),a
    ld hl,(_poly_vx)
    ld a,(dp_i)
    ld e,a
    ld d,0
    add hl,de
    ld a,(hl)
    ld hl,dp_bx
    add a,(hl)
    ld (ln_x),a
    ld hl,(_poly_vx)
    ld a,(dp_j)
    ld e,a
    ld d,0
    add hl,de
    ld a,(hl)
    ld hl,dp_bx
    add a,(hl)
    ld (ln_x1),a
    ld hl,(_poly_vy)
    ld a,(dp_i)
    ld e,a
    ld d,0
    add hl,de
    ld a,(hl)
    ld hl,dp_by
    add a,(hl)
    ld (ln_y),a
    ld hl,(_poly_vy)
    ld a,(dp_j)
    ld e,a
    ld d,0
    add hl,de
    ld a,(hl)
    ld hl,dp_by
    add a,(hl)
    ld (ln_y1),a
    ld a,(_poly_c)
    ld (ln_c),a
    call ln_core
    ld a,(dp_i)
    inc a
    ld (dp_i),a
    jp dp_i_loop
dp_ox_next:
    ld a,(dp_ox)
    inc a
    ld (dp_ox),a
    jp dp_ox_loop
dp_oy_next:
    ld a,(dp_oy)
    inc a
    ld (dp_oy),a
    jp dp_oy_loop
dp_ox: db 0
dp_oy: db 0
dp_i: db 0
dp_j: db 0
dp_bx: db 0
dp_by: db 0
#endasm
static void draw_poly(void);

static void draw_ast_at(int i, int px, int py, int erase)
{
    poly_vx = ast_wvx[i];
    poly_vy = ast_wvy[i];
    poly_n = 7;
    poly_px = px;
    poly_py = py;
    poly_c = erase ? COL_BLUE :
             ast_size[i] == 1 ? COL_YELLOW : COL_GREEN;
    draw_poly();
}

/* nave: bico, cantos da cauda, entalhe e ponta da chama */
static signed char svx[5], svy[5];
static signed char flame_vx[3], flame_vy[3];
static const unsigned char ship_off[5] = { 0, 6, 8, 10, 8 };
static const unsigned char ship_r_tab[5] =
    { SHIP_R, SHIP_R - 1, SHIP_R / 2, SHIP_R - 1, SHIP_R + 3 };
static int sv_i, sv_a, sv_r;

static void ship_vertices(int angle)
{
    for (sv_i = 0; sv_i < 5; sv_i++) {
        sv_a = (angle + ship_off[sv_i]) & 15;
        sv_r = ship_r_tab[sv_i];
        svx[sv_i] = (signed char)div16(dir_x[sv_a] * sv_r);
        svy[sv_i] = (signed char)div16(dir_y[sv_a] * sv_r);
    }
}

static void draw_ship_at(int px, int py, int angle, int flame,
                         int erase)
{
    ship_vertices(angle);
    poly_vx = svx;
    poly_vy = svy;
    poly_n = 4;
    poly_px = px;
    poly_py = py;
    poly_c = erase ? COL_BLUE : COL_YELLOW;
    draw_poly();
    if (flame) {
        flame_vx[0] = svx[1]; flame_vy[0] = svy[1];
        flame_vx[1] = svx[4]; flame_vy[1] = svy[4];
        flame_vx[2] = svx[3]; flame_vy[2] = svy[3];
        poly_vx = flame_vx;
        poly_vy = flame_vy;
        poly_n = 3;
        poly_c = erase ? COL_BLUE : COL_RED;
        draw_poly();
    }
}

static int db_ox, db_oy;

static void draw_bullet_at(int px, int py, int enemy, int erase)
{
    set_offsets(px, py);
    for (db_oy = 0; db_oy < off_ny; db_oy++)
        for (db_ox = 0; db_ox < off_nx; db_ox++)
            if (py + off_dy[db_oy] >= wrap_top &&
                py + off_dy[db_oy] < wrap_top + wrap_h)
                rect_fast(px + off_dx[db_ox], py + off_dy[db_oy],
                          2, 1, erase ? COL_BLUE :
                          enemy ? COL_RED : COL_YELLOW);
}

/* disco voador: cupula e prato, contorno proprio achatado
 * pela metade na GR como os demais; vertices duplicados
 * desenham tambem o diametro do prato */
static const signed char saucer_wvx[8] = {
    -SAUCER_R, -SAUCER_R / 2, SAUCER_R / 2, SAUCER_R,
    -SAUCER_R, -SAUCER_R / 2, SAUCER_R / 2, SAUCER_R
};
#ifdef GR_MODE
static const signed char saucer_wvy[8] = { 0, -2, -2, 0, 0, 2, 2, 0 };
#else
static const signed char saucer_wvy[8] = { 0, -3, -3, 0, 0, 3, 3, 0 };
#endif

static void draw_saucer_at(int px, int py, int erase)
{
    poly_vx = (signed char *)saucer_wvx;
    poly_vy = (signed char *)saucer_wvy;
    poly_n = 8;
    poly_px = px;
    poly_py = py;
    poly_c = erase ? COL_BLUE : COL_RED;
    draw_poly();
    if (!erase && (frame_no & 8)) {
        set_offsets(px, py);
        for (poly_oy = 0; poly_oy < off_ny; poly_oy++)
            for (poly_ox = 0; poly_ox < off_nx; poly_ox++)
                plot(px + off_dx[poly_ox], py + off_dy[poly_oy],
                     COL_YELLOW);
    }
}

/* ---------------- fundo e HUD ---------------- */
static int bg_i;

static void draw_stars(int top, int height)
{
    rng_state ^= 0xACE1U;
    for (bg_i = 0; bg_i < STAR_COUNT; bg_i++)
        plot(rnd(128), top + rnd(height),
             (bg_i & 3) ? COL_YELLOW : COL_GREEN);
}

static void draw_background(void)
{
    rect_fast(0, PLAY_TOP, 128, PLAY_H, COL_BLUE);
    draw_stars(PLAY_TOP, PLAY_H);
}

static int msg_code;    /* 0 nada 1 onda 2 prepare-se 3 disco
                           4 vida extra 5 hiperespaco */
static int msg_timer;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_hi, hud_last_msg, hud_i;

static void set_msg(int code, int frames)
{
    msg_code = code;
    msg_timer = frames;
}

static const char *msg_text[6] = {
    "", "ONDA", "PREPARE-SE", "DISCO VOADOR!", "VIDA EXTRA!",
    "HIPERESPACO"
};

static void draw_msg_area(void)
{
    /* area de mensagem/recorde da segunda linha do HUD */
#ifdef GR_MODE
    rect_fast(52, 8, 76, 5, COL_BLUE);
    if (msg_code) {
        draw_text(52, 8, msg_text[msg_code],
                  msg_code >= 4 ? COL_GREEN : COL_RED, 1);
        if (msg_code == 1)
            draw_num(72, 8, level_no, 2, COL_YELLOW);
    } else {
        draw_text(52, 8, "RECORDE", COL_GREEN, 1);
        draw_num(82, 8, hi_score, 5, COL_YELLOW);
    }
#else
    rect_fast(56, 16, 72, 5, COL_BLUE);
    if (msg_code) {
        draw_text(56, 16, msg_text[msg_code],
                  msg_code >= 4 ? COL_GREEN : COL_RED, 1);
        if (msg_code == 1)
            draw_num(76, 16, level_no, 2, COL_YELLOW);
    }
#endif
}

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(56, 1, "ONDA", COL_YELLOW, 1);
    draw_text(88, 1, "NAVES", COL_YELLOW, 1);
    draw_text(2, 8, "AST", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(56, 2, "ONDA", COL_YELLOW, 1);
    draw_text(88, 2, "NAVES", COL_YELLOW, 1);
    draw_text(2, 10, "RECORDE", COL_GREEN, 1);
    draw_text(2, 16, "AST", COL_YELLOW, 1);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_hi = hud_last_msg = -1;
}

static int *hud_last;
static int hud_x, hud_y, hud_val, hud_digits;

static void hud_num(void)
{
    if (hud_val == *hud_last)
        return;
    *hud_last = hud_val;
    rect_fast(hud_x, hud_y, hud_digits * 4, 5, COL_BLUE);
    draw_num(hud_x, hud_y, hud_val, hud_digits, COL_YELLOW);
}

static void draw_hud(void)
{
#ifdef GR_MODE
    hud_y = 1;
#else
    hud_y = 2;
#endif
    hud_last = &hud_last_score; hud_x = 28;
    hud_val = score; hud_digits = 5; hud_num();
    hud_last = &hud_last_level; hud_x = 76;
    hud_val = level_no; hud_digits = 2; hud_num();
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(110, hud_y, 18, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 4; hud_i++) {
            plot(112 + hud_i * 5, hud_y, COL_YELLOW);
            line(110 + hud_i * 5, hud_y + 4,
                 114 + hud_i * 5, hud_y + 4, COL_YELLOW);
        }
    }
#ifndef GR_MODE
    hud_last = &hud_last_hi; hud_x = 32; hud_y = 10;
    hud_val = hi_score; hud_digits = 5; hud_num();
#endif
    if (msg_code != hud_last_msg) {
        hud_last_msg = msg_code;
        draw_msg_area();
    }
    if ((frame_no & 3) == 0) {      /* contador de asteroides */
#ifdef GR_MODE
        rect_fast(16, 8, 12, 5, COL_BLUE);
        draw_num(16, 8, ast_count, 2, COL_YELLOW);
#else
        rect_fast(16, 16, 12, 5, COL_BLUE);
        draw_num(16, 16, ast_count, 2, COL_YELLOW);
#endif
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
        next_extra += 10000;
        if (lives < 5) lives++;
        sfx_start(4);
        set_msg(4, 60);
    }
    if (score > hi_score)
        hi_score = score;
    mirror_score();
}

/* ---------------- nascimento e divisao ---------------- */
static int sp_i;

static int spawn_asteroid(int size, int x16, int y16,
                          int vx, int vy)
{
    for (sp_i = 0; sp_i < MAX_AST; sp_i++)
        if (ast_size[sp_i] == 0) {
            ast_size[sp_i] = size;
            ast_x16[sp_i] = x16;
            ast_y16[sp_i] = y16;
            ast_vx[sp_i] = vx;
            ast_vy[sp_i] = vy;
            ast_shape[sp_i] = rnd(4);
            ast_rot[sp_i] = rnd(16);
            ast_rot_t[sp_i] = 20 + rnd(24);
            ast_drawn[sp_i] = 0;
            compute_ast_vertices(sp_i);
            ast_count++;
            return sp_i;
        }
    return -1;
}

static int rv_a, rv_speed, rv_vx, rv_vy;
static const unsigned char rv_base[4] = { 0, 10, 8, 6 };
static const unsigned char rv_range[4] = { 0, 9, 8, 7 };

static void random_velocity(int size)
{
    rv_speed = rv_base[size] + rnd(rv_range[size]) +
               (level_no > 6 ? 6 : level_no);
    rv_a = rnd(16);
    rv_vx = div16(dir_x[rv_a] * rv_speed);
    rv_vy = div16(dir_y[rv_a] * rv_speed);
    if (rv_vx == 0 && rv_vy == 0)
        rv_vx = rv_speed;
}

static int sw_i, sw_n, sw_x, sw_y, sw_try;
static int close_enough(int ax, int ay, int bx, int by, int r);

static void spawn_wave(void)
{
    sw_n = WAVE_START + level_no - 1;
    if (sw_n > WAVE_MAX) sw_n = WAVE_MAX;
    for (sw_i = 0; sw_i < sw_n; sw_i++) {
        sw_x = 64; sw_y = PLAY_TOP + 12;
        for (sw_try = 0; sw_try < 24; sw_try++) {
            sw_x = rnd(128);
            sw_y = PLAY_TOP + rnd(PLAY_H);
            if (!close_enough(sw_x, sw_y, ship_x, ship_y, 38))
                break;
        }
        random_velocity(3);
        spawn_asteroid(3, sw_x << 4, sw_y << 4, rv_vx, rv_vy);
    }
}

static int ha_size, ha_x16, ha_y16, ha_child;
static const unsigned char ast_pts[4] = { 0, 100, 50, 20 };

static void hit_asteroid(int i, int award)
{
    ha_size = ast_size[i];
    ha_x16 = ast_x16[i];
    ha_y16 = ast_y16[i];
    if (ast_drawn[i]) {
        draw_ast_at(i, ast_px[i], ast_py[i], 1);
        ast_drawn[i] = 0;
    }
    ast_size[i] = 0;
    ast_count--;
    if (award)
        add_score(ast_pts[ha_size]);
    if (ha_size > 1) {
        for (ha_child = 0; ha_child < 2; ha_child++) {
            random_velocity(ha_size - 1);
            /* se a tabela encher, nasce um filho so */
            spawn_asteroid(ha_size - 1, ha_x16, ha_y16,
                           rv_vx, rv_vy);
        }
    }
    sfx_start(3);
}

static void clear_objects(void)
{
    memset(ast_size, 0, sizeof(ast_size));
    memset(ast_drawn, 0, sizeof(ast_drawn));
    memset(bullet_life, 0, sizeof(bullet_life));
    memset(bullet_drawn, 0, sizeof(bullet_drawn));
    ast_count = 0;
    bullets_active = 0;
    saucer_active = 0;
    saucer_drawn = 0;
    ship_drawn = 0;
}

/* ---------------- tiros e disco ---------------- */
static int fb_i;

static void fire_bullet(int enemy, int x16, int y16,
                        int vx, int vy, int life)
{
    for (fb_i = 0; fb_i < MAX_BULLET; fb_i++)
        if (bullet_life[fb_i] <= 0) {
            bullet_x16[fb_i] = x16;
            bullet_y16[fb_i] = y16;
            bullet_vx[fb_i] = vx;
            bullet_vy[fb_i] = vy;
            bullet_life[fb_i] = life;
            bullet_enemy[fb_i] = enemy;
            bullet_drawn[fb_i] = 0;
            bullets_active++;
            return;
        }
}

static void spawn_saucer(void)
{
    saucer_active = 1;
    saucer_vx = rnd(2) ? 14 : -14;
    saucer_x16 = saucer_vx > 0 ? (-SAUCER_R) << 4 :
                                  (128 + SAUCER_R) << 4;
    saucer_y16 = (PLAY_TOP + 10 + rnd(PLAY_H - 20)) << 4;
    saucer_vy = 0;
    saucer_wobble_t = 30;
    saucer_fire_t = 45;
    saucer_drawn = 0;
    set_msg(3, 60);
}

static void kill_saucer(int award)
{
    saucer_active = 0;
    saucer_timer = 440 + rnd(200);
    if (award) {
        add_score(200);
        sfx_start(5);
    }
}

static int sf_dx, sf_dy, sf_a;

static void saucer_fire(void)
{
    sf_dx = wrap_dx(ship_x - saucer_x);
    sf_dy = dy_scaled(wrap_dy(ship_y - saucer_y));
    /* mira grosseira por octante, com erro de uma direcao */
    if (iabs(sf_dx) > iabs(sf_dy) * 2)
        sf_a = sf_dx > 0 ? 4 : 12;
    else if (iabs(sf_dy) > iabs(sf_dx) * 2)
        sf_a = sf_dy > 0 ? 8 : 0;
    else if (sf_dx > 0)
        sf_a = sf_dy > 0 ? 6 : 2;
    else
        sf_a = sf_dy > 0 ? 10 : 14;
    sf_a = (sf_a + rnd(3) - 1) & 15;
    fire_bullet(1, saucer_x16, saucer_y16,
                dir_x[sf_a] * 2, dir_y[sf_a] * 2, 55);
}

/* ---------------- atualizacao ---------------- */
static int up_i, up_step;

static void wrap_pos(int *x16, int *y16)
{
    if (*x16 < 0) *x16 += 128 << 4;
    if (*x16 >= 128 << 4) *x16 -= 128 << 4;
    if (*y16 < wrap_top << 4) *y16 += wrap_h << 4;
    if (*y16 >= (wrap_top + wrap_h) << 4) *y16 -= wrap_h << 4;
}

static void update_asteroids(int dt)
{
    for (up_i = 0; up_i < MAX_AST; up_i++)
        if (ast_size[up_i]) {
            for (up_step = 0; up_step < dt; up_step++) {
                ast_x16[up_i] += ast_vx[up_i];
                ast_y16[up_i] += ast_vy[up_i];
            }
            wrap_pos(&ast_x16[up_i], &ast_y16[up_i]);
            ast_rot_t[up_i] -= dt;
            if ((signed char)ast_rot_t[up_i] <= 0) {
                if (ast_drawn[up_i]) {
                    draw_ast_at(up_i, ast_px[up_i], ast_py[up_i], 1);
                    ast_drawn[up_i] = 0;
                }
                ast_rot[up_i] = (ast_rot[up_i] + 1) & 15;
                ast_rot_t[up_i] = ast_size[up_i] == 3 ? 40 :
                                  ast_size[up_i] == 2 ? 32 : 24;
                compute_ast_vertices(up_i);
            }
        }
}

static void update_bullets(int dt)
{
    for (up_i = 0; up_i < MAX_BULLET; up_i++)
        if (bullet_life[up_i]) {
            for (up_step = 0; up_step < dt; up_step++) {
                bullet_x16[up_i] += bullet_vx[up_i];
                bullet_y16[up_i] += bullet_vy[up_i];
            }
            wrap_pos(&bullet_x16[up_i], &bullet_y16[up_i]);
            bullet_life[up_i] -= dt;
            if ((signed char)bullet_life[up_i] <= 0) {
                bullet_life[up_i] = 0;
                bullets_active--;
            }
        }
}

static void update_saucer(int dt)
{
    if (!saucer_active)
        return;
    for (up_step = 0; up_step < dt; up_step++) {
        saucer_x16 += saucer_vx;
        saucer_y16 += saucer_vy;
        if (saucer_y16 < (PLAY_TOP + 6) << 4) {
            saucer_y16 = (PLAY_TOP + 6) << 4;
            saucer_vy = -saucer_vy;
        }
        if (saucer_y16 > (SCREEN_H - 7) << 4) {
            saucer_y16 = (SCREEN_H - 7) << 4;
            saucer_vy = -saucer_vy;
        }
    }
    saucer_x = saucer_x16 >> 4;
    saucer_y = saucer_y16 >> 4;
    if (saucer_x < -SAUCER_R - 2 || saucer_x > 128 + SAUCER_R + 2) {
        saucer_active = 0;          /* saiu do outro lado */
        saucer_timer = 440 + rnd(200);
        return;
    }
    saucer_wobble_t -= dt;
    if (saucer_wobble_t <= 0) {
        saucer_wobble_t = 34 + rnd(30);
#ifdef GR_MODE
        saucer_vy = (rnd(3) - 1) * 5;
#else
        saucer_vy = (rnd(3) - 1) * 10;
#endif
    }
    if (ship_alive) {
        saucer_fire_t -= dt;
        if (saucer_fire_t <= 0) {
            saucer_fire_t = 52 + rnd(26);
            saucer_fire();
        }
    }
}

/* ---------------- colisoes ---------------- */
static int co_i, co_j, co_dx, co_dy, co_r;
int ship_hit;

static int close_enough(int ax, int ay, int bx, int by, int r)
{
    co_dx = ax - bx;
    if (co_dx > 64) co_dx -= 128;
    if (co_dx < -64) co_dx += 128;
    if (co_dx > r || co_dx < -r)
        return 0;
    co_dy = ay - by;
    if (co_dy > (wrap_h >> 1)) co_dy -= wrap_h;
    if (co_dy < -(wrap_h >> 1)) co_dy += wrap_h;
#ifdef GR_MODE
    co_dy <<= 1;
#endif
    if (co_dy > r || co_dy < -r)
        return 0;
    return co_dx * co_dx + co_dy * co_dy <= r * r;
}

/* indice do primeiro asteroide a menos de raio+extra do
 * ponto, ou -1; serve para nave, disco e centro livre */
static int ast_hit(int x, int y, int extra)
{
    for (co_j = 0; co_j < MAX_AST; co_j++)
        if (ast_size[co_j] &&
            close_enough(x, y, ast_x16[co_j] >> 4,
                         ast_y16[co_j] >> 4,
                         ast_radius(ast_size[co_j]) + extra))
            return co_j;
    return -1;
}

static int ship_collisions(void)
{
    if (!ship_alive || invuln_timer > 0)
        return 0;
    if (ast_hit(ship_x, ship_y, SHIP_R - 2) >= 0)
        return 1;
    return saucer_active &&
           close_enough(ship_x, ship_y, saucer_x, saucer_y,
                        SAUCER_R + SHIP_R - 2);
}

static void saucer_collisions(void)
{
    if (!saucer_active)
        return;
    co_j = ast_hit(saucer_x, saucer_y, SAUCER_R - 2);
    if (co_j < 0)
        return;
    kill_saucer(0);
    hit_asteroid(co_j, 0);
}

static int bc_px, bc_py;

static void bullet_collisions(void)
{
    for (co_i = 0; co_i < MAX_BULLET; co_i++) {
        if (bullet_life[co_i] <= 0)
            continue;
        bc_px = bullet_x16[co_i] >> 4;
        bc_py = bullet_y16[co_i] >> 4;
        if (!bullet_enemy[co_i]) {
            co_j = ast_hit(bc_px, bc_py, 1);
            if (co_j >= 0) {
                bullet_life[co_i] = 0;
                bullets_active--;
                hits++;
                hit_asteroid(co_j, 1);
                continue;
            }
            if (saucer_active &&
                close_enough(bc_px, bc_py, saucer_x, saucer_y,
                             SAUCER_R + 1)) {
                bullet_life[co_i] = 0;
                bullets_active--;
                hits++;
                kill_saucer(1);
            }
        } else if (ship_alive && invuln_timer <= 0 &&
                   close_enough(bc_px, bc_py, ship_x, ship_y,
                                SHIP_R)) {
            bullet_life[co_i] = 0;
            bullets_active--;
            ship_hit = 1;   /* morte tratada pelo chamador */
        }
    }
}

/* ---------------- desenho incremental ----------------
 * Apaga e redesenha so quem mudou de pixel/angulo/forma ou
 * sumiu. Quem e cruzado pelo apagamento de um vizinho pode
 * ficar com um buraco por alguns quadros, ate se mover; a
 * nave e redesenhada de tempos em tempos para se reparar. */
static int rn_i, rn_px, rn_py, rn_flame, rn_visible;

static void render_objects(void)
{
    clip_ymin = wrap_top + 32;
    clip_ymax_ex = wrap_top + wrap_h + 32;
    for (rn_i = 0; rn_i < MAX_AST; rn_i++) {
        if (ast_drawn[rn_i]) {
            rn_px = ast_x16[rn_i] >> 4;
            rn_py = ast_y16[rn_i] >> 4;
            if (!ast_size[rn_i] || rn_px != ast_px[rn_i] ||
                rn_py != ast_py[rn_i]) {
                draw_ast_at(rn_i, ast_px[rn_i], ast_py[rn_i], 1);
                ast_drawn[rn_i] = 0;
            }
        }
        if (ast_size[rn_i] && !ast_drawn[rn_i]) {
            rn_px = ast_x16[rn_i] >> 4;
            rn_py = ast_y16[rn_i] >> 4;
            draw_ast_at(rn_i, rn_px, rn_py, 0);
            ast_px[rn_i] = rn_px;
            ast_py[rn_i] = rn_py;
            ast_drawn[rn_i] = 1;
        }
    }
    for (rn_i = 0; rn_i < MAX_BULLET; rn_i++) {
        if (bullet_drawn[rn_i]) {
            rn_px = bullet_x16[rn_i] >> 4;
            rn_py = bullet_y16[rn_i] >> 4;
            if (!bullet_life[rn_i] || rn_px != bullet_px[rn_i] ||
                rn_py != bullet_py[rn_i]) {
                draw_bullet_at(bullet_px[rn_i], bullet_py[rn_i],
                               bullet_enemy[rn_i], 1);
                bullet_drawn[rn_i] = 0;
            }
        }
        if (bullet_life[rn_i] && !bullet_drawn[rn_i]) {
            rn_px = bullet_x16[rn_i] >> 4;
            rn_py = bullet_y16[rn_i] >> 4;
            draw_bullet_at(rn_px, rn_py, bullet_enemy[rn_i], 0);
            bullet_px[rn_i] = rn_px;
            bullet_py[rn_i] = rn_py;
            bullet_drawn[rn_i] = 1;
        }
    }
    if (saucer_drawn &&
        (!saucer_active || saucer_x != saucer_px ||
         saucer_y != saucer_py || (frame_no & 7) == 0)) {
        draw_saucer_at(saucer_px, saucer_py, 1);
        saucer_drawn = 0;
    }
    if (saucer_active && !saucer_drawn) {
        draw_saucer_at(saucer_x, saucer_y, 0);
        saucer_px = saucer_x;
        saucer_py = saucer_y;
        saucer_drawn = 1;
    }
    rn_flame = thrusting && !(frame_no & 4);
    rn_visible = ship_alive &&
                 !(invuln_timer > 0 && (frame_no & 4));
    if (ship_drawn &&
        (!rn_visible || ship_x != ship_px || ship_y != ship_py ||
         ship_angle != ship_pangle || rn_flame != ship_pflame ||
         (frame_no & 15) == 0)) {
        draw_ship_at(ship_px, ship_py, ship_pangle, ship_pflame, 1);
        ship_drawn = 0;
    }
    if (rn_visible && !ship_drawn) {
        draw_ship_at(ship_x, ship_y, ship_angle, rn_flame, 0);
        ship_px = ship_x;
        ship_py = ship_y;
        ship_pangle = ship_angle;
        ship_pflame = rn_flame;
        ship_drawn = 1;
    }
    clip_ymin = 32;
    clip_ymax_ex = 224;
}

/* ---------------- partida ---------------- */
#define ST_PLAY     0
#define ST_EXPLODE  1
#define ST_RESPAWN  2

static int pl_state, pl_timer, pl_input, pl_prev, pl_dt, pl_step;
static int rotate_acc, fire_cooldown, hyper_cooldown;
static int wave_timer, thump_timer;
static int death_x, death_y, death_r;

static void draw_explosion(int r, int erase)
{
    for (pl_step = 0; pl_step < 16; pl_step += 2)
        plot(death_x + div16(dir_x[pl_step] * r),
             death_y + div16(dir_y[pl_step] * r),
             erase ? COL_BLUE :
             (pl_step & 2) ? COL_RED : COL_YELLOW);
}

static void kill_ship(void)
{
    deaths++;
    lives--;
    ship_alive = 0;
    thrusting = 0;
    death_x = ship_x;
    death_y = ship_y;
    death_r = 2;
    pl_state = ST_EXPLODE;
    pl_timer = 36;
    sfx_start(2);
}

static int center_clear(void)
{
    if (ast_hit(64, CENTER_Y, 30 - AST_R3) >= 0)
        return 0;
    return !(saucer_active &&
             close_enough(64, CENTER_Y, saucer_x, saucer_y, 26));
}

static void respawn_ship(void)
{
    ship_x16 = 64 << 4;
    ship_y16 = CENTER_Y << 4;
    ship_x = 64;
    ship_y = CENTER_Y;
    vel_x = 0;
    vel_y = 0;
    ship_angle = 0;
    ship_alive = 1;
    invuln_timer = 50;
    fire_cooldown = 8;
}

static void play_game(void)
{
    wrap_top = PLAY_TOP;
    wrap_h = PLAY_H;
    clear_objects();
    draw_hud_frame();
    draw_background();
    respawn_ship();
    invuln_timer = 36;
    spawn_wave();
    pl_state = ST_PLAY;
    pl_timer = 0;
    pl_prev = 0xFFFF;
    rotate_acc = 0;
    hyper_cooldown = 0;
    wave_timer = 0;
    thump_timer = 30;
    saucer_timer = 380;
    msg_code = 0;
    set_msg(1, 50);
    draw_hud();
    render_objects();

    for (;;) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();
        thrusting = 0;

        if (msg_timer > 0 && (msg_timer -= pl_dt) <= 0)
            msg_code = 0;
        if (invuln_timer > 0) invuln_timer -= pl_dt;
        if (fire_cooldown > 0) fire_cooldown -= pl_dt;
        if (hyper_cooldown > 0) hyper_cooldown -= pl_dt;

        if (pl_state == ST_PLAY && ship_alive) {
            /* giro: um passo de 22,5 graus a cada 2 quadros */
            if (pl_input & MOVE_LEFT) {
                rotate_acc += pl_dt;
                while (rotate_acc >= 2) {
                    ship_angle = (ship_angle + 15) & 15;
                    rotate_acc -= 2;
                }
            } else if (pl_input & MOVE_RIGHT) {
                rotate_acc += pl_dt;
                while (rotate_acc >= 2) {
                    ship_angle = (ship_angle + 1) & 15;
                    rotate_acc -= 2;
                }
            } else
                rotate_acc = 0;
            for (pl_step = 0; pl_step < pl_dt; pl_step++) {
                if (pl_input & MOVE_UP) {
                    vel_x += thrust_x[ship_angle];
                    vel_y += thrust_y[ship_angle];
                    thrusting = 1;
                }
                if (vel_x > VX_CAP) vel_x = VX_CAP;
                if (vel_x < -VX_CAP) vel_x = -VX_CAP;
                if (vel_y > VY_CAP) vel_y = VY_CAP;
                if (vel_y < -VY_CAP) vel_y = -VY_CAP;
                ship_x16 += vel_x;
                ship_y16 += vel_y;
                wrap_pos(&ship_x16, &ship_y16);
            }
            if ((frame_no & 7) == 0) {  /* atrito leve */
                vel_x -= div16(vel_x);
                vel_y -= div16(vel_y);
            }
            ship_x = ship_x16 >> 4;
            ship_y = ship_y16 >> 4;
            if ((pl_input & MOVE_FIRE) && fire_cooldown <= 0) {
                fire_cooldown = 7;
                shots_fired++;
                fire_bullet(0,
                            ship_x16 + dir_x[ship_angle] * SHIP_R,
                            ship_y16 + dir_y[ship_angle] * SHIP_R,
                            vel_x + dir_x[ship_angle] * 3,
                            vel_y + dir_y[ship_angle] * 3,
                            BULLET_LIFE);
                sfx_start(1);
            }
            if ((pl_input & MOVE_DOWN) &&
                !(pl_prev & MOVE_DOWN) && hyper_cooldown <= 0) {
                hyper_cooldown = 70;
                hyperspace_count++;
                ship_x16 = rnd(128) << 4;
                ship_y16 = (PLAY_TOP + rnd(PLAY_H)) << 4;
                ship_x = ship_x16 >> 4;
                ship_y = ship_y16 >> 4;
                vel_x = 0;
                vel_y = 0;
                invuln_timer = 30;
                set_msg(5, 44);
                sfx_start(8);
            }
        }

        update_asteroids(pl_dt);
        update_bullets(pl_dt);
        update_saucer(pl_dt);
        ship_hit = 0;
        bullet_collisions();
        saucer_collisions();
        if (pl_state == ST_PLAY && ship_alive &&
            (ship_hit || ship_collisions()))
            kill_ship();

        if (pl_state == ST_EXPLODE) {
            draw_explosion(death_r, 1);
            death_r += pl_dt;
            if (death_r > 12) death_r = 12;
            pl_timer -= pl_dt;
            render_objects();
            if (pl_timer > 0)
                draw_explosion(death_r, 0);
            else {
                draw_explosion(death_r, 1);
                if (lives <= 0)
                    return;
                pl_state = ST_RESPAWN;
                pl_timer = 0;
                set_msg(2, 90);
            }
        } else if (pl_state == ST_RESPAWN) {
            render_objects();
            pl_timer += pl_dt;
            if (center_clear() || pl_timer > 110) {
                respawn_ship();
                pl_state = ST_PLAY;
            }
        } else {
            render_objects();
            if (ast_count == 0) {
                if (wave_timer == 0) {
                    wave_timer = 50;
                    sfx_start(7);
                } else if ((wave_timer -= pl_dt) <= 0) {
                    level_no++;
                    saucer_active = 0;
                    saucer_timer = 380;
                    spawn_wave();
                    invuln_timer = 30;
                    set_msg(1, 50);
                }
            }
            if (!saucer_active && ast_count > 0) {
                saucer_timer -= pl_dt;
                if (saucer_timer <= 0)
                    spawn_saucer();
            }
            thump_timer -= pl_dt;
            if (thump_timer <= 0) {
                thump_timer = 14 + ast_count;
                if (thump_timer > 38) thump_timer = 38;
                sfx_start(6);
            }
        }

        sfx_tick(pl_dt, thrusting);
        draw_hud();
        pl_prev = pl_input;
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_dt;

static void title_screen(void)
{
    wrap_top = TITLE_TOP;
    wrap_h = TITLE_BOT - TITLE_TOP;
    clear_objects();
    ship_alive = 1;
    invuln_timer = 0;
    ship_angle = 0;
    ship_x = 64;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_stars(0, SCREEN_H);
    /* asteroides decorativos derivando atras da nave */
    level_no = 1;
    for (bg_i = 0; bg_i < 5; bg_i++) {
        random_velocity(bg_i < 3 ? 3 : 2);
        spawn_asteroid(bg_i < 3 ? 3 : 2,
                       (12 + bg_i * 26) << 4,
                       (TITLE_TOP + 10 +
                        (bg_i * 37) % (wrap_h - 20)) << 4,
                       rv_vx, rv_vy);
    }
#ifdef GR_MODE
    draw_text_c(1, "ASTEROIDS", COL_YELLOW, 2);
    draw_text_c(14, "PARTA AS ROCHAS - FUJA DO DISCO", COL_GREEN, 1);
    ship_y = 40;
    draw_text_c(54, "O P GIRAM Q ACELERA M ATIRA", COL_YELLOW, 1);
    draw_text_c(59, "M TECLADO - FOGO JOYSTICK", COL_GREEN, 1);
#else
    draw_text_c(8, "ASTEROIDS", COL_YELLOW, 3);
    draw_text_c(44, "PARTA AS ROCHAS - FUJA DO DISCO",
                COL_GREEN, 1);
    ship_y = 118;
    draw_text_c(170, "O P GIRAM Q ACELERA M ATIRA",
                COL_YELLOW, 1);
    draw_text_c(180, "A HIPER - M TECLADO - FOGO JOY",
                COL_GREEN, 1);
#endif
    ship_px = ship_x;
    ship_py = ship_y;
    ship_pangle = 0;
    ship_pflame = 1;
    thrusting = 1;
    scr_prev = 0xFFFF;
    render_objects();
    for (;;) {
        scr_dt = frame_wait();
        frame_no++;
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            thrusting = 0;
            return;
        }
        scr_prev = scr_input;
        update_asteroids(scr_dt);
#ifdef GR_MODE
        ship_y = 40 + ((frame_no >> 4) & 1);
#else
        ship_y = 118 + ((frame_no >> 4) & 1);
#endif
        render_objects();
    }
}

static void draw_stat(int y, const char *label, int value,
                      int digits)
{
    draw_text(30, y, label, COL_GREEN, 1);
    draw_num(58, y, value, digits, COL_YELLOW);
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef GR_MODE
    rect_fast(14, 8, 100, 48, COL_GREEN);
    rect_fast(16, 10, 96, 44, COL_BLUE);
    draw_text_c(13, "FIM DE JOGO", COL_YELLOW, 1);
    draw_stat(22, "PONTOS", score, 5);
    draw_stat(29, "RECORDE", hi_score, 5);
    draw_stat(36, "ONDA", level_no, 2);
    draw_text_c(46, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 2);
    draw_stat(92, "PONTOS", score, 5);
    draw_stat(102, "RECORDE", hi_score, 5);
    draw_stat(112, "ONDA", level_no, 2);
    draw_stat(122, "ACERTOS", hits, 3);
    draw_text_c(126, "FOGO VOLTA", COL_GREEN, 1);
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

static volatile unsigned char *gm_page;

static void gaming_mode_init(void)
{
    gm_page = (volatile unsigned char *)0x0100;
    memset((void *)gm_page, 0xFF, 256);  /* musica/shape desligados */
    *MC_PLAY = 0x01;
    *MC_PLAYMX = 0x01;
    *MC_HEAD = 0x00;
    *MC_RCRDPT = 0x010B;
    memset((void *)MC_RECORD, 0, 16);
    memset((void *)MC_KEY0, 0xFF, 4);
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
    clip_ymin = 32;
    clip_ymax_ex = 224;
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
        shots_fired = 0;
        hits = 0;
        deaths = 0;
        hyperspace_count = 0;
        next_extra = 10000;
        mirror_score();
        play_game();
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
