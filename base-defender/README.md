# Base Defender MC-1000

Conversão do **"Base Defender"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero de defesa de base / defesa antiaérea
(na linha de um Missile Command simplificado: uma bateria
central defende as instalações de bombardeiros, bombas e
mísseis que descem) com implementação própria em C
(z88dk, alvo `+mc1000`): **código, desenhos, cenário e
sons são originais** — nenhum código ou gráfico de nenhum
programa original foi copiado ou consultado. A base
declarada é o título do catálogo DSE VZ-200 e as regras
genéricas do gênero; a mecânica exata do programa
original é obscura e não foi consultada.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Moon Patrol, City Blitz), já funcionais no aparelho:
leitura direta da matriz pelo AY-3-8910, IRQ própria, modo
de jogo inicializado e desenho incremental (sem piscada).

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
| Fitas | `base-defender-mc1000-cg6.wav` (+ `-cg6-basic`) | `base-defender-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, as instalações, os inimigos, a bola de fogo e o
HUD são reescalados para a tela curta (sem a linha do
recorde). A **CG6** usa a tela inteira de 192 linhas, com
céu alto e HUD de três linhas. Regras, controles, pontuação
e sons são os mesmos nas duas; muda a resolução e o ajuste
fino das velocidades de queda.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- Você comanda a **bateria central** que defende **6
  instalações** (prédios de comando, radares e hangares, 3
  de cada lado). Mova a **mira** pelo céu e dispare: o
  míssil voa até o ponto mirado e explode numa **bola de
  fogo que cresce, segura e encolhe**, destruindo o que
  estiver dentro dela. Até **3 mísseis** seus no ar ao
  mesmo tempo — antecipe o ponto de encontro, porque o
  míssil leva um tempo para chegar.
- **Bombardeiros** descem em zigue-zague (+100),
  **bombas** caem mirando uma instalação (+50) e, a partir
  da onda 2, **mísseis inimigos** descem rápido na
  diagonal (+75).
- O que alcança o solo **danifica a instalação próxima**:
  2 impactos destroem uma instalação (ela vira escombros).
  Se cair **na bateria**, ela fica avariada e sem disparar
  por alguns segundos.
- Cada **onda** tem uma cota de inimigos (o HUD mostra
  quantos **RESTAM**). Sobreviver à onda rende **bônus de
  100 por instalação de pé + 25 por ponto de integridade**
  e **repara uma instalação**. Ondas seguintes: mais
  inimigos, mais rápidos e lançados com menos intervalo.
- A cada **5000 pontos**, uma instalação é reparada.
  **Fim de jogo** quando as 6 instalações são destruídas.
  Recorde guardado enquanto estiver ligado.
- Som AY original: lançamento do míssil, explosão, abate,
  impacto na base, reparo e fanfarra da onda defendida.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: cima=I, baixo=Q, esquerda=Y,
direita=1, fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Mira para a esquerda/direita | `O` / `P` | esquerda / direita |
| Mira para cima | `Q` | cima |
| Mira para baixo | `A` | baixo |
| Disparar míssil para a mira | `M` ou espaço | botão de fogo (ou `9`) |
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
  vermelho), escolhido pelo azul de verdade para o céu: azul
  é o céu, verde é o solo e as instalações, amarelo é a
  bateria, a mira e o HUD, vermelho são os inimigos e os
  alertas. O CSS=1 (buff, ciano, magenta, laranja) não tem
  esse azul.
- **Desenho incremental**: céu, estrelas, lua, instalações,
  bateria e solo são desenhados uma vez; mira, mísseis,
  bolas de fogo e inimigos são apagados repintando só o
  fundo procedural sob eles e redesenhados a cada quadro;
  o HUD só redesenha os valores que mudaram. Quadro com
  alvo de ~20 fps e física compensada por `dt`.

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

Arquivo principal: **`base-defender-mc1000-cg6.wav`** (fita
em áudio; o binário tem 15.163 bytes). Para a versão GR, o
mesmo passo a passo com **`base-defender-mc1000-gr.wav`**
(14.854 bytes).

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
  `base-defender-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/base.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `base.bin` / `base.cas` / `base.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 15.163 bytes; BSS
  termina em `0x3C3B`, folga de pilha até `0x3FFF` nos 16 KB).
- `base-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (14.916 bytes; BSS termina em `0x3E19`).
- `base-gr.bin` / `base-gr.cas` / `base-gr.wav` — **GR**
  principal (TLOAD, 14.854 bytes; BSS termina em `0x3B06`).
- `base-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.607 bytes; BSS termina em `0x3CE4`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `base` (CG6) e `base-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o base src/base.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o base-basic src/base.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o base-gr src/base.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o base-gr-basic src/base.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **28/28 verificações na CG6 e 28/28 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado, inimigos surgindo, mira movendo com `O`/`P`/`Q`/`A`,
  míssil explodindo na mira e abatendo bombardeiro plantado
  (+100), bomba plantada danificando instalação (hp 2→1),
  bomba na bateria avariando-a, cota cumprida encerrando a
  onda com bônus e reparo e começando a onda 2, fogo
  começando no modo joystick com direita/cima movendo a
  mira e fogo disparando, base destruída levando ao fim de
  jogo e de volta ao título. Os quatro previews
  (`preview-*.png`, `preview-title-*.png`) saíram daí, um
  par por versão de vídeo.
- Um piloto automático simples no mesmo emulador (mira
  teleportada para o inimigo mais baixo, sem antecipar o
  ponto de encontro) jogou 60 s simulados nas duas versões
  sem travar, chegando à onda 2 nas duas; o ritmo medido
  foi de ~18–20 quadros/s. Ele mira mal de propósito
  (não antecipa), então perder instalações nesse teste não
  mede a dificuldade para um jogador.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação da mira e dos disparos,
  flicker e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- A mecânica é a genérica do gênero declarada acima, não a
  do programa original do VZ-200, que não foi consultado.
- Placar limitado a 30000 pontos (int de 16 bits); reparo
  extra a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade de
  queda, intervalo de lançamento e tamanho da bola de fogo
  depois do primeiro teste real, e inimigos que soltam
  bombas no meio da descida se o Marcelo quiser.
