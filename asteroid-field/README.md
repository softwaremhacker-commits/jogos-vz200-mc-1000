# Asteroid Field MC-1000

Conversão do **"Asteroid Field"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero com implementação própria em C (z88dk,
alvo `+mc1000`), com os contornos vetoriais desenhados por
rotinas em assembly Z80: **código, desenhos, formas das
rochas e sons são originais** — nenhum código ou gráfico de
nenhum programa original foi copiado ou consultado. A base
declarada é o título do catálogo DSE VZ-200 e as regras
genéricas do gênero (campo de asteroides: a nave desvia e
destrói as rochas que cruzam a tela).

É um jogo diferente do **"Asteroids"** do mesmo conjunto
(nave que gira com inércia e rochas que se partem): aqui a
nave voa sempre de bico para cima na metade inferior da
tela, atira para cima e atravessa um campo que vem ao
encontro dela.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Asteroids), já funcionais no aparelho: leitura direta da
matriz pelo AY-3-8910, IRQ própria, modo de jogo
inicializado e desenho incremental de contornos (sem apagar
a tela).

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
| Fitas | `asteroid-field-mc1000-cg6.wav` (+ `-cg6-basic`) | `asteroid-field-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, então nave, rochas e velocidades verticais são
achatados pela metade para o desenho ficar proporcional na
tela de verdade, e o HUD vira duas linhas compactas. A
**CG6** usa a tela inteira de 192 linhas, com HUD de três
linhas e rochas maiores. Regras, controles, pontuação e
sons são os mesmos nas duas; muda a resolução e o ajuste
fino.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A nave se move pela **metade inferior** da tela (lados,
  sobe e desce, com um toque de deslizamento ao parar) e
  **atira para cima** — até 4 tiros ao mesmo tempo, segurar
  o fogo repete.
- Os asteroides nascem no **topo** (a maioria) ou nas
  **laterais superiores**, cruzam a tela na diagonal
  girando devagar e saem por baixo. A deriva horizontal dá
  a volta nas laterais. **Sair por baixo não pune**: a rocha
  só não conta para a cota do nível.
- **Tamanho é resistência**: rocha grande aguenta 3 tiros,
  média 2, pequena 1; a cada tiro ela **encolhe** (com um
  empurrão do impacto) e vale pontos — **20** ao encolher
  para média, **30** para pequena, **50** ao destruir a
  pequena (100 no total de uma grande). Quatro formas
  irregulares próprias, com crateras.
- Cada **nível** pede uma cota de rochas destruídas (o
  "FALTAM" do HUD): 10 no nível 1, +2 por nível, até 30.
  Cumprida a cota, o campo limpa e o nível seguinte traz
  nascimentos mais frequentes, deriva mais rápida e mais
  rochas ao mesmo tempo (de 5 no nível 1 até 9 na CG6 e 7
  na GR).
- De tempos em tempos um **cometa vermelho** cruza a parte
  alta da tela; acertar vale **200 pontos**. Ele não atira,
  mas bater nele perde a nave.
- Bater numa rocha ou no cometa perde uma nave — **3
  iniciais, extra a cada 5000 pontos**. A nave renasce
  embaixo, no centro, piscando invulnerável por instantes,
  com as rochas vizinhas removidas para dar folga.
- **Estrelas descem devagar** para dar a sensação de voo
  pelo campo.
- HUD: pontos, nível, naves, "FALTAM" (cota do nível),
  recorde (na GR o recorde aparece na segunda linha quando
  não há mensagem) e mensagens ("NIVEL", "PREPARE-SE",
  "COMETA!", "VIDA EXTRA!", "CAMPO LIMPO!"). Recorde
  guardado enquanto estiver ligado.
- Som AY original: tiro, impacto e destruição de rocha com
  ruído, explosão da nave, zumbido do cometa, fanfarra de
  nível novo e de vida extra.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Mover esquerda/direita (segurar) | `O` / `P` | esquerda / direita |
| Subir / descer (segurar) | `Q` / `A` | cima / baixo |
| Atirar (segurar repete) | `M` ou espaço | botão de fogo |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Se o joystick de tela do MAME4droid não responder mesmo
começando pelo fogo, confira nas configurações da
máquina/DIP switches do MAME a opção **"JOYSTICK A (P1)
keyboard mapping" = On**: sem ela o joystick 1 não entra na
matriz e nenhum código do jogo consegue ligá-la de dentro. O
teclado virtual funciona independentemente.

## Vídeo: modos CG6 e GR do MC6847

- **CG6: 128×192, 4 cores, 2 bits por pixel**, VRAM direta
  em `0x8000` (32 bytes por linha, 6 KB), porta
  `0x80 = 0x98`. **GR (CG2): 128×64, 4 cores, 2 bits por
  pixel**, mesma VRAM e mesmo layout de linha, só 64 linhas
  (2 KB), porta `0x80 = 0x88`. Nas duas, **CSS=0** (verde,
  amarelo, azul, vermelho), escolhido pelo azul de verdade
  para o espaço: azul é o espaço e o HUD, verde são as
  rochas grandes e médias, amarelo é a nave, os tiros, as
  rochas pequenas e o HUD, vermelho é o cometa, a chama, as
  crateras e os alertas. O CSS=1 (buff, ciano, magenta,
  laranja) não tem esse azul.
- **Desenho incremental de contornos**: fundo uma vez por
  partida; cada objeto apaga e redesenha só o próprio
  contorno (linhas de Bresenham em assembly, com recorte na
  área de jogo para não invadir o HUD) quando muda de pixel
  ou de forma. Quem é cruzado pelo apagamento de um vizinho
  (ou por uma estrela) pode ficar com um buraco por alguns
  quadros, até se mover. Quadro alvo de ~20 fps com física
  compensada por `dt`.

## Regra do projeto: modo de jogo do MC-1000

Pedido do Marcelo: **usar o modo de jogo (gaming mode) do
MC-1000 na implementação de jogos**. Como ficou usado aqui:

- A fita principal é compilada com `zcc +mc1000
  -subtype=gaming` (startup=2): carregamento por **TLOAD**,
  origem `0x0100`, entrada em `0x0200`, página de variáveis
  de sistema do modo de jogo em `0x0100`–`0x01FF`.
- Na partida, o jogo **reinicializa essa página** nos
  valores seguros do cabeçalho do crt0: música/shape
  desligados com `0xFF`, ganchos `MC_JOB`/`MC_JOBM` como
  `RET`, `MC_KEY0` sem tecla pendente, placares zerados — e
  **espelha o placar** em `MC_SCOREA` (pontos/10) e
  `MC_SCOREB` (recorde/10).
- Os serviços da **IRQ da ROM** (música, shape, teclado)
  **não são encadeados**: eles mexem no AY-3-8910 e na tela
  no meio do quadro. A IRQ de 368 Hz é própria (só conta
  ticks) e entrada, som e desenho são diretos no hardware.
- A versão BASIC (`LOAD` + `RUN`) é só reserva; roda o mesmo
  código e a mesma inicialização.

## Como carregar no MAME4droid Current (Android)

Arquivo principal: **`asteroid-field-mc1000-cg6.wav`** (fita
em áudio; o binário tem 14.476 bytes). Para a versão GR, o
mesmo passo a passo com **`asteroid-field-mc1000-gr.wav`**
(14.376 bytes).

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
   parada enquanto a máquina escuta — é esperado, não é
   falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):**
  `asteroid-field-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito, rebobine, digite **`LOAD`**, dê Play
  e, no prompt `OK`, digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/field.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `field.bin` / `field.cas` / `field.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 14.476
  bytes; BSS termina em `0x398C`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `field-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (14.229 bytes; BSS termina em `0x3B6A`).
- `field-gr.bin` / `field-gr.cas` / `field-gr.wav` — **GR**
  principal (TLOAD, 14.376 bytes; BSS termina em `0x3928`).
- `field-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.129 bytes; BSS termina em `0x3B06`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `field` (CG6) e `field-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o field src/field.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o field-basic src/field.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o field-gr src/field.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o field-gr-basic src/field.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB
  (a variante mais apertada, CG6 BASIC, termina o BSS em
  `0x3B6A`, com 1.173 bytes de folga de pilha).
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **28/28 verificações na CG6 e 28/28 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras, linhas Y0/Y1/Y4/Y5/Y7,
  variáveis do modo de jogo, vetor IM1 próprio, título
  desenhado, `M` começando no modo teclado com o nível 1 e
  cota 10, `P`/`O` movendo a nave para os lados, `Q` subindo,
  `A` descendo, `M` atirando, nave viva no preview, tiro
  plantado destruindo uma rocha pequena (50 pontos, cota
  baixa), tiro plantado encolhendo uma grande para média
  (20 pontos), batida plantada perdendo uma nave, cota
  zerada plantada avançando para o nível 2 com cota 12,
  rocha saindo por baixo contando como escapada, cometa
  aparecendo pelo temporizador, e fogo começando no modo
  joystick com esquerda e cima movendo e fogo atirando. Os
  quatro previews (`preview-*.png`, `preview-title-*.png`)
  saíram daí, um par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação do movimento, flicker dos
  contornos e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver
  ligado. Placar limitado a 30000 pontos (int de 16 bits);
  vida extra a cada 5000.
- A nave fica na metade inferior da tela por desenho do
  jogo (o campo vem ao encontro dela); rocha que sai por
  baixo não pune, só não conta para a cota — são as regras
  declaradas desta versão.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade da
  nave, frequência de nascimento e deriva das rochas depois
  do primeiro teste real, se o Marcelo quiser.
