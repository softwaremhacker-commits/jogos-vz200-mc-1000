# Dawn Patrol MC-1000

Conversão do **"Dawn Patrol"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero de helicóptero de resgate (estilo
Chopper/Choplifter) — voar com inércia, atirar nos prédios
para libertar os reféns, pousar para embarcá-los e levá-los
de volta à base, desviando de tanques e caças e cuidando
do combustível — com implementação própria em C (z88dk,
alvo `+mc1000`): **código, desenhos, cenário e sons são
originais** — nenhum código ou gráfico de nenhum programa
original foi copiado ou consultado. A base declarada é o
título do catálogo DSE VZ-200 e as regras genéricas do
gênero.

Repositório sugerido: **`mc1000-vz200-dawn-patrol`**.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Moon Patrol), já funcionais no aparelho: leitura direta da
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
| Fitas | `dawn-patrol-mc1000-cg6.wav` (+ `-cg6-basic`) | `dawn-patrol-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, o helicóptero, os prédios, os tanques e os reféns
são reescalados para a tela curta e o HUD vira duas linhas
compactas. A **CG6** usa a tela inteira de 192 linhas, com
céu alto para manobrar. Regras, controles, pontuação,
missões e sons são os mesmos nas duas; muda a resolução e o
ajuste fino da física vertical.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- Mundo de **448 pixels com câmera** que segue o
  helicóptero: a **base** (quartel-general e heliporto
  `H`) fica à esquerda e **três prédios**, cada um com
  **4 reféns**, à direita, com colinas, nuvens e o sol
  nascendo ao fundo.
- O helicóptero **voa com inércia**: acelera, freia e
  desce pela gravidade; o rumo (para onde o canhão aponta)
  segue a última direção horizontal. **Pousar rápido
  demais — na vertical ou de lado — é batida.**
- **Atire num prédio** até derrubá-lo (as rachaduras
  mostram o dano): os reféns saem e ficam acenando.
  **Pouse perto deles** e eles correm para embarcar, até
  **6 a bordo**. Volte e **pouse no heliporto da base**
  para entregá-los (**+100 cada**) e **reabastecer**.
  Pousar em cima de um refém mata o refém.
- **Tanques** patrulham o solo e atiram no helicóptero
  (**+50** se destruídos); **caças** cruzam o céu
  (**+100**). Bater no solo, num prédio, num tanque ou num
  caça, ou levar um tiro de tanque, perde um helicóptero
  — e os reféns a bordo morrem com ele. Ao renascer na
  base, o helicóptero pisca invulnerável por um instante.
- **Combustível** drena voando (barra COMB no HUD, com
  aviso quando baixa). Sem combustível o motor apaga e o
  helicóptero desce; pousado longe da base e sem
  combustível, perde-se o helicóptero também.
- Salvar (ou perder) os **12 reféns** fecha a **missão**,
  com bônus maior quanto mais reféns salvos, e começa
  outra mais difícil: mais tanques, patrulha e tiro mais
  rápidos, caças mais frequentes e prédios mais duros.
  3 helicópteros, extra a cada 5000 pontos. Recorde
  guardado enquanto estiver ligado.
- Som AY original: rotor cuja altura segue a subida e a
  descida, zap do tiro, embarque, entrega, fanfarra da
  missão e explosão.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Subir | `Q` (ou `I`) | cima |
| Descer mais rápido | `A` | baixo |
| Esquerda / direita | `O` / `P` (ou `Y` / `1`) | esquerda / direita |
| Atirar (no rumo; com descer, mais inclinado) | `M` ou espaço | botão de fogo (ou `9`) |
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
  vermelho), escolhido pelo azul de verdade para o céu do
  amanhecer: azul é o céu, verde é o solo, as colinas e a
  base, amarelo é o helicóptero, o sol, os reféns e o HUD,
  vermelho são os prédios, os tanques, os caças e os
  alertas. O CSS=1 (buff, ciano, magenta, laranja) não tem
  esse azul.
- **Desenho incremental**: o cenário é desenhado uma vez; a
  câmera rola em passos de 4 px deslocando a VRAM e
  pintando só a faixa nova da borda; cada objeto móvel
  apaga repintando só o fundo sob ele e é redesenhado
  quando muda de pixel; o HUD só redesenha os valores que
  mudaram. Quadro com alvo de ~20 fps e física compensada
  por `dt`.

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

Arquivo principal: **`dawn-patrol-mc1000-cg6.wav`** (fita
em áudio; o binário tem 15.343 bytes). Para a versão GR, o
mesmo passo a passo com **`dawn-patrol-mc1000-gr.wav`**
(15.140 bytes).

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
   **fogo do joystick** (joystick). O helicóptero começa
   pousado no heliporto: suba com `Q` (ou cima).

### Se não carregar

- **Versão alternativa (BASIC):**
  `dawn-patrol-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/dawn.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `dawn.bin` / `dawn.cas` / `dawn.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 15.343 bytes; BSS
  termina em `0x3CEF`, folga de pilha até `0x3FFF` nos 16 KB).
- `dawn-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (15.096 bytes; BSS termina em `0x3ECD`).
- `dawn-gr.bin` / `dawn-gr.cas` / `dawn-gr.wav` — **GR**
  principal (TLOAD, 15.140 bytes; BSS termina em `0x3C24`).
- `dawn-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.893 bytes; BSS termina em `0x3E02`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `dawn` (CG6) e `dawn-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o dawn src/dawn.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o dawn-basic src/dawn.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o dawn-gr src/dawn.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o dawn-gr-basic src/dawn.c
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
  teclado pousado na base com tanque cheio, `Q` decolando,
  `P` voando para a direita com a câmera rolando, `O`
  invertendo o rumo, pouso suave sem bater, tiro
  destruindo tanque plantado (+50), tiro derrubando prédio
  plantado e libertando os reféns, reféns correndo e
  embarcando no pouso perto, entrega na base pontuando
  (+100) e reabastecendo, os 12 salvos avançando a missão,
  queda rápida batendo e renascendo na base, fogo
  começando no modo joystick com cima decolando, direita
  voando e fogo atirando, fim de jogo voltando ao título.
  Os quatro previews (`preview-*.png`,
  `preview-title-*.png`) saíram daí, um par por versão de
  vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação do voo e do pouso,
  flicker e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- Mundo de uma faixa só (448 px, três prédios): sem o
  retorno com prisioneiros inimigos nem fases com outro
  mapa. É a simplificação declarada desta versão.
- O tiro dos tanques é em arco fixo na direção do
  helicóptero, sem mira fina; os caças não atiram, só
  colidem.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino da inércia, da
  tolerância de pouso e do consumo depois do primeiro
  teste real.
