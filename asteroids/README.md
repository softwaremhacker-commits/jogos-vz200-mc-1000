# Asteroids MC-1000

Conversão do **"Asteroids"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"** (segunda sequência).
Recria as regras clássicas do gênero com implementação
própria em C (z88dk, alvo `+mc1000`), com os contornos
vetoriais desenhados por rotinas em assembly Z80:
**código, desenhos, formas dos asteroides e sons são
originais** — nenhum código ou gráfico de nenhum programa
original foi copiado ou consultado. A base declarada é o
título do catálogo DSE VZ-200 e as regras genéricas do
gênero (nave que gira e acelera com inércia, asteroides que
se partem, tela que dá a volta, disco voador, hiperespaço).

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander), já
funcionais no aparelho: leitura direta da matriz pelo
AY-3-8910, IRQ própria, modo de jogo inicializado e desenho
incremental de contornos (sem apagar a tela).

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
| Fitas | `asteroids-mc1000-cg6.wav` (+ `-cg6-basic`) | `asteroids-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, então nave, asteroides e velocidades verticais são
achatados pela metade para o desenho ficar proporcional na
tela de verdade, o HUD vira duas linhas compactas e a onda
começa com 3 asteroides grandes (na CG6, 4). A **CG6** usa a
tela inteira de 192 linhas, com HUD de três linhas e
asteroides maiores. Regras, controles, pontuação e sons são
os mesmos nas duas; muda a resolução e o ajuste fino.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A nave **gira em 16 direções**, acelera na direção do bico
  e desliza com **inércia** (atrito leve). Nave, asteroides,
  tiros e disco **dão a volta na tela**: saem de um lado e
  entram pelo outro, inclusive desenhados dos dois lados
  enquanto cruzam a borda.
- **Tiro** em asteroide grande vale **20** e parte em dois
  médios (**50** cada), e cada médio em dois pequenos
  (**100** cada). Os asteroides têm quatro formas
  irregulares próprias, giram devagar e derivam em direções
  e velocidades sorteadas.
- Limpar a **onda** traz a seguinte, com um asteroide grande
  a mais (até 6 na CG6 e 5 na GR) e deriva um pouco mais
  rápida. A onda 1 começa com 4 grandes na CG6 e 3 na GR.
- Bater em asteroide ou no disco, ou levar um tiro do disco,
  perde uma nave — **3 iniciais, extra a cada 10000 pontos**.
  A nave renasce no centro quando o centro está livre,
  piscando invulnerável por instantes.
- O **disco voador** cruza a tela de tempos em tempos,
  balançando e atirando na direção da nave com erro de mira;
  vale **200 pontos**. Se bater num asteroide, os dois se
  destroem (o asteroide se parte, sem pontos).
- **Hiperespaço** teleporta a nave para um ponto aleatório,
  parada e invulnerável por instantes, com recarga de alguns
  segundos — nesta versão **sem o risco de explodir na
  chegada** (simplificação declarada).
- HUD: pontos, onda, naves, contador de asteroides, recorde
  (na GR o recorde aparece na segunda linha quando não há
  mensagem) e mensagens ("ONDA", "PREPARE-SE", "DISCO
  VOADOR!", "VIDA EXTRA!", "HIPERESPACO"). Recorde guardado
  enquanto estiver ligado.
- Som AY original: tiro, impacto e explosão com ruído,
  rugido do propulsor, warble do disco, batida de fundo que
  acelera conforme a onda esvazia, fanfarra de onda nova e
  de vida extra, e o som do hiperespaço.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Girar esquerda/direita (segurar) | `O` / `P` (ou `Y` / `1`) | esquerda / direita |
| Acelerar (segurar) | `Q` (ou `I`) | cima |
| Atirar (segurar repete) | `M` ou espaço | botão de fogo |
| Hiperespaço | `A` | baixo |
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
  vermelho), escolhido pelo azul de verdade para o espaço:
  azul é o espaço e o HUD, verde são os asteroides grandes e
  médios, amarelo é a nave, os tiros, os asteroides pequenos
  e o HUD, vermelho é o disco, a chama e os alertas. O CSS=1
  (buff, ciano, magenta, laranja) não tem esse azul.
- **Desenho incremental de contornos**: fundo e estrelas uma
  vez por partida; cada objeto apaga e redesenha só o
  próprio contorno (linhas de Bresenham em assembly, com
  recorte na área de jogo para não invadir o HUD) quando
  muda de pixel, de ângulo ou de forma. Quem é cruzado pelo
  apagamento de um vizinho pode ficar com um buraco por
  alguns quadros, até se mover; a nave se redesenha de
  tempos em tempos para se reparar. Quadro alvo de ~20 fps
  com física compensada por `dt` — em ondas cheias de
  asteroides pequenos o desenho pesa e o ritmo cai, com a
  física compensando até 3 quadros por vez.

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

Arquivo principal: **`asteroids-mc1000-cg6.wav`** (fita em
áudio; o binário tem 15.279 bytes). Para a versão GR, o
mesmo passo a passo com **`asteroids-mc1000-gr.wav`**
(15.244 bytes).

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
  `asteroids-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/asteroids.c` — código-fonte completo e original (as
  duas versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `asteroids.bin` / `asteroids.cas` / `asteroids.wav` —
  **CG6** principal (modo de jogo/TLOAD, origem `0x0100`,
  15.279 bytes; BSS termina em `0x3CAF`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `asteroids-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (15.032 bytes; BSS termina em `0x3E8D`).
- `asteroids-gr.bin` / `asteroids-gr.cas` /
  `asteroids-gr.wav` — **GR** principal (TLOAD, 15.244
  bytes; BSS termina em `0x3C8C`).
- `asteroids-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.997 bytes; BSS termina em `0x3E6A`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `asteroids` (CG6) e `asteroids-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o asteroids src/asteroids.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o asteroids-basic src/asteroids.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o asteroids-gr src/asteroids.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o asteroids-gr-basic src/asteroids.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB
  (a variante mais apertada, CG6 BASIC, termina o BSS em
  `0x3E8D`, com 371 bytes de folga de pilha).
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **25/25 verificações na CG6 e 25/25 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado com a onda 1, `P`/`O` girando a nave, `Q`
  acelerando, `M` atirando, `A` acionando o hiperespaço,
  tiro plantado partindo um asteroide grande em dois médios
  e pontuando 20, batida plantada perdendo uma nave, onda
  limpa plantada avançando para a onda 2 com mais rochas,
  disco voador aparecendo pelo temporizador, e fogo
  começando no modo joystick com esquerda girando, cima
  acelerando e fogo atirando. Os quatro previews
  (`preview-*.png`, `preview-title-*.png`) saíram daí, um
  par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação da física, flicker dos
  contornos e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver
  ligado. Placar limitado a 30000 pontos (int de 16 bits);
  vida extra a cada 10000.
- A tabela de asteroides comporta 22 ao mesmo tempo; numa
  onda máxima com tudo partido ao mesmo tempo, um filho pode
  deixar de nascer quando a tabela enche.
- O hiperespaço não tem risco de explosão na chegada, e a
  mira do disco é grosseira (por octante, com erro) — são as
  simplificações declaradas desta versão.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de giro, propulsor,
  velocidade das rochas e ritmo do disco depois do primeiro
  teste real, e disco pequeno mais preciso nas ondas altas
  se o Marcelo quiser.
