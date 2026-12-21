# VZ Invaders MC-1000

Conversão do **"VZ Invaders"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"** (segunda sequência).
Recria as regras clássicas do gênero invasores espaciais com
implementação própria em C (z88dk, alvo `+mc1000`): **código,
desenhos e sons são originais** — nenhum código ou gráfico do
programa do VZ-200 foi copiado ou consultado. A base declarada
é o título do catálogo DSE VZ-200 e as regras genéricas do
gênero.

**Versão 1.1** — corrige o lançamento das bombas
alienígenas, que nunca acontecia na 1.0: o sccz80
miscompila `2 + (level_no > 2) + (level_no > 4)` (o teto
de bombas simultâneas virava um valor negativo enorme e
`spawn_bomb()` sempre desistia). O teto agora é calculado
com atribuições condicionais separadas, imunes ao defeito,
e o smoke test ganhou um cenário que prova o lançamento
(ver "O que foi testado"). Reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander), já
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
| Formação | 8×5 = 40 alienígenas | 8×4 = 32 alienígenas |
| Fitas | `vz-invaders-mc1000-cg6.wav` (+ `-cg6-basic`) | `vz-invaders-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, a formação é de 8×4 com sprites achatados, os
escudos são mais baixos, a descida da formação é menor
(2 px por virada, contra 6 na CG6) e as velocidades
verticais são reescaladas para a tela curta — a partida GR
é naturalmente mais apertada, como no VZ-200. A **CG6** usa
a tela inteira de 192 linhas, com formação 8×5 e queda das
bombas mais longa. Regras, controles, pontuação, fases e
sons são os mesmos nas duas; muda a resolução e o ajuste
fino da geometria.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A **formação** de alienígenas marcha de lado a lado e
  **desce a cada virada**, com as pernas alternando a cada
  passo e o "tum" da marcha no som. O passo **acelera
  conforme os alienígenas morrem** e a cada fase. Se a
  formação alcançar a linha do canhão, é **fim de jogo**;
  ao passar pelos escudos, apaga-os.
- O **canhão** na base atira **um tiro por vez**. Fileiras
  valem **30** (topo, vermelha), **20** (amarela) e **10**
  (verdes) pontos.
- Os alienígenas soltam **bombas** da fileira mais baixa de
  cada coluna (até 2 por vez no começo, mais nas fases
  seguintes). Ser atingido custa um canhão — 3 iniciais,
  extra a cada 5000 pontos. Na explosão do canhão o jogo
  pausa um instante, limpa tiro e bombas e o canhão volta
  ao centro — a formação fica onde estava.
- Quatro **escudos** de blocos protegem o canhão: tiro e
  bomba **erodem o bloco atingido**, então dá para abrir
  buraco no próprio escudo atirando de baixo dele.
- De tempos em tempos uma **nave misteriosa** cruza o topo
  com zumbido próprio: **50, 100 ou 150 pontos** de bônus.
- Limpar a formação avança a fase: formação começando mais
  baixa, marcha e bombas mais rápidas.
- HUD: pontos, fase e vidas. Recorde guardado enquanto
  estiver ligado.
- Som AY original: tiro, acerto, explosão, bônus, marcha
  alternada e zumbido da nave misteriosa.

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
  azul é o céu, verde são os alienígenas de baixo, os
  escudos e o solo, amarelo é o canhão, o tiro, a segunda
  fileira e o HUD, vermelho são a fileira do topo, as
  bombas e a nave misteriosa. O CSS=1 (buff, ciano, magenta,
  laranja) não tem esse azul.
- **Desenho incremental**: fundo, escudos e HUD são
  desenhados uma vez por fase; a formação só é redesenhada
  no passo da marcha (apagando a caixa dela de uma vez —
  tiro ou bomba dentro da caixa reaparecem no quadro
  seguinte); canhão, tiro, bombas e nave misteriosa apagam
  só o próprio retângulo e só quando se movem; o HUD só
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

Arquivo principal: **`vz-invaders-mc1000-cg6.wav`** (fita
em áudio; o binário tem 10.835 bytes). Para a versão GR, o
mesmo passo a passo com **`vz-invaders-mc1000-gr.wav`**
(10.469 bytes).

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
  `vz-invaders-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/invaders.c` — código-fonte completo e original (as
  duas versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `invaders.bin` / `invaders.cas` / `invaders.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 10.835
  bytes; BSS termina em `0x2B53`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `invaders-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (10.588 bytes; BSS termina em `0x2D31`).
- `invaders-gr.bin` / `invaders-gr.cas` / `invaders-gr.wav`
  — **GR** principal (TLOAD, 10.469 bytes; BSS termina em
  `0x29E5`).
- `invaders-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (10.222 bytes; BSS termina em `0x2BC3`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `invaders` (CG6) e `invaders-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o invaders src/invaders.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o invaders-basic src/invaders.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o invaders-gr src/invaders.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o invaders-gr-basic src/invaders.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **29/29 verificações na CG6 e 29/29 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado com a formação completa (40/32 alienígenas),
  formação marchando sozinha, `P`/`O` movendo o canhão, `M`
  atirando, tiro plantado matando alienígena e pontuando
  (30 pontos na fileira do topo), tiro plantado erodindo
  bloco do escudo, bomba plantada acertando o canhão e
  custando uma vida, matar o último alienígena limpando a
  fase e avançando para a fase 2 com a formação cheia,
  formação plantada junto à base descendo, alcançando a
  linha do canhão e acabando o jogo, fogo começando no modo
  joystick com laterais e tiro funcionando, e **bombas
  lançadas de verdade** (spawn natural, sem plantar): 6
  bombas em 15 s na CG6 e 7 na GR na fase 1, nunca mais de
  2 simultâneas; com 2 ativas fixadas no alto a fase 1 não
  lança outra (teto=2) e com `level_no=5` lança as demais
  até 4 simultâneas (teto=4) — regressão do miscompile
  corrigido na 1.1, em que o binário da 1.0 lançava 0
  bombas em 15 s. Os quatro
  previews (`preview-*.png`, `preview-title-*.png`) saíram
  daí, um par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo da marcha e das bombas, flicker e
  teclado/joystick de tela no MAME4droid de verdade — é o
  teste do Marcelo. Se algo parecer errado, uma foto da tela
  ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- As bombas caem retas (com zigue-zague só no desenho) e
  não há tiro que persegue o canhão nem bombas que se
  dividem: são as simplificações declaradas desta versão.
- Na GR, a tela de 64 linhas deixa a partida apertada de
  propósito (formação 8×4, descida de 2 px): sem matar a
  fileira de baixo, a formação alcança os escudos em poucas
  viradas, como no VZ-200.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade da
  marcha, cadência das bombas e geometria GR depois do
  primeiro teste real.
