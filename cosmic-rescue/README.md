# Cosmic Rescue MC-1000

Conversão do **"Cosmic Rescue"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"** (segunda sequência).
Recria as regras clássicas do gênero Scramble — nave voando
sobre terreno rolante, tiro para a frente, bomba em arco,
combustível que drena e só reabastece destruindo tanques —
com implementação própria em C (z88dk, alvo `+mc1000`):
**código, desenhos, terreno e sons são originais** — nenhum
código ou gráfico do programa do VZ-200 (nem de nenhum
Scramble) foi copiado ou consultado. A base declarada é o
título do catálogo DSE VZ-200 e as regras genéricas do gênero.

**Versão 1** — reaproveita o motor dos portes anteriores do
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
| Fitas | `cosmic-rescue-mc1000-cg6.wav` (+ `-cg6-basic`) | `cosmic-rescue-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, o HUD vira duas linhas compactas (sem a linha de
mensagens "COMBUSTIVEL BAIXO"/"SEM COMBUSTIVEL!" — o alerta
sonoro e a barra vermelha continuam), o terreno é mais baixo
e as velocidades verticais são reescaladas para a tela curta.
É a versão mais apertada de voar. A **CG6** usa a tela
inteira de 192 linhas, com HUD de três linhas e mensagens,
montanhas mais altas e mais céu para manobrar. Regras,
controles, pontuação, setores e sons são os mesmos nas duas;
muda a resolução e o ajuste fino vertical.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A nave voa para a direita sobre **terreno montanhoso que
  rola sem parar** (perfil gerado por passeio aleatório,
  estrelas ao fundo, desenhos próprios). Encostar no
  terreno, num alvo do solo, num caça ou num foguete
  destrói a nave — 3 iniciais, extra a cada 10000 pontos.
  Ao renascer, alguns segundos de invulnerabilidade
  piscando e o combustível volta a pelo menos 450.
- **Tiro** reto para a frente (até 4 em voo) e **bomba** que
  cai em arco para a frente (até 2), com raio de dano na
  explosão — mire à frente do alvo, porque o terreno anda.
- **Alvos do solo**, que nascem na direita sobre trechos
  aplainados do terreno:
  - **tanque de combustível** (vermelho, com "F"): 50 pontos
    e **+280 de combustível**;
  - **lançador de foguetes**: 100 pontos; lança foguetes que
    sobem perseguindo a nave (50 pontos se abatidos a tiro);
  - **cúpula**: 150 pontos.
- **Caças inimigos** (discos voadores) cruzam o céu em
  zigue-zague: 100 pontos. Eles não atiram nesta versão; o
  perigo é a colisão.
- O **combustível drena o tempo todo** (barra no HUD,
  vermelha e com alerta sonoro abaixo de 180). Zerado, a
  nave perde sustentação e cai — só volta se uma bomba já
  lançada destruir um tanque a tempo.
- Cada **setor** tem 1024 px de voo: ao completar, bônus de
  500 pontos e +200 de combustível. Os setores seguintes
  rolam mais rápido, com montanhas mais altas, caças mais
  frequentes e, do setor 5 em diante, drenagem dobrada.
- HUD: pontos, setor, naves e barra de combustível (na CG6,
  também mensagens). Recorde guardado enquanto estiver ligado.
- Som AY original: motor da nave, tiro, bomba caindo,
  explosão, reabastecimento, alerta de combustível,
  lançamento de foguete e fanfarra de setor/vida extra.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Subir / descer (segurar) | `Q` / `A` (ou `I` sobe) | cima / baixo |
| Esquerda / direita (segurar) | `O` / `P` (ou `Y` / `1`) | esquerda / direita |
| Atirar (segurar) | `M` | botão de fogo |
| Bombardear (segurar) | espaço | botão de fogo (atira e bombardeia juntos) |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

O joystick tem um botão só, então no modo joystick o fogo
**atira e bombardeia ao mesmo tempo** (cada um no seu ritmo);
no teclado são teclas separadas e dá para usar as duas juntas.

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
  é o céu e o HUD, verde é o terreno, amarelo é a nave, as
  estrelas, os tiros e o HUD, vermelho são os tanques, os
  caças, as bombas e os alertas. O CSS=1 (buff, ciano,
  magenta, laranja) não tem esse azul.
- **Rolagem por deslocamento de bytes da VRAM**: a cada passo
  a área de jogo anda 1 byte (4 px) para a esquerda em
  assembly (LDIR linha a linha, HUD parado); o terreno e os
  alvos do solo já desenhados andam junto, e só as 4 colunas
  novas da direita são geradas e desenhadas. Os sprites
  móveis (nave, tiros, bombas, caças, foguetes, explosão)
  são apagados restaurando o fundo (céu/terreno/alvo) e
  redesenhados na posição nova — sem apagar a tela toda.
  Quadro de ~20 fps com física compensada por `dt`.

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

Arquivo principal: **`cosmic-rescue-mc1000-cg6.wav`** (fita
em áudio; o binário tem 15.268 bytes). Para a versão GR, o
mesmo passo a passo com **`cosmic-rescue-mc1000-gr.wav`**
(14.818 bytes).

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
  `cosmic-rescue-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/cosmic.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `cosmic.bin` / `cosmic.cas` / `cosmic.wav` — **CG6**
  principal (modo de jogo/TLOAD, origem `0x0100`, 15.268
  bytes; BSS termina em `0x3CA4`, folga de pilha até
  `0x3FFF` nos 16 KB).
- `cosmic-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (15.021 bytes; BSS termina em `0x3E82`).
- `cosmic-gr.bin` / `cosmic-gr.cas` / `cosmic-gr.wav` — **GR**
  principal (TLOAD, 14.818 bytes; BSS termina em `0x3AE2`).
- `cosmic-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.571 bytes; BSS termina em `0x3CC0`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `cosmic` (CG6) e `cosmic-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o cosmic src/cosmic.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o cosmic-basic src/cosmic.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o cosmic-gr src/cosmic.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o cosmic-gr-basic src/cosmic.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB
  (a maior, CG6 TLOAD, termina o BSS em `0x3CA4`).
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **32/32 verificações na CG6 e 32/32 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado, terreno rolando (distância avançando), alvos
  iniciais no solo, `Q`/`A`/`O`/`P` voando, `M` atirando,
  espaço bombardeando, setor avançando com bônus ao
  completar a distância, tiro destruindo tanque plantado
  (pontua e reabastece +280), tiro abatendo caça plantado,
  bomba em arco destruindo cúpula plantada no solo,
  combustível zerado derrubando a sustentação, descida até
  o terreno destruindo a nave, fogo começando no modo
  joystick com as quatro direções e fogo atirando e
  bombardeando ao mesmo tempo. Os quatro previews
  (`preview-*.png`, `preview-title-*.png`) saíram daí, um
  par por versão de vídeo.
- Voo simulado de 60 s com piloto automático simples nas
  duas versões: setor 2 alcançado naturalmente, 12 alvos
  destruídos na CG6 sem perder nave, sem travar e sem
  violação de direção do AY.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação do voo e da rolagem,
  flicker e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- A rolagem anda em passos de **4 px** (1 byte da VRAM), não
  pixel a pixel: o terreno avança em saltinhos regulares,
  como nos demais portes com esse motor. A nave e os
  projéteis se movem pixel a pixel.
- Os caças **não atiram** nesta versão; o fogo inimigo vem
  dos foguetes dos lançadores. Uma explosão por vez na tela
  (a mais recente substitui a anterior).
- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 10000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade,
  drenagem e frequência de tanques/caças depois do primeiro
  teste real, teto de caverna em setores avançados e tiro
  dos caças se o Marcelo quiser.
