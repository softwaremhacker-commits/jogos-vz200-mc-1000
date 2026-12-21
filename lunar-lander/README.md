# Lunar Lander MC-1000

Conversão do **"Lunar Lander"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
clássicas do gênero pouso lunar com implementação própria em
C (z88dk, alvo `+mc1000`): **código, desenhos, terreno e sons
são originais** — nenhum código ou gráfico do programa do
VZ-200 foi copiado ou consultado. A base declarada é o título
do catálogo DSE VZ-200 e as regras genéricas do gênero.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid), já funcionais no
aparelho: leitura direta da matriz pelo AY-3-8910, IRQ
própria, modo de jogo inicializado e desenho incremental
(sem piscada).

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
| Fitas | `lunar-lander-mc1000-cg6.wav` (+ `-cg6-basic`) | `lunar-lander-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, o HUD vira duas linhas compactas (sem a linha de
mensagens "SEM COMBUSTIVEL!"/"VENTO EM RAJADAS" — o alerta
sonoro e a barra vermelha continuam), o terreno é mais baixo
e a física é reescalada para a tela curta: gravidade pela
metade, propulsor mais fraco, limite de pouso VV até +8 (na
CG6, +14) e menos combustível por tentativa. A **CG6** usa
a tela inteira de 192 linhas, com HUD de três linhas e
mensagens, terreno mais alto e queda mais longa. Regras,
controles, pontuação, fases e sons são os mesmos nas duas;
muda a resolução e o ajuste fino da física.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A gravidade puxa o módulo lunar para o solo irregular,
  gerado a cada tentativa (perfil por passeio aleatório,
  estrelas e a Terra ao fundo, desenhos próprios).
- **Propulsor principal** freia a queda e pode subir;
  **propulsores laterais** corrigem a deriva. Tudo consome
  **combustível** (barra no HUD, vermelha e com alerta
  sonoro abaixo de 180; zerado, cai sem controle).
- Três **plataformas** por fase, uma em cada terço da tela:
  larga **x2**, média **x3** e estreita **x5**, em alturas
  sorteadas, marcadas em vermelho com o multiplicador no solo.
- **Pouso seguro**: os dois pés na plataforma, velocidade
  vertical **VV até +14** (na versão GR, **+8**) e horizontal
  **VH entre -10 e +10**
  (mostradores no HUD ficam verdes dentro do limite e
  vermelhos fora). Fora da plataforma ou rápido demais é
  **batida** e perde um módulo — 3 iniciais, extra a cada
  5000 pontos.
- Pontos do pouso: **100 × multiplicador** + combustível
  restante/10 + bônus de suavidade.
- Fases seguintes: menos combustível, deriva inicial maior,
  **vento em rajadas a partir da fase 3** (avisado no HUD) e
  gravidade maior nas fases 6 e 10.
- HUD: pontos, fase, módulos, barra de combustível, VV, VH
  e altitude (ALT). Recorde guardado enquanto estiver ligado.
- Som AY original: rugido do propulsor, alerta de
  combustível, fanfarra curta do pouso, explosão e vida extra.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Propulsor principal (segurar) | `Q` (ou `M`/espaço, ou `I`) | cima ou botão de fogo |
| Lateral esquerda (segurar) | `O` (ou `Y`) | esquerda |
| Lateral direita (segurar) | `P` (ou `1`) | direita |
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
  é o céu e o HUD, verde é o solo lunar, amarelo é o módulo,
  as estrelas e o HUD, vermelho são as plataformas, a chama
  e os alertas. O CSS=1 (buff, ciano, magenta, laranja) não
  tem esse azul.
- **Desenho incremental**: céu, estrelas e terreno são
  desenhados uma vez por tentativa; o módulo apaga
  restaurando o fundo salvo sob ele (save-under) e só é
  redesenhado quando muda de pixel ou de chama; o HUD só
  redesenha os valores que mudaram. Quadro de ~20 fps com
  física compensada por `dt`.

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

Arquivo principal: **`lunar-lander-mc1000-cg6.wav`** (fita
em áudio; o binário tem 10.461 bytes). Para a versão GR, o
mesmo passo a passo com **`lunar-lander-mc1000-gr.wav`**
(10.229 bytes).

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
  `lunar-lander-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/lunar.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `lunar.bin` / `lunar.cas` / `lunar.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 10.461 bytes; BSS
  termina em `0x29DD`, folga de pilha até `0x3FFF` nos 16 KB).
- `lunar-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (10.214 bytes; BSS termina em `0x2BBB`).
- `lunar-gr.bin` / `lunar-gr.cas` / `lunar-gr.wav` — **GR**
  principal (TLOAD, 10.229 bytes; BSS termina em `0x28F5`).
- `lunar-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (9.982 bytes; BSS termina em `0x2AD3`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `lunar` (CG6) e `lunar-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o lunar src/lunar.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o lunar-basic src/lunar.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o lunar-gr src/lunar.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o lunar-gr-basic src/lunar.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **24/24 verificações na CG6 e 24/24 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado, plataformas x2/x3/x5 geradas, gravidade acelerando
  a queda, `Q` freando e consumindo combustível, `P`/`O`
  laterais, pouso devagar plantado na plataforma pontuando
  (301 pontos) e avançando para a fase 2, queda rápida
  batendo e perdendo módulo, pouso devagar fora da
  plataforma batendo, fogo começando no modo joystick com
  cima (propulsor) e laterais funcionando. Os quatro
  previews (`preview-*.png`, `preview-title-*.png`) saíram
  daí, um par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação da física, flicker e
  teclado/joystick de tela no MAME4droid de verdade — é o
  teste do Marcelo. Se algo parecer errado, uma foto da tela
  ajuda a diagnosticar.

## Limitações e próximos passos

- O módulo fica **sempre na vertical** (sem rotação): os
  laterais são propulsores de translação, não inclinação.
  É a simplificação declarada desta versão; rotação com
  propulsor inclinado é o passo natural seguinte.
- Um jogador só; recorde só enquanto o programa estiver ligado.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de gravidade,
  combustível e limites de pouso depois do primeiro teste
  real, e rotação do módulo se o Marcelo quiser.
