# Astro Save MC-1000

Conversão do **"Astro Save"**, jogo do catálogo do
**VZ-200**, para o **CCE MC-1000**, parte do conjunto
**"MC 1000 - VZ200"**. Nome de repositório sugerido:
**`mc1000-vz200-astro-save`**.

**Base declarada:** o título do catálogo VZ-200. Como a
mecânica exata do original é obscura, esta versão recria um
**arcade genérico de resgate espacial**: uma nave recolhe
astronautas e cápsulas à deriva desviando de asteroides,
com o combustível caindo sem parar. Implementação própria
em C (z88dk, alvo `+mc1000`): **código, desenhos, cenário
e sons são originais** — nenhum código ou gráfico de nenhum
programa original foi copiado ou consultado.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Moon Patrol, Alien Escape), já funcionais no aparelho:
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
| Fitas | `astro-save-mc1000-cg6.wav` (+ `-cg6-basic`) | `astro-save-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, a nave, os asteroides, as cápsulas e o HUD são
reescalados para a tela curta e o HUD vira duas linhas
compactas (sem a linha do recorde). A **CG6** usa a tela
inteira de 192 linhas, com espaço alto, planeta ao longe e
HUD de três linhas. Regras, controles, pontuação, níveis e
sons são os mesmos nas duas; muda a resolução e o tamanho
dos desenhos.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- A nave **voa livre pela tela** sobre o solo de um
  planeta, com estrelas em parallax, recolhendo quem está
  à deriva: **astronauta** (capacete amarelo, luz piscando
  no peito) vale **+200** e **cápsula** (casco verde, luz
  piscando na ponta) vale **+150**. Os dois derivam
  ondulando devagar em direção à nave.
- Cada **nível pede uma cota de salvamentos** (2 + nível,
  no máximo 8; o HUD avisa "SALVO n/cota +pts" a cada
  recolhimento). Cumprir a cota rende bônus
  (200 + 50 × nível novo), enche **+20 de combustível** e
  deixa o campo mais povoado e rápido: asteroides mais
  velozes e nascimentos mais frequentes.
- **Asteroides grandes e pequenos** derivam de frente
  girando: atirar vale **+100/+50**, bater perde uma nave.
  O tiro **não atinge astronautas nem cápsulas** — passa
  por eles; só a nave recolhe.
- O **combustível cai sem parar** (medidor COMB no HUD,
  vermelho e com alerta sonoro abaixo de 20). Pegar o
  **galão amarelo** enche **+30** e vale +50; com o tanque
  baixo, um galão é garantido no próximo nascimento. Ficar
  **sem combustível perde a nave**.
- 3 naves, extra a cada 5000 pontos. Ao renascer, a nave
  pisca invulnerável por um instante e o tanque volta a
  pelo menos 55. A cota do nível **não** zera ao perder uma
  nave. Recorde guardado enquanto estiver ligado; a tela
  de fim mostra pontos, recorde, nível e total de salvos.
- Som AY original: motor da nave, zap do tiro, coleta,
  fanfarra de resgate/nível, acertos, alerta de combustível
  e explosão.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1**
(linha Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1,
fogo=9). Não misture os dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Subir | `Q` (ou `I`) | cima |
| Descer | `A` | baixo |
| Esquerda / direita | `O` / `P` (ou `Y` / `1`) | esquerda / direita |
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
  vermelho), escolhido pelo azul de verdade para o espaço:
  azul é o espaço, verde é a nave, o resgate, o planeta e o
  solo, amarelo é o HUD, as estrelas e o combustível,
  vermelho são os asteroides e os alertas. O CSS=1 (buff,
  ciano, magenta, laranja) não tem esse azul.
- **Desenho incremental**: espaço, estrelas, planeta e solo
  são desenhados uma vez e rolam em parallax; cada objeto
  móvel apaga repintando só o fundo procedural sob ele e é
  redesenhado quando muda de pixel; o HUD só redesenha os
  valores que mudaram. Quadro com alvo de ~20 fps e física
  compensada por `dt`.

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

Arquivo principal: **`astro-save-mc1000-cg6.wav`** (fita
em áudio; o binário tem 14.533 bytes). Para a versão GR, o
mesmo passo a passo com **`astro-save-mc1000-gr.wav`**
(14.099 bytes).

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
  `astro-save-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/astro.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `astro.bin` / `astro.cas` / `astro.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 14.533 bytes; BSS
  termina em `0x39C5`, folga de pilha até `0x3FFF` nos 16 KB).
- `astro-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (14.286 bytes; BSS termina em `0x3BA3`).
- `astro-gr.bin` / `astro-gr.cas` / `astro-gr.wav` — **GR**
  principal (TLOAD, 14.099 bytes; BSS termina em `0x3813`).
- `astro-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (13.852 bytes; BSS termina em `0x39F1`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `astro` (CG6) e `astro-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o astro src/astro.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o astro-basic src/astro.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o astro-gr src/astro.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o astro-gr-basic src/astro.c
```

## O que foi testado

- Compilação limpa das quatro variantes (CG6/GR × TLOAD/
  BASIC); tamanhos e fim do BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do reg7 (começando com a
  direção errada de propósito), rodado nas duas versões de
  vídeo: **34/34 verificações na CG6 e 34/34 na GR** —
  porta de vídeo de cada modo (`0x98`/`0x88`), reg7 no
  título e reescrito nas varreduras,
  linhas Y0/Y1/Y4/Y5/Y7, variáveis do modo de jogo, vetor
  IM1 próprio, título desenhado, `M` começando no modo
  teclado, combustível caindo,
  `Q`/`A`/`O`/`P` voando nas quatro direções, tiro
  destruindo asteroide grande plantado (+100) e asteroide
  plantado (+50), galão enchendo o tanque (+30), astronauta
  pontuando (+200), cápsula pontuando e contando na cota
  (+150), tiro atravessando a cápsula sem destruí-la, cota
  cumprida avançando o nível com bônus, batida no
  asteroide perdendo nave e renascendo,
  tanque zerado perdendo nave, fogo começando no modo
  joystick com direita/cima/baixo movendo e fogo atirando,
  fim de jogo voltando ao título. Os quatro previews
  (`preview-*.png`, `preview-title-*.png`) saíram daí, um
  par por versão de vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação do voo, flicker e
  teclado/joystick de tela no MAME4droid de verdade — é o
  teste do Marcelo. Se algo parecer errado, uma foto da tela
  ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- A mecânica é um arcade genérico de resgate espacial
  (cota de salvamentos + combustível), não uma reprodução
  fiel do original, cuja mecânica exata é obscura — é a
  simplificação declarada desta versão.
- Placar limitado a 30000 pontos (int de 16 bits); vida
  extra a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino da frequência de
  astronautas/cápsulas, ritmo do combustível e velocidade
  dos asteroides depois do primeiro teste real.
