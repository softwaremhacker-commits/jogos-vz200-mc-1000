# Super Snake MC-1000

Conversão do jogo **"Super Snake"** do catálogo Dick Smith
Electronics do **VZ-200** para o **CCE MC-1000**, parte do
conjunto **MC 1000 - VZ200**. Base declarada: o título do
catálogo DSE VZ-200 e as regras genéricas do gênero cobrinha
(snake) — guiar a cobra pela arena, comer para crescer e
pontuar, não bater nas paredes nem no próprio corpo e acelerar
a cada nível. A implementação é original, escrita do zero em C
(z88dk, alvo `+mc1000`): nenhum código, gráfico ou som do
original foi copiado; desenhos e sons são próprios, feitos para
o hardware do MC-1000.

**Versão 1** — reaproveita o motor dos portes Freeway/HERO/River
Raid MC-1000, que já funcionaram no aparelho: leitura direta da
matriz pelo AY, IRQ própria, modo de jogo inicializado e desenho
incremental (sem piscada).

Como manda a regra do conjunto **MC 1000 - VZ200**, o jogo tem
**duas versões de vídeo**, do mesmo fonte (`src/snake.c`; a GR é
compilada com `-DSNAKE_GR`), cada uma com fita gaming (TLOAD),
fita BASIC (`LOAD` + `RUN`) e previews próprios:

| | **GR** (`-gr`) | **CG6** (`-cg6`) |
|---|---|---|
| Modo MC6847 | GR do BASIC = CG2, GM=`010` | CG6, GM=`110` |
| Resolução | **128×64**, 4 cores, 2 bpp | **128×192**, 4 cores, 2 bpp |
| VRAM | **2 KB** em `0x8000` (32 B/linha) | **6 KB** em `0x8000` (32 B/linha) |
| Porta `0x80` | `0x88` | `0x98` |
| Arena | **40×26 células de 3×2 px** (120×52 px) | **30×40 células de 4×4 px** (120×160 px) |
| HUD | uma linha no topo (`PTS/NIV/VID/REC` + selo `GR`), sem rodapé | painel superior + rodapé com recorde e `M PAUSA` |
| Título/fim | layout compacto de 64 px de altura | layout alto de 192 px |

> Nota de geometria: o GR do BASIC do MC-1000 é **128×64** (2 KB);
> 64×64 seria o modo CG1 do MC6847, de 1 KB, que não é o comando
> `GR`. A célula GR de 3×2 px fica quase quadrada na TV (o pixel
> do GR é mais alto que largo); a célula CG6 de 4×4 px aparece
> larga (o pixel do CG6 é o dobro de largo em relação à altura).

**A diferença entre as duas é só de vídeo**: geometria da arena,
escala dos desenhos (corpo/cabeça/comida/bônus em 3×2 px no GR,
4×4 px no CG6) e layout de HUD, título e fim de jogo. Regras,
pontuação, velocidade por nível, som, controles e modo de jogo
são idênticos. Na prática, a arena GR é mais larga e mais baixa
(40 colunas × 26 linhas contra 30 × 40): atravessar na horizontal
leva mais passos e na vertical, menos.

### CG6

![Tela de título CG6](preview-title.png)
![Jogo CG6](preview.png)

### GR

![Tela de título GR](preview-gr-title.png)
![Jogo GR](preview-gr.png)

## Vídeo: modos GR e CG6 do MC6847

- **CG6: 128×192, 4 cores, 2 bits por pixel**, VRAM direta em
  `0x8000` (32 bytes por linha, 6 KB). Porta `0x80 = 0x98`:
  bit7 A/G=1 (gráfico), bit6 A/S=0, bit5 INT/EXT=0, bits4–2
  GM2/GM1/GM0=`110` (CG6), bit1 CSS=0, bit0=0 (acesso da CPU
  à VRAM, como nos portes testados no aparelho).
- **GR: 128×64, 4 cores, 2 bits por pixel**, mesma VRAM em
  `0x8000` (32 bytes por linha, 2 KB — só `0x8000`–`0x87FF` são
  escritos). Porta `0x80 = 0x88`: igual ao CG6, com
  GM2/GM1/GM0=`010` (CG2, o modo do comando `GR` do BASIC).
- **CSS=0** (verde, amarelo, azul, vermelho) nas duas, escolhido
  para a arena: azul é o fundo, verde é a parede e as escamas da
  cobra, amarelo é a cobra e o HUD, vermelho é a comida, os olhos
  e o bônus. O CSS=1 (buff, ciano, magenta, laranja) não tem
  verde nem vermelho de verdade para parede e comida.
- **Desenho incremental** nas duas: a arena é desenhada uma vez;
  a cada passo só a cauda é apagada, a cabeça antiga vira corpo e
  a cabeça nova é desenhada (mais comida/bônus quando mudam e o
  HUD quando o valor muda). Nada de apagar e redesenhar a cena
  a cada quadro, que é o que fazia a tela piscar.

## Regra do projeto: modo de jogo do MC-1000

Pedido do Marcelo: **usar o modo de jogo (gaming mode) do
MC-1000 na implementação de jogos**. Como ficou usado aqui:

- A fita principal é compilada com `zcc +mc1000 -subtype=gaming`
  (startup=2): carregamento por **TLOAD**, origem `0x0100`,
  entrada em `0x0200`, página de variáveis de sistema do modo de
  jogo em `0x0100`–`0x01FF`.
- Na partida, o jogo **reinicializa essa página** nos valores
  seguros do cabeçalho do crt0: música/shape desligados com
  `0xFF`, ganchos `MC_JOB`/`MC_JOBM` como `RET`, `MC_KEY0` sem
  tecla pendente, placares zerados — e **espelha o placar** em
  `MC_SCOREA` (pontos/10) e `MC_SCOREB` (recorde/10).
- Os serviços da **IRQ da ROM** (música, shape, teclado) **não
  são encadeados**: eles mexem no AY-3-8910 e na tela no meio do
  quadro. A IRQ de 368 Hz é própria (só conta ticks) e entrada,
  som e desenho são diretos no hardware.
- A versão BASIC (`LOAD` + `RUN`) é só reserva; roda o mesmo
  código e a mesma inicialização. Isso vale para as duas versões
  de vídeo (GR e CG6).

## O jogo

- A cobra começa com **5 segmentos** no centro da arena,
  andando para a direita, e **não inverte o sentido de uma
  vez** (fila de até 3 curvas, para curvas rápidas em sequência
  não se perderem).
- **Comida** (vermelha, com folhinha verde): **+10 pontos** e
  **+1 segmento**. A cada **5 comidas** sobe o **nível** e a
  cobra acelera (de ~6 passos/s no nível 1 até ~14 passos/s do
  nível 5 em diante).
- **Bônus** (losango vermelho com centro amarelo) aparece a
  cada 5 comidas, vale **50 pontos** e some em cerca de
  **8 segundos** se não for comido.
- Bater na **parede** ou no **próprio corpo** perde uma vida
  (**3 vidas** no início); a cobra renasce no centro com 5
  segmentos, mantendo pontos e nível. Sem vidas, fim de jogo,
  com **recorde** guardado enquanto o programa estiver ligado.
- Som AY original: bip ao comer, arpejo no bônus, fanfarra
  curta ao subir de nível e tom descendente ao morrer.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1** (linha Y1
da matriz: sobe=I, desce=Q, esquerda=Y, direita=1, fogo=9).

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Cima | `Q` (ou `I`) | cima (ou `I`) |
| Baixo | `A` | baixo |
| Esquerda / direita | `O` / `P` (ou `Y`/`1`) | esquerda/direita (ou `Y`/`1`) |
| Pausa / retoma | `M` ou espaço | botão de fogo (ou `9`) |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Não misture os modos no meio do jogo: no modo joystick, a tecla
`Q` é o "baixo"; no modo teclado, `Q` é o "cima".

Se o joystick de tela do MAME4droid não responder mesmo começando
pelo fogo, confira nas configurações da máquina/DIP switches do
MAME a opção **"JOYSTICK A (P1) keyboard mapping" = On**: sem ela
o joystick 1 não entra na matriz e nenhum código do jogo consegue
ligá-la de dentro. O teclado virtual funciona independentemente.

## Como carregar no MAME4droid Current (Android)

Arquivos principais (escolha a versão de vídeo):
**`super-snake-mc1000-cg6.wav`** (CG6 128×192, carregamento de
cerca de **1 min 27 s**) ou **`super-snake-mc1000-gr.wav`**
(GR 128×64, cerca de **1 min 24 s**).

1. Copie o `.wav` escolhido para a pasta **`MAME4droid/roms`**
   do celular (nome exato, sem sufixo `(1)`).
2. Abra o MAME4droid e inicie o **MC-1000 vazio**
   (`[Inicia vazio]`), até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN** juntos) → **File Manager →
   Cassette** → selecione o `.wav` escolhido.
4. **Tape Control → Rewind**.
5. No BASIC, digite **`TLOAD`** e aperte Enter. A tela fica
   parada enquanto a máquina escuta — é esperado, não é falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):** `super-snake-mc1000-cg6-basic.wav`
  ou `super-snake-mc1000-gr-basic.wav`, monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`, digite
  **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play depois do
  `TLOAD`/`LOAD`.

O `.cas` é o mesmo programa para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/snake.c` — código-fonte completo e original, único para
  as duas versões de vídeo (GR com `-DSNAKE_GR`).
- CG6: `snake.bin` / `snake.cas` / `snake.wav` — principal
  (modo de jogo/TLOAD, origem `0x0100`, 8.675 bytes; BSS termina
  em `0x22E3`, folga ampla até `0x3FFF` nos 16 KB);
  `snake-basic.bin` / `.cas` / `.wav` — reserva `LOAD` + `RUN`
  (8.428 bytes; BSS termina em `0x24C1`).
- GR: `snake-gr.bin` / `snake-gr.cas` / `snake-gr.wav` —
  principal (TLOAD, 8.420 bytes; BSS termina em `0x21E4`);
  `snake-gr-basic.bin` / `.cas` / `.wav` — reserva `LOAD` +
  `RUN` (8.173 bytes; BSS termina em `0x23C2`).
- `snake*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes (GR/CG6 ×
  TLOAD/BASIC) com o z88dk local do projeto do Freeway
  (`~/workspace/projects/freeway-mc1000/tools/z88dk`), se
  existir, senão o do PATH. Usa
  `-pragma-define:CRT_ENABLE_STDIO=0` (o jogo não usa stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (CG6 por padrão; GR com binário `*-gr` ou `--gr`).
- `preview.png` / `preview-title.png` — jogo e título CG6
  capturados nesse teste; `preview-gr.png` /
  `preview-gr-title.png` — os mesmos no GR.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake src/snake.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-basic src/snake.c
zcc +mc1000 -subtype=gaming -create-app -m -O3 -DSNAKE_GR -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-gr src/snake.c
zcc +mc1000 -create-app -m -O3 -DSNAKE_GR -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o snake-gr-basic src/snake.c
```

## O que foi testado

- Compilação limpa das quatro variantes (GR/CG6 × TLOAD/BASIC);
  tamanhos e fim do BSS conferidos contra os 16 KB em todas. A
  versão CG6 recompilada do fonte com o GR acrescentado saiu
  **byte a byte idêntica** à anterior (binário, `.cas` e `.wav`,
  SHA-256 conferidos): o CG6 não mudou.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do AY
  simulada impondo a direção do reg7 (começando com a direção
  errada de propósito): **CG6 30/30 e GR 31/31 verificações**
  (a extra do GR confere que nada é escrito além dos 2 KB de
  VRAM, `0x8800` em diante intacto) — vídeo CG6/GR,
  reg7 no título e reescrito nas varreduras, linhas
  Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor IM1 próprio,
  título, `M` começando no modo teclado, inversão recusada,
  `Q`/`O`/`A`/`P` virando a cobra, pausa com `M` congelando e
  retomando, comida plantada pontuando e crescendo, 5ª comida
  subindo o nível e chamando o bônus, bônus valendo 50, parede
  e próprio corpo tirando vida e renascendo, fogo começando no
  modo joystick com sobe/esquerda/desce/direita funcionando.
  Os quatro previews (`preview*.png` e `preview-gr*.png`)
  saíram daí.
- **Não provado pelo smoke test:** carregamento da fita, cores
  exatas, ritmo/velocidade e flicker no aparelho, teclado e
  joystick de tela no MAME4droid de verdade — é o teste do
  Marcelo. Se algo parecer errado, uma foto da tela ajuda a
  diagnosticar.

## Limitações e próximos passos

- Um jogador só, sem labirintos/obstáculos internos nem modo
  "atravessa a parede": a arena é aberta, como no clássico.
- Placar limitado a 30000 pontos (int de 16 bits); a cobra
  cresce até 400 segmentos.
- O WAV usa `--fast` (pensado para emulador); para um MC-1000
  real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade por nível
  depois do primeiro teste real e, se o Marcelo quiser,
  obstáculos internos por nível.
