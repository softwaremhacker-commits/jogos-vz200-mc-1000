# Attack of the Killer Tomatoes MC-1000

Conversão do **"Attack of the Killer Tomatoes"** do catálogo
de software do **Dick Smith Electronics VZ-200** para o
**CCE MC-1000**, parte do conjunto **"MC 1000 - VZ200"**.
A mecânica exata do programa do VZ-200 é obscura para nós;
a base declarada é o título do catálogo e as **regras
genéricas do tema** — tomates gigantes que rolam e avançam
em direção à cidade, jogador que atira para defendê-la em
ondas crescentes — recriadas com **implementação própria**
em C (z88dk, alvo `+mc1000`): **código, desenhos e sons são
originais**, nenhum código ou gráfico do programa do VZ-200
foi copiado ou consultado.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, VZ Invaders), já
funcionais no aparelho: leitura direta da matriz pelo
AY-3-8910, IRQ própria, modo de jogo inicializado e desenho
incremental (sem piscada).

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
| Tomates | 16×14 (gigante) | 14×10 (gigante) |
| Fitas | `killer-tomatoes-mc1000-cg6.wav` (+ `-cg6-basic`) | `killer-tomatoes-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, tomates, jogador e casas são achatados e as
velocidades verticais são reescaladas para a tela curta (o
tomate desce 1 px a cada 4 passos de rolamento, contra
1 px por passo na CG6) — a partida GR é naturalmente mais
apertada, como no VZ-200. A **CG6** usa a tela inteira de
192 linhas, com a descida mais longa. Regras, controles,
pontuação, ondas e sons são os mesmos nas duas; muda a
resolução e o ajuste fino da geometria.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- **Tomates gigantes** rolam de lado a lado (mesmo sentido
  por fileira, rebatendo nas bordas) **descendo em direção
  à cidade** — 4 casas na base da tela. A onda 1 tem
  **5 tomates**; cada onda seguinte tem um a mais, até 8,
  rolando e descendo mais rápido (a partir da onda 4 a
  fileira de cima rola a 2 px por passo, e a partir da
  onda 6 a de baixo também).
- O jogador, com um **pulverizador** na frente da cidade,
  atira para cima — **até 2 tiros por vez**. Cada acerto
  **encolhe** o tomate: gigante (3 tiros, **30 pontos**),
  médio (2 tiros, **50**) e pequeno (1 tiro, **80**); o
  terceiro acerto espatifa o tomate.
- Os tomates **cospem sementes** que caem (até 3 por vez,
  cada vez mais frequentes nas ondas seguintes). Semente
  ou tomate encostando no jogador custa uma vida — 3
  iniciais, extra a cada 5000 pontos. Ao perder uma vida o
  jogo pausa um instante, limpa tiros e sementes e os
  tomates **recuam um pouco** para dar respiro.
- Tomate que **alcança a cidade destroi uma casa** e se
  espatifa nela. **Sem casas, é fim de jogo** — mesmo com
  vidas sobrando. Limpar a onda avança para a seguinte; a
  cada duas ondas limpas, **uma casa é reconstruída**.
- HUD: pontos, onda e vidas; as casas restantes são as que
  estão de pé na base. Recorde guardado enquanto estiver
  ligado.
- Som AY original: tiro do pulverizador, respingo do
  acerto, explosão, bônus, "tum" do rolamento e assobio da
  semente caindo.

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
  azul é o céu, vermelho são os tomates e os telhados,
  verde são os cabinhos, o tanque, o campo e parte do HUD,
  amarelo é o jogador, o tiro, as paredes das casas e o
  HUD. O CSS=1 (buff, ciano, magenta, laranja) não tem esse
  azul.
- **Desenho incremental**: fundo, cidade e HUD são
  desenhados uma vez por onda; os tomates só são
  redesenhados no passo do rolamento (apagando e
  redesenhando todos de uma vez — tiro ou semente dentro da
  área reaparecem no quadro seguinte); jogador, tiros e
  sementes apagam só o próprio retângulo e só quando se
  movem; o HUD só redesenha os valores que mudaram. Quadro
  de ~20 fps com o jogo compensado por `dt`.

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

Arquivo principal: **`killer-tomatoes-mc1000-cg6.wav`** (fita
em áudio; o binário tem 11.417 bytes). Para a versão GR, o
mesmo passo a passo com **`killer-tomatoes-mc1000-gr.wav`**
(11.131 bytes).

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
  `killer-tomatoes-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/tomatoes.c` — código-fonte completo e original (as
  duas versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `tomatoes.bin` / `tomatoes.cas` / `tomatoes.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 11.417
  bytes; BSS termina em `0x2D99`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `tomatoes-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (11.170 bytes; BSS termina em `0x2F77`).
- `tomatoes-gr.bin` / `tomatoes-gr.cas` / `tomatoes-gr.wav`
  — **GR** principal (TLOAD, 11.131 bytes; BSS termina em
  `0x2C7B`).
- `tomatoes-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (10.884 bytes; BSS termina em `0x2E59`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `tomatoes` (CG6) e `tomatoes-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o tomatoes src/tomatoes.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o tomatoes-basic src/tomatoes.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o tomatoes-gr src/tomatoes.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o tomatoes-gr-basic src/tomatoes.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **26/26 verificações na CG6 e 26/26 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado com a onda 1 completa (5 tomates, 4 casas),
  tomates rolando sozinhos, `P`/`O` movendo o jogador, `M`
  atirando, tiro plantado encolhendo tomate gigante e
  pontuando 30, tiro plantado matando tomate pequeno e
  pontuando 80, semente plantada acertando o jogador e
  custando uma vida, matar o último tomate limpando a onda
  e avançando para a onda 2 com 6 tomates, tomate plantado
  na cidade destruindo uma casa, última casa destruída
  acabando o jogo, fogo começando no modo joystick com
  laterais e tiro funcionando. Os quatro previews
  (`preview-*.png`, `preview-title-*.png`) saíram daí, um
  par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo do rolamento, da descida e das
  sementes, flicker e teclado/joystick de tela no
  MAME4droid de verdade — é o teste do Marcelo. Se algo
  parecer errado, uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- Os tomates atravessam uns aos outros ao se cruzarem e as
  sementes caem retas: são as simplificações declaradas
  desta versão. A casa destruída é sempre contada no total
  (as que restam aparecem da esquerda para a direita), sem
  dano parcial por casa.
- Na GR, a tela de 64 linhas deixa a partida apertada de
  propósito: sem encolher os tomates depressa, eles chegam
  à cidade em poucas dezenas de segundos, como no VZ-200.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade do
  rolamento, cadência das sementes e geometria GR depois
  do primeiro teste real.
