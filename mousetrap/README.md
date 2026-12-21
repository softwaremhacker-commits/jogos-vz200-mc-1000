# Mousetrap MC-1000

Conversão do **"Mousetrap"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero labirinto — rato coletando queijo e
fugindo dos gatos, com portas que mudam o labirinto — com
implementação própria em C (z88dk, alvo `+mc1000`):
**código, labirinto, desenhos e sons são originais** —
nenhum código ou gráfico de nenhum programa original foi
copiado ou consultado. A base declarada é o título do
catálogo DSE VZ-200 e as regras genéricas do gênero.
Repositório sugerido: `mc1000-vz200-mousetrap`.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Ghost Hunter, Moon Patrol), já funcionais no aparelho:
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
| Labirinto | casas de 8×14 px | casas de 8×4 px |
| Fitas | `mousetrap-mc1000-cg6.wav` (+ `-cg6-basic`) | `mousetrap-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela e o HUD vira uma linha compacta com a barra das
portas embaixo. A **CG6** usa a tela inteira de 192 linhas,
com HUD de duas linhas (recorde, mensagens e barra das
portas). Labirinto (16×12 casas), regras, controles,
pontuação e sons são os mesmos nas duas; muda a resolução.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- O rato come os **87 queijos** (10 pontos) e os **4 queijos
  grandes** dos cantos (50) do labirinto de 16×12 casas.
  Limpar tudo avança de fase, com bônus de 250 + 50 por fase,
  gatos mais rápidos, queijo grande mais curto e portas
  virando mais seguido. O rato anda sem parar na direção
  escolhida; a direção nova entra na próxima casa, e virar
  para trás é imediato, no meio da casa.
- **3 gatos** perseguem com personalidades: o **perseguidor**
  mira direto no rato, o **emboscador** mira 3 casas à frente
  dele e o **tímido** persegue de longe e foge para o canto
  quando chega perto. Períodos de **dispersão** (4 s para os
  cantos, a cada 14 s de caça) e um toque de acaso nas
  encruzilhadas evitam que fiquem previsíveis. A caça usa
  busca em largura no labirinto, já contando as portas
  fechadas como parede. Os gatos saem do centro um de cada
  vez.
- As **3 portas** do labirinto (grades vermelhas quando
  fechadas) **abrem e fecham juntas** de tempos em tempos —
  a cada ~10 s na fase 1, menos nas seguintes — mudando as
  rotas do rato e dos gatos. A **barra no HUD** enche até a
  próxima virada (amarela = abertas, vermelha = fechadas).
  O **fogo vira as portas na hora**, com recarga de 2 s, para
  fechar a porta na cara de um gato ou abrir uma fuga. Porta
  ocupada adia a virada até liberar. Com as portas fechadas,
  todo o queijo continua alcançável por outro caminho —
  elas mudam a rota, não trancam o jogo (conferido no smoke
  test por busca em largura, com portas abertas e fechadas).
- **Queijo grande** inverte a caça por ~6 s na fase 1 (menos
  nas seguintes, mínimo 3 s): os gatos fogem, mudam de cor
  (piscam no fim do efeito) e podem ser comidos, valendo
  **200/400/800** em cadeia no mesmo queijo grande. Gato
  comido renasce no centro após alguns segundos.
- Tocar num gato fora do queijo grande **perde uma vida**; o
  queijo já comido fica. São **3 vidas**, com **vida extra a
  cada 5000 pontos**. Recorde guardado enquanto estiver
  ligado.
- Som AY original: bip alternado ao comer queijo, subida do
  queijo grande, varredura ao comer gato, baque das portas,
  descida da morte e fanfarra de fase/vida extra.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Andar | `Q` sobe, `A` desce, `O` esquerda, `P` direita | direções |
| Virar as portas | `M` ou espaço | botão de fogo (ou `9`) |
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
  vermelho): azul é o fundo do labirinto, verde são as
  paredes, amarelo são o queijo, o rato e o HUD, vermelho
  são os gatos e as portas fechadas. O CSS=1 (buff, ciano,
  magenta, laranja) não tem esse azul escuro de fundo nem o
  verde das paredes.
- **Desenho incremental**: o labirinto é desenhado uma vez;
  a cada quadro só as casas sob o rato e os gatos são
  repintadas e os bichos redesenhados, e o HUD só redesenha
  os valores que mudaram. A lógica roda a 20 passos/s
  compensada por `dt` (o desenho mediu ~16 quadros/s na CG6
  no emulador Z80 do smoke test).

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

Arquivo principal: **`mousetrap-mc1000-cg6.wav`** (fita em
áudio; o binário tem 15.333 bytes). Para a versão GR, o
mesmo passo a passo com **`mousetrap-mc1000-gr.wav`**
(14.384 bytes).

1. Copie o `.wav` escolhido para a pasta
   **`MAME4droid/roms`** do celular (nome exato, sem sufixo
   `(1)`). O arquivo na pasta não monta a fita sozinho.
2. Abra o MAME4droid e inicie o **MC-1000 vazio**
   (`[Inicia vazio]`), até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN** juntos, com a máquina
   rodando) → **File Manager → Cassette** → selecione o
   `.wav` escolhido.
4. **Tape Control → Rewind**.
5. No BASIC, digite **`TLOAD`** e aperte Enter. A tela fica
   parada enquanto a máquina escuta — é esperado, não é
   falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):**
  `mousetrap-mc1000-cg6-basic.wav` (ou `-gr-basic`), monte do
  mesmo jeito, rebobine, digite **`LOAD`**, dê Play e, no
  prompt `OK`, digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/mouse.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `mouse.bin` / `mouse.cas` / `mouse.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 15.333 bytes; BSS
  termina em `0x3CE5`, folga de pilha até `0x3FFF` nos 16 KB).
- `mouse-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (15.086 bytes; BSS termina em `0x3EC3`).
- `mouse-gr.bin` / `mouse-gr.cas` / `mouse-gr.wav` — **GR**
  principal (TLOAD, 14.384 bytes; BSS termina em `0x3930`).
- `mouse-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.137 bytes; BSS termina em `0x3B0E`).
- `*.map` — símbolos dos builds (o smoke test lê as variáveis
  por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `mouse` (CG6) e `mouse-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o mouse src/mouse.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o mouse-basic src/mouse.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o mouse-gr src/mouse.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o mouse-gr-basic src/mouse.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **37/37 verificações na CG6 e 37/37 na GR** —
  labirinto lido do fonte com todo o queijo alcançável com
  as portas abertas e fechadas (busca em largura), 91
  queijos, porta de vídeo de cada modo (`0x98`/`0x88`), reg7
  no título e reescrito nas varreduras, linhas
  Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor IM1
  próprio, título desenhado, `M` começando no modo teclado,
  rato andando e comendo queijo, `Q`/`A`/`O`/`P` mudando a
  direção, fogo fechando e reabrindo as portas, portas
  virando sozinhas no timer, queijo grande assustando os
  gatos e gato plantado sendo comido (+200), limpar a fase
  avançando e repondo o labirinto, gato no rato perdendo
  vida, fogo começando no modo joystick com as quatro
  direções andando e o fogo virando as portas, fim de jogo
  voltando ao título. Os quatro previews (`preview-*.png`,
  `preview-title-*.png`) saíram daí, um par por versão de
  vídeo.
- Partidas de 60 s simulados com direções aleatórias nas
  duas versões, sem travar: os gatos caçaram e pegaram o
  rato (3 mortes e fim de jogo nas duas), com 36–46 queijos
  comidos e as portas virando no caminho.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação da caça, flicker e
  teclado/joystick de tela no MAME4droid de verdade — é o
  teste do Marcelo. Se algo parecer errado, uma foto da tela
  ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver
  ligado.
- Um labirinto só, repetido nas fases seguintes com gatos
  mais rápidos (a partir da fase 3 na mesma velocidade do
  rato, da fase 6 mais rápidos que ele), queijo grande mais
  curto e portas mais frequentes. Sem item bônus no centro
  nem segundo labirinto: é a simplificação declarada desta
  versão.
- As portas viram todas juntas (não uma de cada vez) e o
  fogo tem recarga de 2 s; porta ocupada adia a virada.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade dos
  gatos, período das portas e duração do queijo grande
  depois do primeiro teste real, e um segundo labirinto se
  o Marcelo quiser.
