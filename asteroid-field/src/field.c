/*
 * ASTEROID FIELD MC-1000 - conversao para o CCE MC-1000
 * -----------------------------------------------------
 * Parte do conjunto "MC 1000 - VZ200" do Marcelo. Base
 * declarada: o titulo "Asteroid Field" do catalogo de
 * software do Dick Smith Electronics VZ-200 e as regras
 * genericas do genero (campo de asteroides: a nave, na
 * parte de baixo da tela, desvia e destroi as rochas que
 * cruzam a tela vindas de cima e das laterais). Codigo,
 * desenhos, formas das rochas e sons sao originais,
 * escritos do zero em C (z88dk, alvo +mc1000); nenhum
 * codigo ou grafico de nenhum programa original foi
 * copiado ou consultado.
 *
 * Diferente do "Asteroids" do mesmo conjunto (nave que gira
 * com inercia e rochas que se partem), aqui a nave voa
 * sempre de bico para cima na metade inferior, atira para
 * cima e atravessa um campo que vem ao encontro dela:
 *  - Asteroides nascem no topo (maioria) ou nas laterais
 *    superiores, cruzam a tela na diagonal, girando devagar,
 *    e saem por baixo. Sair por baixo nao pune: so nao conta
 *    para a cota do nivel.
 *  - Tamanho e resistencia: grande aguenta 3 tiros, medio 2,
 *    pequeno 1; a cada tiro a rocha encolhe e vale pontos
 *    (20 ao encolher para medio, 30 para pequeno, 50 ao
 *    destruir a pequena; 100 no total de uma grande).
 *  - Cada nivel pede uma cota de rochas destruidas
 *    ("FALTAM" no HUD); cumprida a cota, o campo limpa e o
 *    nivel seguinte traz nascimentos mais frequentes,
 *    deriva mais rapida e mais rochas ao mesmo tempo.
 *  - De tempos em tempos um cometa vermelho cruza a parte
 *    alta da tela; acertar vale 200 pontos. Ele nao atira.
 *  - Bater numa rocha perde uma nave (3 iniciais, extra a
 *    cada 5000 pontos). A nave renasce embaixo, no centro,
 *    piscando invulneravel, com as rochas vizinhas removidas.
 *  - Estrelas descem devagar para dar a sensacao de voo
 *    pelo campo.
 *
 * Duas versoes de video, do mesmo fonte (build.sh):
 *  - CG6 (principal): 128x192, 4 cores, 6 KB de VRAM.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, CG2 128x64,
 *    4 cores, 2 KB de VRAM -- a mesma resolucao grafica do
 *    VZ-200. Tela mais baixa: HUD compacto, nave e rochas
 *    achatadas pela metade na vertical (os pixels altos da
 *    GR esticam o desenho na tela de verdade) e velocidades
 *    verticais pela metade. Regras, controles, pontuacao e
 *    sons identicos.
 *
 * Motor reaproveitado dos portes anteriores do Marcelo
 * (Freeway v2 / HERO / River Raid / Lunar Lander /
 * Asteroids, testados no MAME4droid):
 *  - Modo de jogo do MC-1000: fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados, MC_JOB/MC_JOBM = RET, placar
 *    espelhado em MC_SCOREA/MC_SCOREB), IRQ da ROM nao
 *    encadeada; IRQ propria de 368 Hz so contando ticks.
 *  - MC6847, VRAM direta em 0x8000, porta 0x80 = 0x98 (CG6)
 *    ou 0x88 (GR), CSS=0 nas duas: 0=verde (rochas grandes
 *    e medias), 1=amarelo (nave, tiros, rochas pequenas,
 *    HUD), 2=azul (espaco), 3=vermelho (cometa, chama,
 *    alertas).
 *  - Desenho incremental de contornos: fundo uma vez por
 *    partida; cada objeto apaga e redesenha so o proprio
 *    contorno quando muda de pixel ou de forma. Rocha perto
 *    da lateral e desenhada tambem do outro lado (a deriva
 *    horizontal da a volta). Fisica compensada pelo dt.
 *  - AY-3-8910 direto; reg7 reescrito a cada varredura da
 *    matriz (IOA saida = linha, IOB entrada = dados).
 *  - Joystick 1 em paralelo a linha Y1 (sobe=I, desce=Q,
 *    esquerda=Y, direita=1, fogo=9). Quem comeca escolhe o
 *    modo: fogo = joystick (direcionais movem, fogo atira);
 *    M/espaco = teclado (O/P lados, Q sobe, A desce,
 *    M/espaco atira). Sem isso Q (mesmo ponto do "baixo" do
 *    joystick) desceria em vez de subir.
 *
 * Posicoes em 1/16 de pixel; nas colisoes a diferenca
 * horizontal e reduzida pela volta da tela e a vertical e
 * reescalada na GR antes de elevar ao quadrado, para nao
 * estourar o int de 16 bits.
 */

#include <stdint.h>
#include <string.h>
#include <arch/z80.h>

#define MOVE_RIGHT 1
#define MOVE_LEFT  2
#define MOVE_DOWN  4
#define MOVE_UP    8
#define MOVE_FIRE  16

#define COL_GREEN   0           /* rochas grandes/medias */
#define COL_YELLOW  1           /* nave, tiros, HUD */
#define COL_BLUE    2           /* espaco */
#define COL_RED     3           /* cometa, chama, alertas */

#define MAX_AST     12
#define MAX_BULLET  4
#ifdef GR_MODE
/* GR: CG2 128x64, 2 KB de VRAM, porta 0x80 = 0x88 */
#define SCREEN_H    64
#define HUD_H       14
#define VIDEO_VAL   0x88
#define SHIP_HW     6           /* meia largura da nave */
#define SHIP_HH     4           /* meia altura (achatada) */
#define SHIP_HOME_Y 56
#define AST_RX1     4
#define AST_RX2     6
#define AST_RX3     9
#define AST_RY1     2
#define AST_RY2     3
#define AST_RY3     5
#define SHIP_VX     36
#define SHIP_VY     16
#define BULLET_VY   40
#define SPAWN_BASE  42
#define MAX_ON      7
#define STAR_COUNT  24
#define TITLE_SHIP_Y 44
#else
/* CG6: 128x192, 6 KB de VRAM, porta 0x80 = 0x98 */
#define SCREEN_H    192
#define HUD_H       24
#define VIDEO_VAL   0x98
#define SHIP_HW     7
#define SHIP_HH     8
#define SHIP_HOME_Y 172
#define AST_RX1     5
#define AST_RX2     8
#define AST_RX3     11
#define AST_RY1     5
#define AST_RY2     8
#define AST_RY3     11
#define SHIP_VX     36
#define SHIP_VY     30
#define BULLET_VY   76
#define SPAWN_BASE  46
#define MAX_ON      9
#define STAR_COUNT  44
#define TITLE_SHIP_Y 140
#endif
#define PLAY_TOP    HUD_H
#define PLAY_H      (SCREEN_H - HUD_H)
#define SHIP_MIN_Y  (PLAY_TOP + PLAY_H / 2)
#define SHIP_MAX_Y  (SCREEN_H - SHIP_HH - 2)

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
int ship_x, ship_y;             /* pixels */
int ship_x16, ship_y16;         /* 1/16 de pixel */
int vel_x, vel_y;               /* 1/16 px por quadro */
int ship_alive;
int score;
int lives;
int level_no;
int quota_left;                 /* rochas que faltam no nivel */
int ast_count;
int ast_size[MAX_AST];          /* 0 livre 3 grande 2 medio 1 pequeno */
int ast_x16[MAX_AST], ast_y16[MAX_AST];
int ast_vx[MAX_AST], ast_vy[MAX_AST];
int bullets_active;
int shots_fired;
int hits;
int destroyed;
int escaped;
int deaths;
int comet_active;
int comet_x, comet_y;
int comet_timer;
int invuln_timer;
int spawn_timer;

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
#else
static const signed char dir_y[16] = {
    -16, -15, -11, -6, 0, 6, 11, 15, 16, 15, 11, 6, 0, -6, -11, -15
};
#endif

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
 * Canal A: efeitos. Canal B: zumbido do cometa. Ruido no
 * canal C: explosao e impacto. Mixer 0x5C: IOA saida, IOB
 * entrada, tons A/B ligados, ruido so no C; a varredura da
 * matriz reescreve o mesmo valor, som e entrada nao brigam. */
#define AY_MIXER 0x5C

static int sfx_frames;
static int sfx_kind;    /* 1 tiro 2 explosao nave 3 impacto rocha
                           4 vida extra 5 cometa 6 rocha destruida
                           7 nivel novo */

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
static const unsigned char sfx_len[8] = { 0, 7, 36, 10, 44, 22, 16, 36 };
static const int sfx_a[8] = { 0, 382, 680, 560, 0, 720, 520, 0 };
static const signed char sfx_b[8] = { 0, -46, -14, -30, 0, -24, -20, 0 };
static const unsigned char sfx_v[8] =
    { 0, 9, 12, 10, 11, 11, 11, 10 };
static const unsigned char sfx_notes[6] = { 255, 191, 152, 127, 95, 95 };
static const unsigned char sfx_noise_p[8] =
    { 0, 0, 7, 11, 0, 0, 9, 0 };
static const unsigned char sfx_noise_v[8] =
    { 0, 0, 13, 9, 0, 0, 11, 0 };

static void sfx_start(int kind)
{
    if (sfx_frames > 0 && sfx_kind == 2 && kind != 2)
        return;      /* explosao da nave nao e cortada */
    sfx_kind = kind;
    sfx_frames = sfx_len[kind];
}

static int sfx_period;

static void sfx_tick(int dt)
{
    if (sfx_frames > 0) {
        sfx_frames -= dt;
        if (sfx_kind == 4 || sfx_kind == 7)
            sfx_period = sfx_notes[((sfx_len[sfx_kind] -
                                     sfx_frames) >> 3) +
                                   (sfx_kind == 7 ? 1 : 0)];
        else
            sfx_period = sfx_a[sfx_kind] +
                         sfx_b[sfx_kind] * sfx_frames;
        ay_tone(0, sfx_frames <= 0 ? 0 : sfx_period,
                sfx_frames <= 0 ? 0 : sfx_v[sfx_kind]);
    }
    if (comet_active)               /* zumbido do cometa */
        ay_tone(1, (frame_no & 8) ? 96 : 118, 5);
    else
        ay_tone(1, 0, 0);
    if (sfx_frames > 0 && sfx_noise_v[sfx_kind])
        ay_noise(sfx_noise_p[sfx_kind], sfx_noise_v[sfx_kind]);
    else
        ay_noise(16, 0);
}

/* ---------------- entrada: matriz direta pelo AY ----------------
 * Y1 (0xFD): A=01 I/joy-sobe=02 Q/joy-desce=04 Y/joy-esq=08
 *            1/joy-dir=10 9/fogo=20
 * Y0 (0xFE): P=04   Y5 (0xDF): M=02   Y7 (0x7F): O=02
 * Y4 (0xEF): espaco=08
 * Quem comeca escolhe o modo e os modos nao se misturam:
 * teclado usa O/P (lados), Q (sobe), A (desce) e M/espaco
 * (atira); joystick usa os direcionais e o fogo da linha
 * Y1, onde Q e eletricamente o "baixo". */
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
        0x7F, 0x02, MOVE_LEFT,      /* O esquerda */
        0xFE, 0x04, MOVE_RIGHT,     /* P direita */
        0xDF, 0x02, MOVE_FIRE,      /* M atira */
        0xEF, 0x08, MOVE_FIRE       /* espaco atira */
    };
    ri_input = 0;
    ri_y1 = scan_line(0xFD);
    input_fire_joy = (ri_y1 & 0x20) != 0;   /* fogo ou 9 */
    input_fire_key = 0;
    for (ri_kp = keys; ri_kp < keys + 12; ri_kp += 3)
        if (scan_line(ri_kp[0]) & ri_kp[1]) {
            if (ri_kp[2] == MOVE_FIRE)
                input_fire_key = 1;
            if (!control_joystick_mode)
                ri_input |= ri_kp[2];
        }
    if (control_joystick_mode) {
        if (ri_y1 & 0x02) ri_input |= MOVE_UP;    /* joy sobe */
        if (ri_y1 & 0x04) ri_input |= MOVE_DOWN;  /* joy desce */
        if (ri_y1 & 0x08) ri_input |= MOVE_LEFT;  /* joy esq */
        if (ri_y1 & 0x10) ri_input |= MOVE_RIGHT; /* joy dir */
        if (input_fire_joy) ri_input |= MOVE_FIRE;
    } else {
        if (ri_y1 & 0x04) ri_input |= MOVE_UP;    /* Q sobe */
        if (ri_y1 & 0x01) ri_input |= MOVE_DOWN;  /* A desce */
        if (input_fire_key) ri_input |= MOVE_FIRE;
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

/* diferenca horizontal com a volta da tela: fica entre -64
 * e 64, entao o quadrado nas colisoes nao estoura */
static int wrap_dx(int d)
{
    if (d > 64) d -= 128;
    if (d < -64) d += 128;
    return d;
}

/* dy reescalado para comparar com dx: na GR o pixel e alto
 * e o contorno e achatado, entao a distancia vertical em
 * pixels vale o dobro na geometria do jogo */
static int dy_scaled(int d)
{
#ifdef GR_MODE
    return d << 1;
#else
    return d;
#endif
}

/* ---------------- objetos ---------------- */
static unsigned char ast_shape[MAX_AST];
static unsigned char ast_rot[MAX_AST];
static unsigned char ast_rot_t[MAX_AST];
static signed char ast_wvx[MAX_AST][8];
static signed char ast_wvy[MAX_AST][8];
static unsigned char ast_px[MAX_AST], ast_py[MAX_AST];
static unsigned char ast_drawn[MAX_AST];
static unsigned char ast_dirty[MAX_AST];

static int bullet_x16[MAX_BULLET], bullet_y16[MAX_BULLET];
static unsigned char bullet_on[MAX_BULLET];
static unsigned char bullet_px[MAX_BULLET], bullet_py[MAX_BULLET];
static unsigned char bullet_drawn[MAX_BULLET];

static int comet_x16, comet_y16, comet_vx, comet_vy;
static int comet_px, comet_py;
static unsigned char comet_drawn;

static unsigned char ship_px, ship_py, ship_pflame;
static unsigned char ship_drawn;

static const unsigned char ast_rx_tab[4] =
    { 0, AST_RX1, AST_RX2, AST_RX3 };
static const unsigned char ast_ry_tab[4] =
    { 0, AST_RY1, AST_RY2, AST_RY3 };

/* quatro formas irregulares proprias: fator de raio (%) de
 * cada um dos 8 vertices */
static const unsigned char shape_factor[4][8] = {
    { 100, 80, 94, 72, 98, 84, 90, 76 },
    { 84, 100, 74, 96, 78, 100, 82, 92 },
    { 96, 74, 100, 86, 72, 94, 80, 88 },
    { 78, 92, 82, 100, 88, 74, 98, 84 }
};

static int cv_v, cv_a, cv_rx, cv_ry;
static signed char *cv_wx, *cv_wy;
static const unsigned char *cv_f;

static void compute_ast_vertices(int i)
{
    cv_rx = ast_rx_tab[ast_size[i]];
    cv_ry = ast_ry_tab[ast_size[i]];
    cv_wx = ast_wvx[i];
    cv_wy = ast_wvy[i];
    cv_f = shape_factor[ast_shape[i]];
    for (cv_v = 0; cv_v < 8; cv_v++) {
        cv_a = (ast_rot[i] + cv_v * 2) & 15;
        cv_wx[cv_v] = (signed char)
            (dir_x[cv_a] * cv_rx * cv_f[cv_v] / 1600);
#ifdef GR_MODE
        /* dir_y ja vem achatado na GR; compensa dobrando
         * o raio vertical na conta */
        cv_wy[cv_v] = (signed char)
            (dir_y[cv_a] * cv_ry * cv_f[cv_v] / 800);
#else
        cv_wy[cv_v] = (signed char)
            (dir_y[cv_a] * cv_ry * cv_f[cv_v] / 1600);
#endif
    }
    ast_dirty[i] = 1;
}

/* poligono de contorno fechado, com copia do outro lado
 * quando perto da lateral (a deriva horizontal da a volta).
 * O recorte vertical fica por conta de clip_ymin/ymax. */
static signed char *poly_vx, *poly_vy;
static int poly_n, poly_i, poly_j, poly_ox;

static void draw_poly_at(int px, int py, unsigned char c)
{
    for (poly_ox = -128; poly_ox <= 128; poly_ox += 128) {
        if (poly_ox < 0 && px >= 16)
            continue;
        if (poly_ox > 0 && px <= 112)
            continue;
        for (poly_i = 0; poly_i < poly_n; poly_i++) {
            poly_j = poly_i + 1;
            if (poly_j >= poly_n)
                poly_j = 0;
            line(px + poly_ox + poly_vx[poly_i],
                 py + poly_vy[poly_i],
                 px + poly_ox + poly_vx[poly_j],
                 py + poly_vy[poly_j], c);
        }
    }
}

static void draw_ast_at(int i, int px, int py, int erase)
{
    poly_vx = ast_wvx[i];
    poly_vy = ast_wvy[i];
    poly_n = 8;
    draw_poly_at(px, py, erase ? COL_BLUE :
                 ast_size[i] == 1 ? COL_YELLOW : COL_GREEN);
    /* crateras: dois pontos internos (apagados junto) */
    plot(px - 2, py, erase ? COL_BLUE : COL_RED);
    if (ast_size[i] == 3)
        plot(px + 3, py + 1, erase ? COL_BLUE : COL_RED);
}

/* nave de bico para cima: bico, asas, entalhe da cauda */
static const signed char ship_vx[6] = {
    0, SHIP_HW, SHIP_HW - 2, 0, -(SHIP_HW - 2), -SHIP_HW
};
static const signed char ship_vy[6] = {
    -SHIP_HH, SHIP_HH - 1, SHIP_HH, SHIP_HH - 3,
    SHIP_HH, SHIP_HH - 1
};
static const signed char flame_vx[3] = { -3, 0, 3 };
#ifdef GR_MODE
static const signed char flame_vy[3] = { SHIP_HH, SHIP_HH + 3, SHIP_HH };
#else
static const signed char flame_vy[3] = { SHIP_HH, SHIP_HH + 5, SHIP_HH };
#endif

static void draw_ship_at(int px, int py, int flame, int erase)
{
    poly_vx = (signed char *)ship_vx;
    poly_vy = (signed char *)ship_vy;
    poly_n = 6;
    draw_poly_at(px, py, erase ? COL_BLUE : COL_YELLOW);
    plot(px, py - 1, erase ? COL_BLUE : COL_RED);  /* cabine */
    if (flame) {
        poly_vx = (signed char *)flame_vx;
        poly_vy = (signed char *)flame_vy;
        poly_n = 3;
        draw_poly_at(px, py, erase ? COL_BLUE : COL_RED);
    }
}

static void draw_bullet_at(int px, int py, int erase)
{
    rect_fast(px, py, 2, 3, erase ? COL_BLUE : COL_YELLOW);
}

/* cometa: nucleo vermelho com cauda oposta ao movimento */
static int cm_i, cm_dir;

static void draw_comet_at(int px, int py, int erase)
{
    cm_dir = comet_vx >= 0 ? -1 : 1;
    rect_fast(px - 2, py - 1, 5, 3, erase ? COL_BLUE : COL_RED);
    plot(px, py, erase ? COL_BLUE : COL_YELLOW);
    for (cm_i = 1; cm_i <= 4; cm_i++) {
        plot(px + cm_dir * (2 + cm_i * 2), py - cm_i / 2,
             erase ? COL_BLUE : COL_YELLOW);
        plot(px + cm_dir * (2 + cm_i * 2), py + cm_i / 2,
             erase ? COL_BLUE : COL_GREEN);
    }
}

/* ---------------- fundo e HUD ---------------- */
static int bg_i;
static unsigned char star_x[STAR_COUNT], star_y[STAR_COUNT];

static void init_stars(void)
{
    for (bg_i = 0; bg_i < STAR_COUNT; bg_i++) {
        star_x[bg_i] = (unsigned char)rnd(128);
        star_y[bg_i] = (unsigned char)(PLAY_TOP + rnd(PLAY_H));
    }
}

static void draw_stars(void)
{
    for (bg_i = 0; bg_i < STAR_COUNT; bg_i++)
        plot(star_x[bg_i], star_y[bg_i],
             (bg_i & 3) ? COL_YELLOW : COL_GREEN);
}

/* estrelas descem devagar: sensacao de voo pelo campo */
static void update_stars(void)
{
    if (frame_no & 3)
        return;
    for (bg_i = 0; bg_i < STAR_COUNT; bg_i++) {
        plot(star_x[bg_i], star_y[bg_i], COL_BLUE);
        star_y[bg_i]++;
        if (star_y[bg_i] >= SCREEN_H) {
            star_y[bg_i] = PLAY_TOP;
            star_x[bg_i] = (unsigned char)rnd(128);
        }
        plot(star_x[bg_i], star_y[bg_i],
             (bg_i & 3) ? COL_YELLOW : COL_GREEN);
    }
}

static void draw_background(void)
{
    rect_fast(0, PLAY_TOP, 128, PLAY_H, COL_BLUE);
    init_stars();
    draw_stars();
}

static int msg_code;    /* 0 nada 1 nivel 2 prepare-se 3 cometa
                           4 vida extra 5 campo limpo */
static int msg_timer;
static int hud_last_score, hud_last_level, hud_last_lives;
static int hud_last_hi, hud_last_msg, hud_last_quota, hud_i;

static void set_msg(int code, int frames)
{
    msg_code = code;
    msg_timer = frames;
}

static const char *msg_text[6] = {
    "", "NIVEL", "PREPARE-SE", "COMETA!", "VIDA EXTRA!",
    "CAMPO LIMPO!"
};

static void draw_msg_area(void)
{
#ifdef GR_MODE
    rect_fast(52, 8, 76, 5, COL_BLUE);
    if (msg_code) {
        draw_text(52, 8, msg_text[msg_code],
                  msg_code >= 4 ? COL_GREEN : COL_RED, 1);
        if (msg_code == 1)
            draw_num(76, 8, level_no, 2, COL_YELLOW);
    } else {
        draw_text(52, 8, "RECORDE", COL_GREEN, 1);
        draw_num(84, 8, hi_score, 5, COL_YELLOW);
    }
#else
    rect_fast(56, 16, 72, 5, COL_BLUE);
    if (msg_code) {
        draw_text(56, 16, msg_text[msg_code],
                  msg_code >= 4 ? COL_GREEN : COL_RED, 1);
        if (msg_code == 1)
            draw_num(80, 16, level_no, 2, COL_YELLOW);
    }
#endif
}

static void draw_hud_frame(void)
{
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    rect_fast(0, HUD_H - 1, 128, 1, COL_GREEN);
#ifdef GR_MODE
    draw_text(2, 1, "PONTOS", COL_YELLOW, 1);
    draw_text(56, 1, "NIVEL", COL_YELLOW, 1);
    draw_text(92, 1, "NAVES", COL_YELLOW, 1);
    draw_text(2, 8, "FALTAM", COL_YELLOW, 1);
#else
    draw_text(2, 2, "PONTOS", COL_YELLOW, 1);
    draw_text(56, 2, "NIVEL", COL_YELLOW, 1);
    draw_text(92, 2, "NAVES", COL_YELLOW, 1);
    draw_text(2, 10, "RECORDE", COL_GREEN, 1);
    draw_text(2, 16, "FALTAM", COL_YELLOW, 1);
#endif
    hud_last_score = hud_last_level = hud_last_lives = -1;
    hud_last_hi = hud_last_msg = hud_last_quota = -1;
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
    hud_last = &hud_last_level; hud_x = 80;
    hud_val = level_no; hud_digits = 2; hud_num();
    if (lives != hud_last_lives) {
        hud_last_lives = lives;
        rect_fast(112, hud_y, 16, 5, COL_BLUE);
        for (hud_i = 0; hud_i < lives && hud_i < 3; hud_i++) {
            plot(114 + hud_i * 5, hud_y, COL_YELLOW);
            line(112 + hud_i * 5, hud_y + 4,
                 116 + hud_i * 5, hud_y + 4, COL_YELLOW);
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
#ifdef GR_MODE
    hud_last = &hud_last_quota; hud_x = 28; hud_y = 8;
#else
    hud_last = &hud_last_quota; hud_x = 28; hud_y = 16;
#endif
    hud_val = quota_left; hud_digits = 2; hud_num();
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
        set_msg(4, 60);
    }
    if (score > hi_score)
        hi_score = score;
    mirror_score();
}

/* ---------------- nascimento das rochas ---------------- */
static int sp_i, sp_size, sp_side;

static int max_on_screen(void)
{
    sp_i = 4 + level_no;
    if (sp_i > MAX_ON)
        sp_i = MAX_ON;
    return sp_i;
}

static int spawn_interval(void)
{
    sp_i = SPAWN_BASE - level_no * 3;
    if (sp_i < 18)
        sp_i = 18;
    return sp_i;
}

/* nasce uma rocha: maioria no topo, resto nas laterais
 * superiores cruzando na diagonal para baixo */
static void spawn_asteroid(void)
{
    for (sp_i = 0; sp_i < MAX_AST; sp_i++)
        if (!ast_size[sp_i])
            break;
    if (sp_i >= MAX_AST)
        return;
    sp_size = rnd(20);
    if (sp_size < 8)
        ast_size[sp_i] = 3;
    else if (sp_size < 15)
        ast_size[sp_i] = 2;
    else
        ast_size[sp_i] = 1;
    ast_shape[sp_i] = (unsigned char)rnd(4);
    ast_rot[sp_i] = (unsigned char)rnd(16);
    ast_rot_t[sp_i] = (unsigned char)(18 + rnd(18));
    ast_drawn[sp_i] = 0;
#ifdef GR_MODE
    ast_vy[sp_i] = 7 + rnd(6) + level_no;
    if (ast_vy[sp_i] > 20)
        ast_vy[sp_i] = 20;
#else
    ast_vy[sp_i] = 13 + rnd(10) + level_no * 2;
    if (ast_vy[sp_i] > 34)
        ast_vy[sp_i] = 34;
#endif
    sp_side = rnd(10);
    if (sp_side < 7) {                  /* topo */
        ast_x16[sp_i] = (8 + rnd(112)) << 4;
        ast_y16[sp_i] = (PLAY_TOP + 2) << 4;
        ast_vx[sp_i] = rnd(21) - 10;
    } else if (sp_side < 9) {           /* lateral esquerda */
        ast_x16[sp_i] = 3 << 4;
        ast_y16[sp_i] = (PLAY_TOP + rnd(PLAY_H / 3)) << 4;
        ast_vx[sp_i] = 12 + rnd(12);
    } else {                            /* lateral direita */
        ast_x16[sp_i] = 124 << 4;
        ast_y16[sp_i] = (PLAY_TOP + rnd(PLAY_H / 3)) << 4;
        ast_vx[sp_i] = -(12 + rnd(12));
    }
    compute_ast_vertices(sp_i);
    ast_count++;
}

static void clear_objects(void)
{
    for (sp_i = 0; sp_i < MAX_AST; sp_i++) {
        ast_size[sp_i] = 0;
        ast_drawn[sp_i] = 0;
    }
    ast_count = 0;
    for (sp_i = 0; sp_i < MAX_BULLET; sp_i++) {
        bullet_on[sp_i] = 0;
        bullet_drawn[sp_i] = 0;
    }
    bullets_active = 0;
    comet_active = 0;
    comet_drawn = 0;
    ship_drawn = 0;
}

/* apaga e libera a rocha i (sem pontos) */
static void remove_asteroid(int i)
{
    if (ast_drawn[i])
        draw_ast_at(i, ast_px[i], ast_py[i], 1);
    ast_size[i] = 0;
    ast_drawn[i] = 0;
    if (ast_count > 0)
        ast_count--;
}

/* tiro acertou a rocha i: encolhe ou destroi, com pontos */
static void hit_asteroid(int i)
{
    hits++;
    if (ast_drawn[i])
        draw_ast_at(i, ast_px[i], ast_py[i], 1);
    ast_drawn[i] = 0;
    if (ast_size[i] > 1) {
        add_score(ast_size[i] == 3 ? 20 : 30);
        ast_size[i]--;
        /* empurrao do impacto */
        ast_vx[i] += rnd(9) - 4;
        if (ast_vx[i] > 26) ast_vx[i] = 26;
        if (ast_vx[i] < -26) ast_vx[i] = -26;
        compute_ast_vertices(i);
        sfx_start(3);
    } else {
        add_score(50);
        destroyed++;
        if (quota_left > 0)
            quota_left--;
        ast_size[i] = 0;
        if (ast_count > 0)
            ast_count--;
        sfx_start(6);
    }
}

static int fb_i;

static void fire_bullet(void)
{
    for (fb_i = 0; fb_i < MAX_BULLET; fb_i++)
        if (!bullet_on[fb_i])
            break;
    if (fb_i >= MAX_BULLET)
        return;
    bullet_on[fb_i] = 1;
    bullet_drawn[fb_i] = 0;
    bullet_x16[fb_i] = ship_x16 - 16;
    bullet_y16[fb_i] = ship_y16 - (SHIP_HH + 3) * 16;
    bullets_active++;
    shots_fired++;
    sfx_start(1);
}

static void spawn_comet(void)
{
    comet_active = 1;
    comet_drawn = 0;
    if (rnd(2)) {
        comet_x16 = 4 << 4;
        comet_vx = 26 + rnd(10);
    } else {
        comet_x16 = 123 << 4;
        comet_vx = -(26 + rnd(10));
    }
#ifdef GR_MODE
    comet_y16 = (PLAY_TOP + 6 + rnd(10)) << 4;
    comet_vy = rnd(2) ? 2 : -2;
#else
    comet_y16 = (PLAY_TOP + 14 + rnd(36)) << 4;
    comet_vy = rnd(2) ? 4 : -4;
#endif
    comet_x = comet_x16 >> 4;
    comet_y = comet_y16 >> 4;
    set_msg(3, 50);
}

/* ---------------- atualizacao ---------------- */
static int up_i, up_step;

static void update_asteroids(int dt)
{
    for (up_i = 0; up_i < MAX_AST; up_i++) {
        if (!ast_size[up_i])
            continue;
        for (up_step = 0; up_step < dt; up_step++) {
            ast_x16[up_i] += ast_vx[up_i];
            ast_y16[up_i] += ast_vy[up_i];
            if (ast_x16[up_i] < 0)
                ast_x16[up_i] += 128 << 4;
            if (ast_x16[up_i] >= (128 << 4))
                ast_x16[up_i] -= 128 << 4;
        }
        if (ast_rot_t[up_i] > dt)
            ast_rot_t[up_i] = (unsigned char)(ast_rot_t[up_i] - dt);
        else {
            ast_rot_t[up_i] = 26;
            ast_rot[up_i] = (unsigned char)((ast_rot[up_i] + 1) & 15);
            compute_ast_vertices(up_i);
        }
        if ((ast_y16[up_i] >> 4) - ast_ry_tab[ast_size[up_i]] >
            SCREEN_H) {
            remove_asteroid(up_i);      /* saiu por baixo */
            escaped++;
        }
    }
}

static void update_bullets(int dt)
{
    for (up_i = 0; up_i < MAX_BULLET; up_i++) {
        if (!bullet_on[up_i])
            continue;
        bullet_y16[up_i] -= BULLET_VY * dt;
        if ((bullet_y16[up_i] >> 4) < PLAY_TOP + 1) {
            if (bullet_drawn[up_i])
                draw_bullet_at(bullet_px[up_i], bullet_py[up_i], 1);
            bullet_on[up_i] = 0;
            bullet_drawn[up_i] = 0;
            if (bullets_active > 0)
                bullets_active--;
        }
    }
}

static void update_comet(int dt)
{
    if (!comet_active)
        return;
    comet_x16 += comet_vx * dt;
    comet_y16 += comet_vy * dt;
    comet_x = comet_x16 >> 4;
    comet_y = comet_y16 >> 4;
#ifdef GR_MODE
    if (comet_y < PLAY_TOP + 4 || comet_y > PLAY_TOP + 22)
        comet_vy = -comet_vy;
#else
    if (comet_y < PLAY_TOP + 10 || comet_y > PLAY_TOP + 58)
        comet_vy = -comet_vy;
#endif
    if (comet_x < -8 || comet_x > 135) {
        if (comet_drawn)
            draw_comet_at(comet_px, comet_py, 1);
        comet_active = 0;
        comet_drawn = 0;
        comet_timer = 520 + rnd(320);
    }
}

/* ---------------- colisoes ---------------- */
static int co_i, co_j, co_dx, co_dy, co_r;

static int close_to_ship(int x, int y, int r)
{
    co_dx = wrap_dx(x - ship_x);
    co_dy = dy_scaled(y - ship_y);
    co_r = r + SHIP_HW - 2;
    return co_dx * co_dx + co_dy * co_dy <= co_r * co_r;
}

static int ship_collisions(void)
{
    for (co_i = 0; co_i < MAX_AST; co_i++) {
        if (!ast_size[co_i])
            continue;
        if (close_to_ship(ast_x16[co_i] >> 4, ast_y16[co_i] >> 4,
                          ast_rx_tab[ast_size[co_i]]))
            return 1;
    }
    if (comet_active && close_to_ship(comet_x, comet_y, 4))
        return 1;
    return 0;
}

static int bc_px, bc_py;

static void bullet_collisions(void)
{
    for (co_j = 0; co_j < MAX_BULLET; co_j++) {
        if (!bullet_on[co_j])
            continue;
        bc_px = bullet_x16[co_j] >> 4;
        bc_py = bullet_y16[co_j] >> 4;
        if (comet_active) {
            co_dx = wrap_dx(comet_x - bc_px);
            co_dy = dy_scaled(comet_y - bc_py);
            if (co_dx * co_dx + co_dy * co_dy <= 49) {
                if (comet_drawn)
                    draw_comet_at(comet_px, comet_py, 1);
                comet_active = 0;
                comet_drawn = 0;
                comet_timer = 520 + rnd(320);
                hits++;
                add_score(200);
                sfx_start(5);
                if (bullet_drawn[co_j])
                    draw_bullet_at(bullet_px[co_j],
                                   bullet_py[co_j], 1);
                bullet_on[co_j] = 0;
                bullet_drawn[co_j] = 0;
                if (bullets_active > 0)
                    bullets_active--;
                continue;
            }
        }
        for (co_i = 0; co_i < MAX_AST; co_i++) {
            if (!ast_size[co_i])
                continue;
            co_dx = wrap_dx((ast_x16[co_i] >> 4) - bc_px);
            co_dy = dy_scaled((ast_y16[co_i] >> 4) - bc_py);
            co_r = ast_rx_tab[ast_size[co_i]] + 1;
            if (co_dx * co_dx + co_dy * co_dy <= co_r * co_r) {
                if (bullet_drawn[co_j])
                    draw_bullet_at(bullet_px[co_j],
                                   bullet_py[co_j], 1);
                bullet_on[co_j] = 0;
                bullet_drawn[co_j] = 0;
                if (bullets_active > 0)
                    bullets_active--;
                hit_asteroid(co_i);
                break;
            }
        }
    }
}

/* ---------------- desenho incremental ----------------
 * Cada objeto so apaga/redesenha quando muda de pixel ou de
 * forma; a nave pisca enquanto invulneravel. */
static int rn_i, rn_px, rn_py, rn_flame, rn_visible;

static void render_objects(void)
{
    for (rn_i = 0; rn_i < MAX_AST; rn_i++) {
        if (!ast_size[rn_i])
            continue;
        rn_px = ast_x16[rn_i] >> 4;
        rn_py = ast_y16[rn_i] >> 4;
        if (!ast_drawn[rn_i] || ast_dirty[rn_i] ||
            rn_px != ast_px[rn_i] || rn_py != ast_py[rn_i]) {
            if (ast_drawn[rn_i])
                draw_ast_at(rn_i, ast_px[rn_i], ast_py[rn_i], 1);
            draw_ast_at(rn_i, rn_px, rn_py, 0);
            ast_px[rn_i] = (unsigned char)rn_px;
            ast_py[rn_i] = (unsigned char)rn_py;
            ast_drawn[rn_i] = 1;
            ast_dirty[rn_i] = 0;
        }
    }
    for (rn_i = 0; rn_i < MAX_BULLET; rn_i++) {
        if (!bullet_on[rn_i])
            continue;
        rn_px = bullet_x16[rn_i] >> 4;
        rn_py = bullet_y16[rn_i] >> 4;
        if (!bullet_drawn[rn_i] || rn_px != bullet_px[rn_i] ||
            rn_py != bullet_py[rn_i]) {
            if (bullet_drawn[rn_i])
                draw_bullet_at(bullet_px[rn_i], bullet_py[rn_i], 1);
            draw_bullet_at(rn_px, rn_py, 0);
            bullet_px[rn_i] = (unsigned char)rn_px;
            bullet_py[rn_i] = (unsigned char)rn_py;
            bullet_drawn[rn_i] = 1;
        }
    }
    if (comet_active) {
        if (!comet_drawn || comet_x != comet_px ||
            comet_y != comet_py) {
            if (comet_drawn)
                draw_comet_at(comet_px, comet_py, 1);
            draw_comet_at(comet_x, comet_y, 0);
            comet_px = comet_x;
            comet_py = comet_y;
            comet_drawn = 1;
        }
    }
    rn_visible = ship_alive;
    if (invuln_timer > 0 && (frame_no & 4))
        rn_visible = 0;
    rn_flame = (frame_no & 2) ? 1 : 0;
    if (rn_visible) {
        if (!ship_drawn || ship_x != ship_px || ship_y != ship_py ||
            rn_flame != ship_pflame) {
            if (ship_drawn)
                draw_ship_at(ship_px, ship_py, ship_pflame, 1);
            draw_ship_at(ship_x, ship_y, rn_flame, 0);
            ship_px = (unsigned char)ship_x;
            ship_py = (unsigned char)ship_y;
            ship_pflame = (unsigned char)rn_flame;
            ship_drawn = 1;
        }
    } else if (ship_drawn) {
        draw_ship_at(ship_px, ship_py, ship_pflame, 1);
        ship_drawn = 0;
    }
}

/* ---------------- partida ---------------- */
#define ST_PLAY    0
#define ST_EXPLODE 1
#define ST_RESPAWN 2

static int pl_state, pl_timer, pl_input, pl_dt, pl_step;
static int fire_cooldown, level_timer;
static int death_x, death_y, death_r;
static int mv_tx, mv_ty;

static void draw_explosion(int r, int erase)
{
    for (rn_i = 0; rn_i < 16; rn_i += 2)
        plot(death_x + div16(dir_x[rn_i] * r),
             death_y + div16(dir_y[rn_i] * r),
             erase ? COL_BLUE : (rn_i & 4) ? COL_RED : COL_YELLOW);
}

static void kill_ship(void)
{
    deaths++;
    lives--;
    ship_alive = 0;
    if (ship_drawn)
        draw_ship_at(ship_px, ship_py, ship_pflame, 1);
    ship_drawn = 0;
    death_x = ship_x;
    death_y = ship_y;
    death_r = 2;
    pl_state = ST_EXPLODE;
    pl_timer = 42;
    sfx_start(2);
}

static void respawn_ship(void)
{
    /* remove rochas vizinhas para renascer com folga */
    ship_x = 64;
    ship_y = SHIP_HOME_Y;
    for (rn_i = 0; rn_i < MAX_AST; rn_i++)
        if (ast_size[rn_i] &&
            close_to_ship(ast_x16[rn_i] >> 4, ast_y16[rn_i] >> 4,
                          ast_rx_tab[ast_size[rn_i]] + 16))
            remove_asteroid(rn_i);
    ship_x16 = ship_x << 4;
    ship_y16 = ship_y << 4;
    vel_x = 0;
    vel_y = 0;
    ship_alive = 1;
    ship_drawn = 0;
    invuln_timer = 64;
}

static void start_level(void)
{
    quota_left = 8 + level_no * 2;
    if (quota_left > 30)
        quota_left = 30;
    spawn_timer = 10;
    set_msg(1, 56);
}

static void play_game(void)
{
    clip_ymin = (unsigned char)(PLAY_TOP + 32);
    clip_ymax_ex = (unsigned char)(SCREEN_H + 32);
    clear_objects();
    draw_hud_frame();
    draw_background();
    respawn_ship();
    invuln_timer = 50;
    start_level();
    comet_timer = 520 + rnd(320);
    pl_state = ST_PLAY;
    pl_timer = 0;
    fire_cooldown = 0;
    level_timer = 0;
    msg_timer = 56;
    draw_hud();
    render_objects();

    for (;;) {
        pl_dt = frame_wait();
        frame_no++;
        pl_input = read_input();

        if (msg_timer > 0) {
            msg_timer -= pl_dt;
            if (msg_timer <= 0)
                msg_code = 0;
        }
        if (invuln_timer > 0) invuln_timer -= pl_dt;
        if (fire_cooldown > 0) fire_cooldown -= pl_dt;

        if (pl_state == ST_PLAY && ship_alive) {
            mv_tx = 0;
            mv_ty = 0;
            if (pl_input & MOVE_LEFT) mv_tx = -SHIP_VX;
            if (pl_input & MOVE_RIGHT) mv_tx = SHIP_VX;
            if (pl_input & MOVE_UP) mv_ty = -SHIP_VY;
            if (pl_input & MOVE_DOWN) mv_ty = SHIP_VY;
            for (pl_step = 0; pl_step < pl_dt; pl_step++) {
                /* velocidade persegue o alvo: resposta firme
                 * com um toque de deslizamento */
                if (vel_x < mv_tx) {
                    vel_x += 14;
                    if (vel_x > mv_tx) vel_x = mv_tx;
                } else if (vel_x > mv_tx) {
                    vel_x -= 14;
                    if (vel_x < mv_tx) vel_x = mv_tx;
                }
                if (vel_y < mv_ty) {
                    vel_y += 12;
                    if (vel_y > mv_ty) vel_y = mv_ty;
                } else if (vel_y > mv_ty) {
                    vel_y -= 12;
                    if (vel_y < mv_ty) vel_y = mv_ty;
                }
                ship_x16 += vel_x;
                ship_y16 += vel_y;
                if (ship_x16 < (SHIP_HW + 1) * 16) {
                    ship_x16 = (SHIP_HW + 1) * 16;
                    vel_x = 0;
                }
                if (ship_x16 > (127 - SHIP_HW) * 16) {
                    ship_x16 = (127 - SHIP_HW) * 16;
                    vel_x = 0;
                }
                if (ship_y16 < SHIP_MIN_Y * 16) {
                    ship_y16 = SHIP_MIN_Y * 16;
                    vel_y = 0;
                }
                if (ship_y16 > SHIP_MAX_Y * 16) {
                    ship_y16 = SHIP_MAX_Y * 16;
                    vel_y = 0;
                }
            }
            ship_x = ship_x16 >> 4;
            ship_y = ship_y16 >> 4;
            if ((pl_input & MOVE_FIRE) && fire_cooldown <= 0) {
                fire_cooldown = 6;
                fire_bullet();
            }
        }

        /* nascimentos e cometa, fora da pausa de nivel */
        if (pl_state == ST_PLAY && level_timer == 0) {
            spawn_timer -= pl_dt;
            if (spawn_timer <= 0) {
                spawn_timer = spawn_interval();
                if (ast_count < max_on_screen())
                    spawn_asteroid();
            }
            if (!comet_active) {
                comet_timer -= pl_dt;
                if (comet_timer <= 0)
                    spawn_comet();
            }
        }

        update_stars();
        update_asteroids(pl_dt);
        update_bullets(pl_dt);
        update_comet(pl_dt);
        bullet_collisions();
        if (pl_state == ST_PLAY && ship_alive &&
            invuln_timer <= 0 && ship_collisions())
            kill_ship();

        if (pl_state == ST_EXPLODE) {
            draw_explosion(death_r, 1);
            death_r += pl_dt;
            if (death_r > 13) death_r = 13;
            pl_timer -= pl_dt;
            render_objects();
            if (pl_timer > 0)
                draw_explosion(death_r, 0);
            else {
                draw_explosion(death_r, 1);
                if (lives <= 0)
                    return;
                pl_state = ST_RESPAWN;
                pl_timer = 30;
                set_msg(2, 60);
                msg_timer = 60;
            }
        } else if (pl_state == ST_RESPAWN) {
            render_objects();
            pl_timer -= pl_dt;
            if (pl_timer <= 0) {
                respawn_ship();
                pl_state = ST_PLAY;
            }
        } else {
            render_objects();
            if (quota_left <= 0 && level_timer == 0) {
                level_timer = 56;
                set_msg(5, 56);
                msg_timer = 56;
                sfx_start(7);
            } else if (level_timer > 0) {
                level_timer -= pl_dt;
                if (level_timer <= 0) {
                    level_timer = 0;
                    level_no++;
                    /* campo limpo para o nivel seguinte */
                    for (rn_i = 0; rn_i < MAX_AST; rn_i++)
                        if (ast_size[rn_i])
                            remove_asteroid(rn_i);
                    if (comet_active) {
                        if (comet_drawn)
                            draw_comet_at(comet_px, comet_py, 1);
                        comet_active = 0;
                        comet_drawn = 0;
                    }
                    comet_timer = 520 + rnd(320);
                    invuln_timer = 40;
                    start_level();
                    msg_timer = 56;
                }
            }
        }

        sfx_tick(pl_dt);
        draw_hud();
    }
}

/* ---------------- telas ---------------- */
static int scr_input, scr_prev, scr_dt;

static void title_screen(void)
{
    clip_ymin = 32;
    clip_ymax_ex = (unsigned char)(SCREEN_H + 32);
    clear_objects();
    ship_alive = 1;
    invuln_timer = 0;
    ship_x = 64;
    ship_y = TITLE_SHIP_Y;
    ship_x16 = ship_x << 4;
    ship_y16 = ship_y << 4;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    init_stars();
    /* estrelas na tela toda no titulo */
    for (bg_i = 0; bg_i < STAR_COUNT; bg_i++)
        plot(rnd(128), rnd(SCREEN_H),
             (bg_i & 3) ? COL_YELLOW : COL_GREEN);
    /* rochas decorativas cruzando numa faixa livre do
     * titulo, sem apagar o texto */
    level_no = 1;
    for (bg_i = 0; bg_i < 5; bg_i++) {
        spawn_asteroid();
        ast_x16[sp_i] = (14 + bg_i * 26) << 4;
#ifdef GR_MODE
        ast_y16[sp_i] = (22 + (bg_i * 7) % 14) << 4;
#else
        ast_y16[sp_i] = (80 + (bg_i * 23) % 44) << 4;
#endif
        ast_vy[sp_i] = ast_vy[sp_i] / 2 + 2;
    }
#ifdef GR_MODE
    draw_text_c(1, "ASTEROID FIELD", COL_YELLOW, 1);
    draw_text_c(9, "DESVIE E DESTRUA AS ROCHAS", COL_GREEN, 1);
    draw_text_c(52, "O P LADOS Q A SOBE DESCE", COL_YELLOW, 1);
    draw_text_c(58, "M TECLADO - FOGO JOYSTICK", COL_GREEN, 1);
#else
    draw_text_c(14, "ASTEROID", COL_YELLOW, 3);
    draw_text_c(32, "FIELD", COL_YELLOW, 3);
    draw_text_c(56, "DESVIE E DESTRUA AS ROCHAS", COL_GREEN, 1);
    draw_text_c(164, "O P LADOS - Q SOBE - A DESCE", COL_YELLOW, 1);
    draw_text_c(174, "M ATIRA - FOGO JOYSTICK", COL_GREEN, 1);
#endif
    ship_px = (unsigned char)ship_x;
    ship_py = (unsigned char)ship_y;
    ship_pflame = 1;
    scr_prev = 0xFFFF;
    render_objects();
    for (;;) {
        scr_dt = frame_wait();
        frame_no++;
        scr_input = read_input();
        if ((input_fire_key || input_fire_joy) &&
            !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            sound_off();
            return;
        }
        scr_prev = 0;
        if (input_fire_key || input_fire_joy)
            scr_prev = MOVE_FIRE;
        update_asteroids(scr_dt);
        /* rocha que saiu da faixa do titulo volta ao topo
         * dela; se alguma sumiu, nasce outra na faixa */
        for (bg_i = 0; bg_i < MAX_AST; bg_i++) {
            if (!ast_size[bg_i])
                continue;
#ifdef GR_MODE
            if ((ast_y16[bg_i] >> 4) > 40)
                ast_y16[bg_i] = 20 << 4;
#else
            if ((ast_y16[bg_i] >> 4) > 130)
                ast_y16[bg_i] = 74 << 4;
#endif
        }
        while (ast_count < 5) {
            spawn_asteroid();
            ast_x16[sp_i] = (10 + rnd(108)) << 4;
#ifdef GR_MODE
            ast_y16[sp_i] = 20 << 4;
#else
            ast_y16[sp_i] = 74 << 4;
#endif
            ast_vy[sp_i] = ast_vy[sp_i] / 2 + 2;
        }
#ifdef GR_MODE
        ship_y = TITLE_SHIP_Y + ((frame_no >> 4) & 1);
#else
        ship_y = TITLE_SHIP_Y + ((frame_no >> 4) & 1);
#endif
        render_objects();
    }
}

static void draw_stat(int y, const char *label, int value,
                      int digits)
{
    draw_text(26, y, label, COL_GREEN, 1);
    draw_num(62, y, value, digits, COL_YELLOW);
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef GR_MODE
    rect_fast(14, 6, 100, 52, COL_GREEN);
    rect_fast(16, 8, 96, 48, COL_BLUE);
    draw_text_c(11, "FIM DE JOGO", COL_YELLOW, 1);
    draw_stat(20, "PONTOS", score, 5);
    draw_stat(27, "RECORDE", hi_score, 5);
    draw_stat(34, "NIVEL", level_no, 2);
    draw_stat(41, "DESTRUIDAS", destroyed, 3);
    draw_text_c(50, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 52, 100, 88, COL_GREEN);
    rect_fast(16, 54, 96, 84, COL_BLUE);
    draw_text_c(62, "FIM DE JOGO", COL_YELLOW, 2);
    draw_stat(86, "PONTOS", score, 5);
    draw_stat(96, "RECORDE", hi_score, 5);
    draw_stat(106, "NIVEL", level_no, 2);
    draw_stat(116, "DESTRUIDAS", destroyed, 3);
    draw_stat(126, "ACERTOS", hits, 3);
    draw_text_c(132, "FOGO VOLTA", COL_GREEN, 1);
#endif
    for (;;) {
        scr_input = read_input();
        if ((input_fire_key || input_fire_joy) &&
            !(scr_prev & MOVE_FIRE))
            return;
        scr_prev = 0;
        if (input_fire_key || input_fire_joy)
            scr_prev = MOVE_FIRE;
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
    clip_ymax_ex = (unsigned char)(SCREEN_H + 32);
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
        destroyed = 0;
        escaped = 0;
        deaths = 0;
        next_extra = 5000;
        mirror_score();
        play_game();
        if (score > hi_score)
            hi_score = score;
        mirror_score();
        game_over_screen();
    }
    return 0;
}
