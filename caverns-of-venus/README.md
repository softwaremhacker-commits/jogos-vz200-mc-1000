# Caverns of Venus MC-1000

Conversão do **"Caverns of Venus"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero — nave voando por uma caverna de paredes
irregulares que rola sem parar, gravidade e empuxo,
combustível que drena, tesouros para coletar e obstáculos
para desviar ou destruir — com implementação própria em C
(z88dk, alvo `+mc1000`): **código, desenhos, caverna e sons
são originais** — nenhum código ou gráfico do programa do
VZ-200 foi copiado ou consultado. A base declarada é o
título do catálogo DSE VZ-200 e as regras genéricas do
gênero.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Cosmic Rescue), já funcionais no aparelho: leitura direta da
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
| Fitas | `caverns-of-venus-mc1000-cg6.wav` (+ `-cg6-basic`) | `caverns-of-venus-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, o HUD vira duas linhas compactas (sem a linha de
mensagens "COMBUSTIVEL BAIXO"/"SEM COMBUSTIVEL!" — o alerta
sonoro e a barra vermelha continuam), a caverna é mais baixa
e estreita e as velocidades verticais são reescaladas para a
tela curta. É a versão mais apertada de voar. A **CG6** usa a
tela inteira de 192 linhas, com HUD de três linhas e
mensagens e muito mais altura livre entre teto e chão.
Regras, controles, pontuação, níveis e sons são os mesmos
nas duas; muda a resolução e o ajuste fino vertical.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A nave voa para a direita por uma **caverna que rola sem
  parar**, com teto e chão irregulares gerados por passeio
  aleatório (cristais nas paredes, desenhos próprios). A
  **gravidade puxa para baixo o tempo todo**: segurar o
  empuxo faz subir, soltar faz afundar devagar e descer
  acelera a queda. Encostar no teto, no chão, numa rocha ou
  num morcego destrói a nave — 3 iniciais, extra a cada
  10000 pontos. Ao renascer, alguns segundos de
  invulnerabilidade piscando (as paredes continuam fatais) e
  o combustível volta a pelo menos 450.
- **Coletáveis** flutuam no meio da caverna e são pegos
  voando por cima deles:
  - **galão de combustível** (vermelho, com "F"): 50 pontos
    e **+280 de combustível**;
  - **tesouro** (gema amarela): 200 pontos.
- **Obstáculos**: pilares de rocha presos ao chão ou ao teto
  e pedregulhos soltos no meio da caverna, destruíveis a
  tiro (50 pontos); e **morcegos** que cruzam a caverna em
  zigue-zague batendo as asas (100 pontos). Eles não atiram
  nesta versão; o perigo é a colisão. O **tiro** é reto para
  a frente (até 4 em voo) e bate nas paredes.
- O **combustível drena o tempo todo** (barra no HUD,
  vermelha e com alerta sonoro abaixo de 180). Zerado, o
  empuxo acaba e a nave cai — só volta se coletar um galão a
  tempo durante a queda.
- Cada **nível de profundidade** tem 1024 px de voo: ao
  completar, bônus de 500 pontos e +200 de combustível. Os
  níveis seguintes rolam mais rápido, com a caverna mais
  estreita, morcegos mais frequentes e, do nível 5 em
  diante, drenagem dobrada.
- HUD: pontos, nível, naves e barra de combustível (na CG6,
  também mensagens). Recorde guardado enquanto estiver ligado.
- Som AY original: motor da nave, tiro, coleta de tesouro,
  explosão, reabastecimento, alerta de combustível e
  fanfarra de nível/vida extra.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Empuxo para cima (segurar) | `Q` (ou `I`) | cima |
| Descer mais rápido (segurar) | `A` | baixo |
| Esquerda / direita (segurar) | `O` / `P` (ou `Y` / `1`) | esquerda / direita |
| Atirar (segurar) | `M` ou espaço | botão de fogo |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Sem empuxo a nave afunda sozinha pela gravidade: o voo é
dosar o `Q` (ou o cima do joystick) para ficar no meio da
caverna.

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
  vermelho): verde são as paredes da caverna, azul é o
  interior e o HUD, amarelo é a nave, os tesouros, as faces
  das paredes e os tiros, vermelho são os galões, as rochas,
  os morcegos e os alertas. O CSS=1 (buff, ciano, magenta,
  laranja) não tem esse azul.
- **Rolagem por deslocamento de bytes da VRAM**: a cada passo
  a área de jogo anda 1 byte (4 px) para a esquerda em
  assembly (LDIR linha a linha, HUD parado); teto e chão já
  desenhados andam junto, e só as 4 colunas novas da direita
  são geradas e desenhadas. Os sprites móveis (nave, tiros,
  coletáveis, rochas, morcegos, explosão) são apagados
  restaurando o fundo (parede/interior) e redesenhados na
  posição nova — sem apagar a tela toda. Física compensada
  pelo tempo decorrido entre quadros (`dt`), para a
  velocidade não depender do ritmo de desenho.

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

Arquivo principal: **`caverns-of-venus-mc1000-cg6.wav`** (fita
em áudio; o binário tem 15.324 bytes). Para a versão GR, o
mesmo passo a passo com **`caverns-of-venus-mc1000-gr.wav`**
(14.953 bytes).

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
  `caverns-of-venus-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/caverns.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `caverns.bin` / `caverns.cas` / `caverns.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 15.324
  bytes; BSS termina em `0x3CDC`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `caverns-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (15.077 bytes; BSS termina em `0x3EBA`).
- `caverns-gr.bin` / `caverns-gr.cas` / `caverns-gr.wav` —
  **GR** principal (TLOAD, 14.953 bytes; BSS termina em
  `0x3B69`).
- `caverns-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.706 bytes; BSS termina em `0x3D47`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `caverns` (CG6) e `caverns-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o caverns src/caverns.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o caverns-basic src/caverns.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o caverns-gr src/caverns.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o caverns-gr-basic src/caverns.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB
  (a maior, CG6 TLOAD, termina o BSS em `0x3CDC`; a CG6
  BASIC, em `0x3EBA`, ainda deixa cerca de 320 bytes de
  pilha, acima dos ~135 medidos no emulador).
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **37/37 verificações na CG6 e 37/37 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado, caverna rolando (distância avançando), galão e
  tesouro iniciais, teto acima do chão em toda a tela,
  `Q` vencendo a gravidade, `A`/`O`/`P` voando, `M` e
  espaço atirando, nível avançando com bônus ao completar a
  distância, coletar galão plantado (pontua e reabastece
  +280) e tesouro plantado (+200), tiro destruindo
  pedregulho plantado e abatendo morcego plantado,
  combustível zerado derrubando o empuxo (cai mesmo
  segurando `Q`), chão e teto fatais, fogo começando no
  modo joystick com as quatro direções e fogo atirando.
  Os quatro previews (`preview-*.png`,
  `preview-title-*.png`) saíram daí, um par por versão de
  vídeo, e foram conferidos visualmente.
- Voo automático de 20 s com piloto simples (empuxo quando
  abaixo do meio da caverna, atirando sempre) nas duas
  versões, incluído no smoke test: na CG6, 424 px, 750
  pontos, sem perder nave, 2 tesouros, 2 galões, 1
  obstáculo e 2 morcegos destruídos; na GR, 376 px, 800
  pontos, 1 nave perdida, 2 tesouros, 2 galões, 2
  obstáculos e 2 morcegos — sem travar e sem violação de
  direção do AY.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação do voo, da gravidade e da
  rolagem, flicker e teclado/joystick de tela no MAME4droid
  de verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- A rolagem anda em passos de **4 px** (1 byte da VRAM), não
  pixel a pixel: a caverna avança em saltinhos regulares,
  como nos demais portes com esse motor. A nave e os tiros
  se movem pixel a pixel.
- Os morcegos **não atiram** nesta versão; o perigo é a
  colisão com eles, com as rochas e com as paredes. Uma
  explosão por vez na tela (a mais recente substitui a
  anterior).
- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 10000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de gravidade,
  empuxo, drenagem e frequência de galões/tesouros/rochas
  depois do primeiro teste real, e tesouros maiores ou
  cavernas laterais se o Marcelo quiser.
