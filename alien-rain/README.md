# Alien Rain MC-1000

Conversão do **"Alien Rain"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero defesa da base/cidade com implementação
própria em C (z88dk, alvo `+mc1000`): **código, desenhos e
sons são originais** — nenhum código ou gráfico do programa
do VZ-200 foi copiado ou consultado. A base declarada é o
título do catálogo DSE VZ-200 e as regras genéricas do
gênero (discos voadores soltando bombas e alienígenas sobre
a cidade, canhão móvel no solo defendendo os prédios).

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
VZ Invaders), já funcionais no aparelho: leitura direta da
matriz pelo AY-3-8910, IRQ própria, modo de jogo
inicializado e desenho incremental (sem piscada).

## Duas versões de vídeo: CG6 e GR

Como nos demais jogos do conjunto, são **duas versões de
vídeo do mesmo fonte** (`-DGR_MODE` para a GR), cada uma com
fita principal de modo de jogo (TLOAD), fita reserva BASIC
(`LOAD` + `RUN`), `.cas` e preview próprios:

| | **CG6** (principal) | **GR** |
|---|---|---|
| Modo MC6847 | CG6, porta `0x80 = 0x98` | GR = CG2, porta `0x80 = 0x88` |
| Resolução | 128×192, 4 cores | 128×64, 4 cores |
| VRAM usada | 6 KB | 2 KB |
| Cidade | prédios de andares de 7 px | andares de 4 px |
| Fitas | `alien-rain-mc1000-cg6.wav` (+ `-cg6-basic`) | `alien-rain-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, a cidade e os sprites são achatados e as
velocidades verticais são reescaladas para a tela curta —
a queda das bombas é naturalmente mais curta e a defesa,
mais apertada, como no VZ-200. A **CG6** usa a tela inteira
de 192 linhas, com queda longa das bombas e dos
alienígenas. Regras, controles, pontuação, fases e sons
são os mesmos nas duas; muda a resolução e o ajuste fino da
geometria.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- **Discos voadores** cruzam o topo em quatro pistas de
  alturas diferentes, nos dois sentidos, soltando
  **bombas** sobre a cidade e largando **alienígenas de
  paraquedas** — a "chuva" do título. Disco vale **50**
  pontos (**100** na pista mais alta), alienígena **30** e
  interceptar uma bomba no ar, **10**.
- O **canhão** no solo move-se para os lados e atira para
  cima, até **3 tiros em voo**. O tiro passa na frente dos
  prédios: o canhão defende a cidade por diante dela.
- Seis **prédios** de 3 a 5 andares formam a cidade. Bomba
  que acerta um prédio **destrói um andar** dele;
  alienígena que **pousa num prédio destrói dois** (e o que
  pousa na rua foge). Se **todos os prédios caírem**, a
  cidade acabou: fim de jogo, mesmo com canhões de sobra.
- Bomba (ou alienígena) no canhão custa uma vida — 3
  iniciais, extra a cada 5000 pontos. Na explosão o jogo
  pausa um instante, limpa discos, bombas e alienígenas e
  o canhão volta ao centro — a cidade fica como estava.
- Derrubar a **cota da fase** (12 discos/alienígenas na
  fase 1, +2 por fase; o HUD mostra quantos **faltam**)
  limpa a fase: cada prédio **recupera um andar** (até o
  teto original) e a próxima fase vem com mais discos,
  bombas mais frequentes e descidas mais rápidas.
- HUD: pontos, fase, quantos faltam para a cota e vidas.
  Recorde guardado enquanto estiver ligado.
- Som AY original: tiro, acerto, explosão, bônus, alarme
  da descida dos alienígenas e zumbido dos discos.

## Controles

Quem começa o jogo escolhe o modo, porque o **joystick 1
divide a linha Y1 da matriz com o teclado** (esquerda=Y,
direita=1, fogo=9; sobe=I e desce=Q não são usados aqui).
Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Mover (segurar) | `O` esquerda / `P` direita (ou `Y`/`1`) | esquerda / direita |
| Atirar | `M` ou espaço | botão de fogo (ou `9`) |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Se o joystick de tela do MAME4droid não responder mesmo
começando pelo fogo, confira nas configurações da
máquina/DIP switches do MAME a opção **"JOYSTICK A (P1)
keyboard mapping" = On**: sem ela o joystick 1 não entra na
matriz e nenhum código do jogo consegue ligá-la de dentro. O
teclado virtual funciona independentemente.

## Vídeo: modos CG6 e GR do MC6847

- **CG6: 128×192, 4 cores, 2 bits por pixel**, VRAM direta em
  `0x8000` (32 bytes por linha, 6 KB), porta `0x80 = 0x98`.
  **GR (CG2): 128×64, 4 cores, 2 bits por pixel**, mesma
  VRAM e mesmo layout de linha, só 64 linhas (2 KB), porta
  `0x80 = 0x88`. Nas duas, **CSS=0** (verde, amarelo, azul,
  vermelho), escolhido pelo azul de verdade para o fundo:
  azul é o céu, verde são os prédios, os alienígenas e o
  solo, amarelo é o canhão, os tiros, as janelas e o HUD,
  vermelho são os discos, as bombas, os paraquedas e os
  telhados. O CSS=1 (buff, ciano, magenta, laranja) não tem
  esse azul.
- **Desenho incremental**: céu, cidade e HUD são desenhados
  uma vez por fase; canhão, tiros, bombas, discos e
  alienígenas apagam só o próprio retângulo e só quando se
  movem (repondo o prédio atrás, quando é o caso); o HUD só
  redesenha os valores que mudaram. Quadro de ~20 fps com
  o jogo compensado por `dt`.

## Regra do projeto: modo de jogo do MC-1000

Pedido do Marcelo: **usar o modo de jogo (gaming mode) do
MC-1000 na implementação de jogos**. Como ficou usado aqui:

- A fita principal é compilada com `zcc +mc1000
  -subtype=gaming` (startup=2): carregamento por **TLOAD**,
  origem `0x0100`, entrada em `0x0200`, página de variáveis
  de sistema do modo de jogo em `0x0100`–`0x01FF`.
- Na partida, o jogo **reinicializa essa página** nos valores
  seguros do cabeçalho do crt0: música/shape desligados com
  `0xFF`, ganchos `MC_JOB`/`MC_JOBM` como `RET`, `MC_KEY0`
  sem tecla pendente, placares zerados — e **espelha o
  placar** em `MC_SCOREA` (pontos/10) e `MC_SCOREB`
  (recorde/10).
- Os serviços da **IRQ da ROM** (música, shape, teclado)
  **não são encadeados**: eles mexem no AY-3-8910 e na tela
  no meio do quadro. A IRQ de 368 Hz é própria (só conta
  ticks) e entrada, som e desenho são diretos no hardware.
- A versão BASIC (`LOAD` + `RUN`) é só reserva; roda o mesmo
  código e a mesma inicialização.

## Como carregar no MAME4droid Current (Android)

Arquivo principal: **`alien-rain-mc1000-cg6.wav`** (fita
em áudio; o binário tem 13.481 bytes). Para a versão GR, o
mesmo passo a passo com **`alien-rain-mc1000-gr.wav`**
(13.086 bytes).

1. Copie o `.wav` escolhido para a pasta
   **`MAME4droid/roms`** do celular (nome exato, sem sufixo
   `(1)`). O arquivo na pasta não monta a fita sozinho.
2. Abra o MAME4droid e inicie o **MC-1000 vazio**
   (`[Inicia vazio]`), até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN** juntos, com a máquina
   rodando) → **File Manager → Cassette** → selecione
   o `.wav` escolhido.
4. **Tape Control → Rewind**.
5. No BASIC, digite **`TLOAD`** e aperte Enter. A tela fica
   parada enquanto a máquina escuta — é esperado, não é falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):**
  `alien-rain-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/rain.c` — código-fonte completo e original (as
  duas versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `rain.bin` / `rain.cas` / `rain.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 13.481
  bytes; BSS termina em `0x35A9`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `rain-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (13.234 bytes; BSS termina em `0x3787`).
- `rain-gr.bin` / `rain-gr.cas` / `rain-gr.wav`
  — **GR** principal (TLOAD, 13.086 bytes; BSS termina em
  `0x341E`).
- `rain-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (12.839 bytes; BSS termina em `0x35FC`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `rain` (CG6) e `rain-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o rain src/rain.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o rain-basic src/rain.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o rain-gr src/rain.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o rain-gr-basic src/rain.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **27/27 verificações na CG6 e 27/27 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado com a cidade inteira (24 andares), cota de 12 e
  discos em voo, disco cruzando o topo sozinho, `P`/`O`
  movendo o canhão, `M` atirando, tiro plantado derrubando
  disco e pontuando (50 pontos), tiro plantado interceptando
  bomba no ar, tiro plantado derrubando alienígena de
  paraquedas, bomba plantada destruindo um andar de prédio,
  bomba plantada acertando o canhão e custando uma vida,
  fechar a cota limpando a fase, avançando para a fase 2 e
  reparando um andar do prédio danificado, último prédio
  caindo e acabando o jogo, fogo começando no modo
  joystick com laterais e tiro funcionando. Os quatro
  previews (`preview-*.png`, `preview-title-*.png`) saíram
  daí, um par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo dos discos e das bombas, flicker e
  teclado/joystick de tela no MAME4droid de verdade — é o
  teste do Marcelo. Se algo parecer errado, uma foto da tela
  ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- As bombas caem retas, sem mirar no canhão, e os
  alienígenas que pousam na rua fogem sem atacar: são as
  simplificações declaradas desta versão.
- Na GR, a tela de 64 linhas deixa a defesa apertada de
  propósito (queda curta das bombas): sem interceptar,
  a cidade perde andares depressa, como no VZ-200.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de cadência dos
  discos, das bombas e da cota depois do primeiro teste
  real.
