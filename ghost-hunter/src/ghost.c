/*
 * GHOST HUNTER MC-1000 - conjunto "MC 1000 - VZ200"
 * --------------------------------------------------
 * Base declarada: titulo "Ghost Hunter" do catalogo da Dick
 * Smith Electronics para o VZ-200. Este programa NAO e uma
 * traducao nem copia do original: e uma implementacao original,
 * escrita do zero em C (z88dk, alvo +mc1000), das regras
 * genericas do genero labirinto com fantasmas: o cacador percorre
 * um labirinto comendo pontos, fantasmas o perseguem, lanternas
 * nos cantos invertem a caca por alguns segundos e limpar o
 * labirinto avanca de fase. Codigo, labirinto, desenhos, fonte e
 * sons sao proprios; nenhum codigo ou grafico do jogo do VZ-200
 * (nem de Pac-Man) foi copiado.
 *
 * Duas versoes de video, do mesmo codigo-fonte:
 *  - CG6 (padrao): 128x192, 4 cores, 6 KiB de VRAM, porta
 *    0x80 = 0x98. Labirinto em casas de 8x8, HUD em cima.
 *  - GR (-DGR_MODE): o modo GR do MC-1000, 128x64, 4 cores,
 *    2 KiB de VRAM, porta 0x80 = 0x88. Mesmo labirinto e
 *    regras, casas de 4x3, sprites miniatura e HUD no painel
 *    lateral. (64x64 em 4 cores seria o CG1 de 1 KiB, nao o
 *    GR do MC-1000.)
 *
 * Motor no padrao dos outros jogos MC-1000 do Marcelo:
 *  - Modo de jogo (gaming mode): fita principal com
 *    -subtype=gaming (TLOAD, origem 0x0100, entrada 0x0200),
 *    pagina de variaveis 0x0100-0x01FF reinicializada na partida
 *    (musica/shape desligados com 0xFF, MC_JOB/MC_JOBM = RET,
 *    placar espelhado em MC_SCOREA/MC_SCOREB) e IRQ da ROM NAO
 *    encadeada; IRQ propria de 368 Hz so conta ticks.
 *  - MC6847 em CG6: 128x192, 4 cores, VRAM direta em 0x8000.
 *    Porta 0x80 = 0x98 (CSS=0): 0=verde (paredes, casaco),
 *    1=amarelo (pontos, lanternas, HUD), 2=azul (fundo do
 *    labirinto), 3=vermelho (fantasma chefe, chapeu). CSS=1
 *    (buff/ciano/magenta/laranja) nao tem o azul escuro de
 *    fundo nem o verde das paredes desta cena.
 *  - Desenho incremental: labirinto desenhado uma vez por fase;
 *    por quadro so os sprites sao apagados (restaurando fundo e
 *    ponto sob eles) e redesenhados na posicao nova. HUD so
 *    redesenha quando pontos/vidas/fase mudam.
 *  - Entrada direta da matriz pelo AY-3-8910, reg7 reescrito a
 *    cada varredura. Joystick 1 em paralelo a linha Y1
 *    (sobe=I, desce=Q, esquerda=Y, direita=1, fogo=9): quem
 *    comeca escolhe o modo, porque Q e eletricamente o "baixo"
 *    do joystick. Teclado: Q sobe, A desce, O/P lados, M comeca.
 *  - Movimento compensado por ticks: se um quadro atrasar, o
 *    jogo da ate 2 passos de movimento para manter a velocidade.
 *
 * Regras:
 *  - Ponto = 10, lanterna = 50, fantasma durante a lanterna =
 *    200/400/800/1600 em cadeia, chave bonus = 300 (aparece no
 *    centro apos 70 pontos comidos na fase, por 10 s).
 *  - 3 fantasmas com personalidades: perseguidor (mira no
 *    cacador), emboscador (mira 3 casas a frente) e timido
 *    (persegue de longe, foge para o canto de perto). Periodos
 *    curtos de dispersao para os cantos alternam com a caca.
 *  - Lanterna acesa: fantasmas fogem e podem ser comidos por
 *    alguns segundos (menos tempo nas fases seguintes); comido,
 *    o fantasma some e renasce no centro apos 3 s.
 *  - Tocar num fantasma sem lanterna perde uma vida; os pontos
 *    ja comidos ficam. 3 vidas, vida extra aos 5000 pontos.
 *  - Limpar os 152 pontos e 4 lanternas avanca de fase:
 *    fantasmas mais rapidos e lanterna mais curta.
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

#define COLS        16
#define ROWS        20
#define FPS         24          /* quadro de 15 ticks de 368 Hz */
#define NGHOST      3
#ifdef GR_MODE
#define SCREEN_H    64
#define VIDEO_PORT  0x88        /* GR: 128x64, 4 cores, 2 KiB */
#define MAZE_Y      2           /* labirinto: y 2..61, x 0..63 */
#define TILE_W      4
#define TILE_H      3
#define SPR_W       4
#define SPR_H       3
#else
#define SCREEN_H    192
#define VIDEO_PORT  0x98        /* CG6: 128x192, 4 cores, 6 KiB */
#define HUD_H       24          /* painel superior */
#define MAZE_Y      24          /* labirinto: y 24..183 */
#define TILE_W      8
#define TILE_H      8
#define SPR_W       8
#define SPR_H       8
#endif

static int tile_x_of(int px) { return px / TILE_W; }
static int tile_y_of(int py) { return (py - MAZE_Y) / TILE_H; }

/* direcoes: 0 cima, 1 esquerda, 2 baixo, 3 direita */
static const signed char dir_dx[4] = { 0, -1, 0, 1 };
static const signed char dir_dy[4] = { -1, 0, 1, 0 };

static void plot(int x, int y, unsigned char c);
static void rect_fast(int x, int y, int w, int h, unsigned char c);

/* estado exposto (o smoke test le pelo .map) */
struct ent { int x, y, dir, state, timer; };
struct ent player;
struct ent ghosts[NGHOST];
int score;
int lives;
int level_no;
int pellets_left;
int pellets_eaten;
int ghosts_eaten;
int deaths;
int fright_timer;
int bonus_active;
int control_joystick_mode;

static int hi_score;
static int frame_no;
static int next_extra;
static int fright_chain;
static int bonus_timer;
static int bonus_shown;         /* chave ja apareceu nesta fase */
static int mode_timer;          /* caca/dispersao */
static int scatter;             /* 1 = fantasmas nos cantos */
static unsigned int rng_state;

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

/* pixel direto na VRAM (sprites e texto escala 1) */
static const unsigned char px_mask[4] = { 0x3F, 0xCF, 0xF3, 0xFC };
static const unsigned char px_shift[4] = { 6, 4, 2, 0 };
static unsigned char *pf_p;
static void plot_fast(int x, int y, unsigned char c)
{
    pf_p = (unsigned char *)(0x8000 + (y << 5) + (x >> 2));
    *pf_p = (unsigned char)((*pf_p & px_mask[x & 3]) |
                            (c << px_shift[x & 3]));
}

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
    {'U', 0x5B6F}, {'V', 0x5B6A}, {'W', 0x5B7D}, {'X', 0x5AAD},
    {'Y', 0x5A92}, {'-', 0x01C0}, {'!', 0x2482},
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
                        plot_fast(dt_x + dt_col, dt_y + dt_r, dt_c);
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

/* ---------------- som (AY-3-8910) ----------------
 * Canal A: efeitos. Mixer 0x7E: IOA saida (bit6=1), IOB entrada
 * (bit7=0), tom A ligado, tons B/C e ruido desligados. A
 * varredura da matriz reescreve este mesmo valor no reg7. */
#define AY_MIXER 0x7E

static int sfx_frames;
static int sfx_kind; /* 1 ponto 2 lanterna 3 fantasma 4 morte
                        5 fanfarra 6 chave */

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
    /* morte/fanfarra nao sao cortadas por bip de ponto */
    if (sfx_frames > 0 && sfx_kind >= 4 && kind < 4)
        return;
    if (kind == 1 && sfx_frames > 2)
        return;                     /* ponto nao corta o resto */
    sfx_kind = kind;
    sfx_frames = (kind == 1) ? 3 : (kind == 2) ? 18 :
                 (kind == 3) ? 16 : (kind == 4) ? 40 :
                 (kind == 5) ? 48 : 14;
}

static int sfx_period, sfx_vol;

static void sfx_tick(void)
{
    if (sfx_frames <= 0)
        return;
    sfx_frames--;
    sfx_vol = 10;
    if (sfx_kind == 1)      /* bip alternado do ponto */
        sfx_period = (pellets_eaten & 1) ? 190 : 143;
    else if (sfx_kind == 2) /* lanterna: sobe */
        sfx_period = 320 - (18 - sfx_frames) * 12;
    else if (sfx_kind == 3) /* fantasma comido: varre p/ cima */
        sfx_period = 420 - (16 - sfx_frames) * 22;
    else if (sfx_kind == 4) /* morte: desce */
        sfx_period = 120 + (40 - sfx_frames) * 14;
    else if (sfx_kind == 5) { /* fanfarra de fase/vida extra */
        static const int notes5[6] = { 255, 191, 152, 127, 95, 95 };
        sfx_period = notes5[(48 - sfx_frames) >> 3];
        sfx_vol = 11;
    } else                  /* chave: dois bips agudos */
        sfx_period = (sfx_frames > 7) ? 127 : 95;
    ay_tone(sfx_frames <= 0 ? 0 : sfx_period,
            sfx_frames <= 0 ? 0 : sfx_vol);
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
    next_frame += 15;                   /* ~24,5 fps */
    if ((int)(ticks - next_frame) > 15)
        next_frame = ticks;
    while ((int)(ticks - next_frame) < 0) {
        if (++fw_guard > 20000U) {
            next_frame = ticks;
            break;
        }
    }
}

static unsigned int rnd(void)
{
    rng_state ^= rng_state << 7;
    rng_state ^= rng_state >> 9;
    rng_state ^= rng_state << 8;
    return rng_state;
}

/* ---------------- labirinto original ----------------
 * 16x20 casas de 8x8. # parede, . ponto, o lanterna,
 * G centro dos fantasmas (sem ponto), P saida do cacador. */
static const char *maze[ROWS] = {
    "################",
    "#......##......#",
    "#.####.##.####.#",
    "#o#..........#o#",
    "#.#.##.##.##.#.#",
    "#...##....##...#",
    "###.##.##.##.###",
    "#......##......#",
    "#.####....####.#",
    "#.#....GG....#.#",
    "#.#.##.GG.##.#.#",
    "#...##....##...#",
    "#.####.##.####.#",
    "#......##......#",
    "#.####.##.####.#",
    "#o....#..#....o#",
    "#.####....####.#",
    "#......P#......#",
    "#..............#",
    "################"
};

/* 0 nada, 1 ponto, 2 lanterna */
static unsigned char pellets[COLS * ROWS];

static int tile_wall(int tx, int ty)
{
    if (tx < 0 || tx >= COLS || ty < 0 || ty >= ROWS)
        return 1;
    return maze[ty][tx] == '#';
}

static int can_go(int tx, int ty, int dir)
{
    return !tile_wall(tx + dir_dx[dir], ty + dir_dy[dir]);
}

static void init_pellets(void)
{
    int tx, ty;
    pellets_left = 0;
    for (ty = 0; ty < ROWS; ty++)
        for (tx = 0; tx < COLS; tx++) {
            char c = maze[ty][tx];
            unsigned char v = (c == '.') ? 1 : (c == 'o') ? 2 : 0;
            pellets[ty * COLS + tx] = v;
            if (v)
                pellets_left++;
        }
    pellets_eaten = 0;
    bonus_shown = 0;
    bonus_active = 0;
    bonus_timer = 0;
}

/* ---------------- desenho ---------------- */

static void draw_pellet(int tx, int ty)
{
    unsigned char v = pellets[ty * COLS + tx];
    int x = tx * TILE_W, y = MAZE_Y + ty * TILE_H;
    if (v == 1)
#ifdef GR_MODE
        plot_fast(x + 2, y + 1, COL_YELLOW);
#else
        rect_fast(x + 3, y + 3, 2, 2, COL_YELLOW);
#endif
    else if (v == 2) {              /* lanterna */
#ifdef GR_MODE
        rect_fast(x + 1, y, 2, 3, COL_YELLOW);
        plot_fast(x + 1, y + 1, COL_RED);
        plot_fast(x + 2, y + 1, COL_RED);
#else
        rect_fast(x + 3, y + 1, 2, 6, COL_YELLOW);
        rect_fast(x + 1, y + 3, 6, 2, COL_YELLOW);
        rect_fast(x + 3, y + 3, 2, 2, COL_RED);
#endif
    }
}

/* padroes de casa prontos em bytes de VRAM: parede (bloco
 * verde de miolo azul), ponto, lanterna, vazia. Desenhar casa
 * a casa com rect_fast levava ~1 s por labirinto; escrevendo
 * os bytes direto cai para uma fracao disso. */
#ifdef GR_MODE
/* casa 4x3 = 1 byte por linha */
static const unsigned char tile_pat[4][3] = {
    { 0x00, 0x28, 0x00 },
    { 0xAA, 0xA6, 0xAA },
    { 0x96, 0x7D, 0x96 },
    { 0xAA, 0xAA, 0xAA }
};
#else
/* casa 8x8 = 2 bytes por linha */
static const unsigned char tile_pat[4][8][2] = {
    { {0x00,0x00},{0x00,0x00},{0x0A,0xA0},{0x0A,0xA0},
      {0x0A,0xA0},{0x0A,0xA0},{0x00,0x00},{0x00,0x00} },
    { {0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA},{0xA9,0x6A},
      {0xA9,0x6A},{0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA} },
    { {0xAA,0xAA},{0xA9,0x6A},{0xA9,0x6A},{0x97,0xD6},
      {0x97,0xD6},{0xA9,0x6A},{0xA9,0x6A},{0xAA,0xAA} },
    { {0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA},
      {0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA},{0xAA,0xAA} }
};
#endif

static void draw_tile(int tx, int ty)
{
    int r, type;
    unsigned char *p;
    if (tile_wall(tx, ty))
        type = 0;
    else if (pellets[ty * COLS + tx] == 1)
        type = 1;
    else if (pellets[ty * COLS + tx] == 2)
        type = 2;
    else
        type = 3;
#ifdef GR_MODE
    p = (unsigned char *)(0x8000 + ((MAZE_Y + ty * TILE_H) << 5) + tx);
    for (r = 0; r < TILE_H; r++, p += 32)
        p[0] = tile_pat[type][r];
#else
    p = (unsigned char *)(0x8000 + ((MAZE_Y + (ty << 3)) << 5) +
                          (tx << 1));
    for (r = 0; r < 8; r++, p += 32) {
        p[0] = tile_pat[type][r][0];
        p[1] = tile_pat[type][r][1];
    }
#endif
}

static void draw_maze(void)
{
    int tx, ty;
    for (ty = 0; ty < ROWS; ty++)
        for (tx = 0; tx < COLS; tx++)
            draw_tile(tx, ty);
}

/* sprites originais: . transparente, letras = cores.
 * No fantasma, 'R' e a cor do corpo e 'Y' a dos olhos,
 * trocadas na chamada para cada fantasma/estado. CG6: 8x8;
 * GR: miniatura 4x3. */
#ifdef GR_MODE
static const char *spr_hunter[3] = { "RRRR", "YBBY", "GGGG" };
static const char *spr_ghost[3] = { ".RR.", "RYRY", "R.RR" };
static const char *spr_key[3] = { "YY..", ".YY.", "..YY" };
#else
static const char *spr_hunter[8] = {
    "..RRRR..",
    ".RRRRRR.",
    "..YYYY..",
    ".YBYYBY.",
    "..YYYY..",
    ".GGGGGG.",
    "G.GYYG.G",
    ".G....G."
};
static const char *spr_ghost[8] = {
    "..RRRR..",
    ".RRRRRR.",
    "RRYRRYRR",
    "RRRRRRRR",
    "RRRRRRRR",
    "RRRRRRRR",
    "RR.RR.RR",
    "R..RR..R"
};
static const char *spr_key[8] = {
    ".YYY....",
    "Y...Y...",
    "Y.Y.Y...",
    ".YYY....",
    "...YY...",
    "....Y.Y.",
    ".....YY.",
    "....Y.Y."
};
#endif

static int ds_x, ds_y, ds_r, ds_c;
static unsigned char ds_body, ds_eye;
static const char *const *ds_spr;

static void draw_sprite(int x, int y, const char *const *spr,
                        unsigned char body, unsigned char eye)
{
    ds_x = x; ds_y = y; ds_spr = spr;
    ds_body = body; ds_eye = eye;
    for (ds_r = 0; ds_r < SPR_H; ds_r++)
        for (ds_c = 0; ds_c < SPR_W; ds_c++) {
            char ch = ds_spr[ds_r][ds_c];
            unsigned char col;
            if (ch == '.')
                continue;
            col = (ch == 'R') ? ds_body :
                  (ch == 'Y') ? ds_eye :
                  (ch == 'G') ? COL_GREEN : COL_BLUE;
            plot_fast(ds_x + ds_c, ds_y + ds_r, col);
        }
}

static void draw_hunter(int x, int y)
{
    draw_sprite(x, y, spr_hunter, COL_RED, COL_YELLOW);
}

/* corpos: vermelho, verde e amarelo; assustado = verde de
 * olhos vermelhos (todos iguais, como manda o genero) */
static const unsigned char ghost_body[NGHOST] = {
    COL_RED, COL_GREEN, COL_YELLOW
};
static const unsigned char ghost_eye[NGHOST] = {
    COL_YELLOW, COL_YELLOW, COL_RED
};

static void draw_ghost(int i)
{
    if (fright_timer > 0) {
        /* pisca no fim da lanterna */
        if (fright_timer < FPS * 2 && (frame_no & 4))
            draw_sprite(ghosts[i].x, ghosts[i].y, spr_ghost,
                        COL_YELLOW, COL_RED);
        else
            draw_sprite(ghosts[i].x, ghosts[i].y, spr_ghost,
                        COL_GREEN, COL_RED);
    } else
        draw_sprite(ghosts[i].x, ghosts[i].y, spr_ghost,
                    ghost_body[i], ghost_eye[i]);
}

#define BONUS_TX 8
#define BONUS_TY 10

static void draw_bonus(void)
{
    if (bonus_active)
        draw_sprite(BONUS_TX * TILE_W, MAZE_Y + BONUS_TY * TILE_H,
                    spr_key, COL_YELLOW, COL_YELLOW);
}

/* apaga um sprite restaurando fundo e ponto sob ele.
 * O sprite nunca cobre parede: no corredor ele ocupa a casa
 * inteira e so muda de eixo alinhado a grade. */
static void erase_sprite(int x, int y)
{
    int tx, ty;
    rect_fast(x, y, SPR_W, SPR_H, COL_BLUE);
    for (ty = tile_y_of(y); ty <= tile_y_of(y + SPR_H - 1); ty++)
        for (tx = tile_x_of(x); tx <= tile_x_of(x + SPR_W - 1); tx++)
            if (tx >= 0 && tx < COLS && ty >= 0 && ty < ROWS)
                draw_pellet(tx, ty);
    if (bonus_active &&
        x < (BONUS_TX + 1) * TILE_W && x + SPR_W > BONUS_TX * TILE_W &&
        y < MAZE_Y + (BONUS_TY + 1) * TILE_H &&
        y + SPR_H > MAZE_Y + BONUS_TY * TILE_H)
        draw_bonus();
}

static void erase_all(void)
{
    int i;
    erase_sprite(player.x, player.y);
    for (i = 0; i < NGHOST; i++)
        if (ghosts[i].state == 0)
            erase_sprite(ghosts[i].x, ghosts[i].y);
}

static void draw_all(void)
{
    int i;
    draw_bonus();
    draw_hunter(player.x, player.y);
    for (i = 0; i < NGHOST; i++)
        if (ghosts[i].state == 0)
            draw_ghost(i);
}

/* ---------------- HUD ---------------- */

static int hud_score, hud_lives, hud_level, hud_hi, hud_fright;

static void draw_hud(void)
{
    int i;
#ifdef GR_MODE
    /* painel lateral direito (x 64..127) */
    rect_fast(64, 0, 64, SCREEN_H, COL_BLUE);
    rect_fast(64, 0, 2, SCREEN_H, COL_GREEN);
    draw_text(68, 2, "PONTOS", COL_GREEN, 1);
    draw_num(68, 9, score, 5, COL_YELLOW);
    draw_text(68, 16, "FASE", COL_GREEN, 1);
    draw_num(88, 16, level_no, 2, COL_YELLOW);
    draw_text(68, 23, "VIDAS", COL_GREEN, 1);
    for (i = 0; i < lives && i < 4; i++) {
        rect_fast(92 + i * 5, 23, 4, 3, COL_RED);
        rect_fast(92 + i * 5, 26, 4, 2, COL_YELLOW);
    }
    draw_text(68, 32, "RECORDE", COL_GREEN, 1);
    draw_num(68, 39, hi_score, 5, COL_YELLOW);
    draw_text(68, 48, "LANTERNA", COL_GREEN, 1);
#else
    rect_fast(0, 0, 128, HUD_H, COL_BLUE);
    draw_text(2, 2, "PONTOS", COL_GREEN, 1);
    draw_num(28, 2, score, 5, COL_YELLOW);
    draw_text(54, 2, "FASE", COL_GREEN, 1);
    draw_num(72, 2, level_no, 2, COL_YELLOW);
    draw_text(84, 2, "VIDAS", COL_GREEN, 1);
    for (i = 0; i < lives && i < 4; i++) {
        rect_fast(108 + i * 5, 2, 4, 3, COL_RED);
        rect_fast(108 + i * 5, 5, 4, 2, COL_YELLOW);
    }
    draw_text(2, 12, "RECORDE", COL_GREEN, 1);
    draw_num(34, 12, hi_score, 5, COL_YELLOW);
    if (fright_timer > 0)
        draw_text(84, 12, "LANTERNA", COL_RED, 1);
    rect_fast(0, HUD_H - 2, 128, 2, COL_GREEN);
#endif
    hud_score = score;
    hud_lives = lives;
    hud_level = level_no;
    hud_hi = hi_score;
    hud_fright = fright_timer > 0;
}

static void hud_maybe(void)
{
    if (lives != hud_lives || level_no != hud_level ||
        (fright_timer > 0) != hud_fright)
        draw_hud();
    else if (score != hud_score || hi_score != hud_hi) {
        /* caminho quente: so os numeros, sem redesenhar o painel
         * (o recorde acompanha o placar a cada ponto) */
#ifdef GR_MODE
        rect_fast(68, 9, 20, 5, COL_BLUE);
        draw_num(68, 9, score, 5, COL_YELLOW);
        rect_fast(68, 39, 20, 5, COL_BLUE);
        draw_num(68, 39, hi_score, 5, COL_YELLOW);
#else
        rect_fast(28, 2, 20, 5, COL_BLUE);
        draw_num(28, 2, score, 5, COL_YELLOW);
        rect_fast(34, 12, 20, 5, COL_BLUE);
        draw_num(34, 12, hi_score, 5, COL_YELLOW);
#endif
        hud_score = score;
        hud_hi = hi_score;
    }
}

/* barra da lanterna: faixa inferior no CG6, painel no GR */
static int bar_last;

static void draw_bar(void)
{
    int w = 0;
    if (fright_timer > 0) {
        int total = FPS * (level_no >= 5 ? 3 : 9 - level_no);
#ifdef GR_MODE
        w = fright_timer * 56 / total;
        if (w > 56)
            w = 56;
#else
        w = fright_timer * 124 / total;
        if (w > 124)
            w = 124;
#endif
    }
    if (w == bar_last)
        return;
#ifdef GR_MODE
    rect_fast(68, 56, 56, 4, COL_BLUE);
    if (w > 0)
        rect_fast(68, 56, w, 4, COL_YELLOW);
#else
    rect_fast(0, 184, 128, 8, COL_BLUE);
    if (w > 0)
        rect_fast(2, 186, w, 4, COL_YELLOW);
#endif
    bar_last = w;
}

/* ---------------- regras ---------------- */

#define MC_SCOREA  ((volatile unsigned char *)0x0123)
#define MC_SCOREB  ((volatile unsigned char *)0x0124)

static void mirror_score(void)
{
    int a = score / 10, b = hi_score / 10;
    *MC_SCOREA = (unsigned char)(a > 255 ? 255 : a);
    *MC_SCOREB = (unsigned char)(b > 255 ? 255 : b);
}

static void add_score(int pts)
{
    score += pts;
    if (score > hi_score)
        hi_score = score;
    if (score >= next_extra) {
        next_extra += 5000;
        if (lives < 5)
            lives++;
        sfx_start(5);
    }
    mirror_score();
}

static int aligned(struct ent *e)
{
#ifdef GR_MODE
    return (e->x & 3) == 0 && ((e->y - MAZE_Y) % TILE_H) == 0;
#else
    return (e->x & 7) == 0 && ((e->y - MAZE_Y) & 7) == 0;
#endif
}

static void reset_positions(void)
{
    /* cacador na casa P (7,17), fantasmas no centro */
    player.x = 7 * TILE_W;
    player.y = MAZE_Y + 17 * TILE_H;
    player.dir = 1;
    player.state = 0;
    player.timer = 0;
    ghosts[0].x = 7 * TILE_W;
    ghosts[0].y = MAZE_Y + 9 * TILE_H;
    ghosts[0].dir = 1;
    ghosts[1].x = 8 * TILE_W;
    ghosts[1].y = MAZE_Y + 9 * TILE_H;
    ghosts[1].dir = 3;
    ghosts[2].x = 7 * TILE_W;
    ghosts[2].y = MAZE_Y + 10 * TILE_H;
    ghosts[2].dir = 3;
    {
        int i;
        for (i = 0; i < NGHOST; i++) {
            ghosts[i].state = 0;
            ghosts[i].timer = 0;
        }
    }
    fright_timer = 0;
    fright_chain = 0;
    scatter = 1;
    mode_timer = FPS * 4;           /* dispersao inicial curta */
    bar_last = -1;
}

static int player_want;

static void move_player(void)
{
    int tx = tile_x_of(player.x), ty = tile_y_of(player.y);
    if (aligned(&player)) {
        if (can_go(tx, ty, player_want))
            player.dir = player_want;
        if (!can_go(tx, ty, player.dir))
            return;
    }
    player.x += dir_dx[player.dir];
    player.y += dir_dy[player.dir];
}

/* alvo de cada fantasma, em casas */
static int gt_x, gt_y;

static void ghost_target(int i)
{
    int px = tile_x_of(player.x + TILE_W / 2);
    int py = tile_y_of(player.y + TILE_H / 2);
    if (scatter) {
        gt_x = (i == 0) ? 14 : (i == 1) ? 1 : 14;
        gt_y = (i == 0) ? 1 : (i == 1) ? 1 : 18;
        return;
    }
    if (i == 0) {                   /* perseguidor */
        gt_x = px;
        gt_y = py;
    } else if (i == 1) {            /* emboscador */
        gt_x = px + dir_dx[player.dir] * 3;
        gt_y = py + dir_dy[player.dir] * 3;
    } else {                        /* timido */
        int gx = tile_x_of(ghosts[i].x), gy = tile_y_of(ghosts[i].y);
        int d = gx - px, e = gy - py;
        if (d * d + e * e > 36) {
            gt_x = px;
            gt_y = py;
        } else {
            gt_x = 1;
            gt_y = 18;
        }
    }
}

static int step_counter;

static void move_ghost(int i)
{
    struct ent *g = &ghosts[i];
    int tx, ty, d, best_dir, best_dist, opts;
    if (g->state != 0) {            /* comido: espera renascer */
        if (--g->timer <= 0) {
            g->state = 0;
            g->x = 7 * TILE_W;
            g->y = MAZE_Y + 9 * TILE_H;
            g->dir = 1;
        }
        return;
    }
    /* velocidade: assustado anda a 2/3; normal acelera por fase */
    if (fright_timer > 0) {
        if (step_counter % 3 == 2)
            return;
    } else if (level_no == 1) {
        if (step_counter % 6 == 5)
            return;
    } else if (level_no == 2) {
        if (step_counter % 8 == 7)
            return;
    } else if (level_no == 3) {
        if (step_counter % 12 == 11)
            return;
    }
    if (aligned(g)) {
        tx = tile_x_of(g->x);
        ty = tile_y_of(g->y);
        ghost_target(i);
        best_dir = -1;
        best_dist = fright_timer > 0 ? -1 : 30000;
        opts = 0;
        for (d = 0; d < 4; d++) {
            int nx, ny, dist;
            if (d == (g->dir ^ 2))
                continue;           /* nao volta, salvo beco */
            if (!can_go(tx, ty, d))
                continue;
            opts++;
            nx = tx + dir_dx[d] - gt_x;
            ny = ty + dir_dy[d] - gt_y;
            dist = nx * nx + ny * ny;
            if (fright_timer > 0) { /* foge: maior distancia */
                if (dist > best_dist) {
                    best_dist = dist;
                    best_dir = d;
                }
            } else if (dist < best_dist) {
                best_dist = dist;
                best_dir = d;
            }
        }
        if (best_dir < 0) {
            best_dir = g->dir ^ 2;  /* beco sem saida: volta */
        } else if (opts > 1 && (rnd() & 7) == 0) {
            /* um toque de acaso p/ nao ficar previsivel */
            int pick = (int)(rnd() % (unsigned int)opts);
            for (d = 0; d < 4; d++) {
                if (d == (g->dir ^ 2) || !can_go(tx, ty, d))
                    continue;
                if (pick-- == 0) {
                    best_dir = d;
                    break;
                }
            }
        }
        g->dir = best_dir;
        if (!can_go(tx, ty, g->dir))
            return;
    }
    g->x += dir_dx[g->dir];
    g->y += dir_dy[g->dir];
}

static void start_fright(void)
{
    int i, secs = 9 - level_no;
    if (secs < 3)
        secs = 3;
    fright_timer = FPS * secs;
    fright_chain = 0;
    for (i = 0; i < NGHOST; i++)
        if (ghosts[i].state == 0)
            ghosts[i].dir ^= 2;     /* invertem na hora */
    sfx_start(2);
}

/* devolve 1 se o cacador morreu neste passo */
static int collect_and_collide(void)
{
    int tx = tile_x_of(player.x + TILE_W / 2);
    int ty = tile_y_of(player.y + TILE_H / 2);
    int i;
    if (tx >= 0 && tx < COLS && ty >= 0 && ty < ROWS) {
        unsigned char v = pellets[ty * COLS + tx];
        if (v) {
            pellets[ty * COLS + tx] = 0;
            pellets_left--;
            pellets_eaten++;
            if (v == 2) {
                add_score(50);
                start_fright();
            } else {
                add_score(10);
                sfx_start(1);
            }
            if (pellets_eaten == 70 && !bonus_shown) {
                bonus_shown = 1;
                bonus_active = 1;
                bonus_timer = FPS * 10;
            }
        }
        if (bonus_active && tx == BONUS_TX && ty == BONUS_TY) {
            bonus_active = 0;
            add_score(300);
            sfx_start(6);
        }
    }
    for (i = 0; i < NGHOST; i++) {
        int dx, dy;
        if (ghosts[i].state != 0)
            continue;
        dx = ghosts[i].x - player.x;
        dy = ghosts[i].y - player.y;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
#ifdef GR_MODE
        if (dx < 3 && dy < 2) {
#else
        if (dx < 5 && dy < 5) {
#endif
            if (fright_timer > 0) {
                ghosts[i].state = 1;
                ghosts[i].timer = FPS * 3;
                ghosts_eaten++;
                add_score(200 << fright_chain);
                if (fright_chain < 3)
                    fright_chain++;
                sfx_start(3);
                erase_sprite(ghosts[i].x, ghosts[i].y);
            } else
                return 1;
        }
    }
    return 0;
}

static void wait_frames(int n)
{
    while (n-- > 0) {
        frame_wait();
        frame_no++;
        sfx_tick();
    }
}

/* caixa central de aviso ("PREPARE", "FASE 2"...) */
static void banner(const char *s)
{
#ifdef GR_MODE
    rect_fast(4, 26, 56, 13, COL_GREEN);
    rect_fast(6, 28, 52, 9, COL_BLUE);
    draw_text(32 - (int)strlen(s) * 2, 30, s, COL_YELLOW, 1);
#else
    rect_fast(24, 88, 80, 24, COL_GREEN);
    rect_fast(26, 90, 76, 20, COL_BLUE);
    draw_text_c(97, s, COL_YELLOW, 1);
#endif
}

/* uma vida/fase: devolve 1 se limpou o labirinto */
static int play_life(void)
{
    unsigned int last_tick;
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_hud();
    draw_maze();
    bar_last = -1;
    draw_all();
    banner("PREPARE");
    wait_frames(FPS);
    {   /* apaga o banner redesenhando so as casas sob ele */
        int tx, ty;
#ifdef GR_MODE
        for (ty = 8; ty <= 12; ty++)
            for (tx = 1; tx <= 14; tx++)
                draw_tile(tx, ty);
#else
        for (ty = 8; ty <= 10; ty++)
            for (tx = 3; tx <= 12; tx++)
                draw_tile(tx, ty);
#endif
    }
    draw_all();
    player_want = player.dir;
    last_tick = ticks;
    for (;;) {
        int input, steps, s;
        input = read_input();
        if (input & MOVE_UP) player_want = 0;
        else if (input & MOVE_LEFT) player_want = 1;
        else if (input & MOVE_DOWN) player_want = 2;
        else if (input & MOVE_RIGHT) player_want = 3;
        frame_wait();
        frame_no++;
        /* compensacao por ticks: quadro atrasado da 2 passos */
        steps = (int)(ticks - last_tick) / 15;
        if (steps < 1) steps = 1;
        if (steps > 2) steps = 2;
        last_tick = ticks;
        erase_all();
        for (s = 0; s < steps; s++) {
            int i;
#ifdef GR_MODE
            /* casas menores: anda em quadros alternados p/
             * manter o ritmo de travessia do CG6 */
            if (s == 0 && (frame_no & 1) == 0) {
#endif
            step_counter++;
            move_player();
            for (i = 0; i < NGHOST; i++)
                move_ghost(i);
#ifdef GR_MODE
            }
#endif
            if (collect_and_collide()) {
                draw_all();
                return 0;
            }
            if (pellets_left <= 0) {
                draw_all();
                return 1;
            }
        }
        draw_all();
        if (fright_timer > 0)
            fright_timer--;
        if (bonus_active && --bonus_timer <= 0) {
            bonus_active = 0;
            erase_sprite(BONUS_TX * TILE_W, MAZE_Y + BONUS_TY * TILE_H);
            draw_all();
        }
        if (--mode_timer <= 0) {
            int i;
            scatter = !scatter;
            mode_timer = FPS * (scatter ? 5 : 18);
            for (i = 0; i < NGHOST; i++)
                if (ghosts[i].state == 0 && fright_timer <= 0)
                    ghosts[i].dir ^= 2;
        }
        hud_maybe();
        draw_bar();
        sfx_tick();
    }
}

static void play_game(void)
{
    level_no = 1;
    init_pellets();
    for (;;) {
        int cleared;
        reset_positions();
        cleared = play_life();
        if (cleared) {
            level_no++;
            sfx_start(5);
            banner("FASE LIMPA");
            wait_frames(FPS * 2);
            init_pellets();
            continue;
        }
        /* morreu */
        deaths++;
        lives--;
        sfx_start(4);
        banner("PEGARAM VOCE");
        wait_frames(FPS * 2);
        if (lives <= 0)
            return;
    }
}

/* ---------------- titulo e fim de jogo ---------------- */

static int scr_input, scr_prev;

static void draw_title(void)
{
    int i;
#ifdef GR_MODE
    rect_fast(0, 0, 128, SCREEN_H, COL_BLUE);
    draw_text_c(2, "GHOST HUNTER", COL_YELLOW, 2);
    draw_hunter(28, 20);
    for (i = 0; i < NGHOST; i++) {
        ghosts[i].x = 44 + i * 16;
        ghosts[i].y = 20;
        ghosts[i].state = 0;
    }
    fright_timer = 0;
    for (i = 0; i < NGHOST; i++)
        draw_ghost(i);
    draw_text_c(28, "COMA PONTOS FUJA FANTASMAS",
                COL_YELLOW, 1);
    draw_text_c(36, "Q SOBE A DESCE O P LADOS", COL_GREEN, 1);
    rect_fast(0, 44, 128, 2, COL_GREEN);
    draw_text_c(48, "M TECLADO FOGO JOYSTICK", COL_YELLOW, 1);
    if (hi_score > 0) {
        draw_text(34, 56, "RECORDE", COL_GREEN, 1);
        draw_num(66, 56, hi_score, 5, COL_YELLOW);
    }
#else
    rect_fast(0, 0, 128, 192, COL_BLUE);
    rect_fast(0, 0, 128, 44, COL_GREEN);
    rect_fast(2, 2, 124, 40, COL_BLUE);
    draw_text_c(6, "GHOST", COL_YELLOW, 3);
    draw_text_c(24, "HUNTER", COL_RED, 3);
    /* cacador perseguido pelos tres fantasmas */
    draw_hunter(28, 56);
    for (i = 0; i < NGHOST; i++) {
        ghosts[i].x = 48 + i * 16;
        ghosts[i].y = 56;
        ghosts[i].state = 0;
    }
    fright_timer = 0;
    for (i = 0; i < NGHOST; i++)
        draw_ghost(i);
    draw_text_c(76, "COMA OS PONTOS", COL_YELLOW, 1);
    draw_text_c(86, "FUJA DOS FANTASMAS", COL_YELLOW, 1);
    draw_text_c(96, "LANTERNA VIRA A CACA", COL_GREEN, 1);
    draw_text_c(116, "Q SOBE A DESCE", COL_GREEN, 1);
    draw_text_c(126, "O ESQUERDA P DIREITA", COL_GREEN, 1);
    rect_fast(0, 148, 128, 2, COL_GREEN);
    draw_text_c(156, "M TECLADO", COL_YELLOW, 1);
    draw_text_c(166, "FOGO JOYSTICK", COL_YELLOW, 1);
    if (hi_score > 0) {
        draw_text(34, 180, "RECORDE", COL_GREEN, 1);
        draw_num(66, 180, hi_score, 5, COL_YELLOW);
    }
#endif
}

static void title_screen(void)
{
    scr_prev = 0xFFFF;
    draw_title();
    for (;;) {
        scr_input = read_input();
        if ((scr_input & MOVE_FIRE) && !(scr_prev & MOVE_FIRE)) {
            control_joystick_mode = input_fire_joy && !input_fire_key;
            rng_state = (unsigned int)(ticks * 251U + frame_no + 1);
            sound_off();
            return;
        }
        scr_prev = scr_input;
        if ((frame_no & 15) == 0) { /* fantasmas balancando */
            int i;
            for (i = 0; i < NGHOST; i++)
                rect_fast(ghosts[i].x, ghosts[i].y, SPR_W, SPR_H,
                          COL_BLUE);
            for (i = 0; i < NGHOST; i++) {
#ifdef GR_MODE
                ghosts[i].y = 20 + ((frame_no >> 4) & 1);
#else
                ghosts[i].y = 56 + ((frame_no >> 4) & 1);
#endif
                draw_ghost(i);
            }
        }
        frame_wait();
        frame_no++;
    }
}

static void game_over_screen(void)
{
    scr_prev = 0xFFFF;
#ifdef GR_MODE
    rect_fast(24, 12, 80, 42, COL_GREEN);
    rect_fast(26, 14, 76, 38, COL_BLUE);
    draw_text_c(17, "FIM DE JOGO", COL_YELLOW, 1);
    draw_text(34, 26, "PONTOS", COL_GREEN, 1);
    draw_num(62, 26, score, 5, COL_YELLOW);
    draw_text(34, 34, "RECORDE", COL_GREEN, 1);
    draw_num(62, 34, hi_score, 5, COL_YELLOW);
    draw_text_c(44, "FOGO VOLTA", COL_GREEN, 1);
#else
    rect_fast(14, 58, 100, 76, COL_GREEN);
    rect_fast(16, 60, 96, 72, COL_BLUE);
    draw_text_c(68, "FIM DE JOGO", COL_YELLOW, 1);
    draw_text(30, 88, "PONTOS", COL_GREEN, 1);
    draw_num(62, 88, score, 5, COL_YELLOW);
    draw_text(30, 98, "RECORDE", COL_GREEN, 1);
    draw_num(62, 98, hi_score, 5, COL_YELLOW);
    draw_text_c(118, "FOGO VOLTA", COL_GREEN, 1);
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
    rng_state = 0xACE1;
    __asm__("\tdi\n");
    gaming_mode_init();
    z80_outp(0x80, VIDEO_PORT);     /* MC6847, CSS=0 */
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
        deaths = 0;
        ghosts_eaten = 0;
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
