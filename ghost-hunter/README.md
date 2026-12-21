# Ghost Hunter MC-1000

Conversão para o **CCE MC-1000** do jogo **"Ghost Hunter"** do
catálogo da **Dick Smith Electronics para o VZ-200**, como parte
do conjunto **"MC 1000 - VZ200"**. Repositório sugerido:
`mc1000-vz200-ghost-hunter`.

**Base e originalidade:** a base declarada é o título do
catálogo DSE VZ-200 e as regras genéricas do gênero labirinto
com fantasmas (percorrer o labirinto comendo pontos, fugir dos
fantasmas que perseguem o jogador, inverter a caça por alguns
segundos com um item nos cantos e limpar o labirinto para
avançar de fase). A implementação é **original, escrita do zero
em C** (z88dk, alvo `+mc1000`): código, labirinto, desenhos,
fonte e sons são próprios. Nenhum código ou gráfico do jogo
original do VZ-200 — nem de Pac-Man — foi copiado.

## Duas versões de vídeo: GR e CG6

O mesmo código-fonte gera duas versões, uma para cada modo
gráfico colorido do MC6847 no MC-1000:

| | **GR** | **CG6** |
|---|---|---|
| Resolução | 128×64, 4 cores | 128×192, 4 cores |
| VRAM | 2 KiB (32 bytes/linha × 64) | 6 KiB (32 bytes/linha × 192) |
| Porta `0x80` | `0x88` | `0x98` |
| Labirinto | casas de 4×3 px, metade esquerda da tela | casas de 8×8 px, tela quase toda |
| HUD | painel lateral direito (pontos, fase, vidas, recorde, barra da lanterna) | painel superior + barra da lanterna embaixo |
| Sprites | miniatura 4×3 | 8×8, com chapéu, olhos e casaco |
| Fita principal | `ghost-hunter-mc1000-gr.wav` | `ghost-hunter-mc1000.wav` |

As regras, o labirinto (16×20 casas), os fantasmas e os
controles são idênticos nas duas; muda só a apresentação. No
GR os pixels são esticados na vertical pela TV (o modo ocupa a
tela toda), então o jogo aparece mais "alto" do que no preview
PNG, que é fiel aos pixels 128×64. Nota: 64×64 em 4 cores
seria o modo CG1 de 1 KiB do MC6847, não o GR do MC-1000 — o
GR da máquina é 128×64 com 2 KiB de VRAM, e é esse que a
versão GR usa.

Nas duas versões a paleta é a CSS=0 (verde, amarelo, azul,
vermelho), escolhida para a cena: azul é o fundo do labirinto,
verde são as paredes, amarelo são os pontos, as lanternas e o
HUD, vermelho é o fantasma chefe e o chapéu do caçador. A
CSS=1 (buff, ciano, magenta, laranja) não tem o azul escuro de
fundo nem o verde das paredes.

## O jogo

- Labirinto original de **16×20 casas** com **152 pontos**
  (10 pontos cada) e **4 lanternas** nos cantos (50 cada).
- **3 fantasmas** perseguem o caçador, cada um com uma
  personalidade: o **perseguidor** mira direto no caçador, o
  **emboscador** mira 3 casas à frente dele e o **timido**
  persegue de longe e foge para o canto quando chega perto.
  Períodos curtos de **dispersão** (cada um para o seu canto)
  alternam com a caça, e um toque de acaso nas encruzilhadas
  evita que fiquem previsíveis.
- Comer uma **lanterna** inverte a caça por alguns segundos
  (8 s na fase 1, menos nas seguintes, mínimo 3 s): os
  fantasmas fogem, mudam de cor e podem ser comidos, valendo
  **200/400/800/1600** em cadeia na mesma lanterna. Fantasma
  comido some e renasce no centro após 3 s. A barra amarela
  mostra o tempo restante da lanterna.
- A **chave bônus** (300 pontos) aparece no centro do
  labirinto depois de 70 pontos comidos na fase e some em
  10 s se não for pega.
- Tocar num fantasma sem lanterna acesa **perde uma vida**; os
  pontos já comidos ficam. São **3 vidas**, com **vida extra
  aos 5000 pontos**. Recorde guardado enquanto o programa
  estiver ligado.
- Limpar todos os pontos e lanternas **avança de fase**:
  fantasmas mais rápidos e lanterna mais curta.
- Som AY-3-8910 original: bip alternado ao comer ponto,
  subida da lanterna, varredura ao comer fantasma, descida da
  morte, fanfarra de fase/vida extra e bip da chave.

## Modo de jogo (gaming mode) do MC-1000

Como nos outros jogos do conjunto, a fita principal de cada
versão é compilada com `zcc +mc1000 -subtype=gaming`
(carregamento por **TLOAD**, origem `0x0100`, entrada
`0x0200`). Na partida o jogo reinicializa a página de
variáveis do modo de jogo (`0x0100`–`0x01FF`) nos valores
seguros (música/shape desligados com `0xFF`, ganchos
`MC_JOB`/`MC_JOBM` como `RET`, sem tecla pendente) e espelha o
placar em `MC_SCOREA`/`MC_SCOREB` (pontos/10 e recorde/10).
Os serviços da IRQ da ROM não são encadeados; a IRQ de 368 Hz
é própria (só conta ticks), com compensação de movimento por
ticks, e entrada, som e desenho são diretos no hardware:
matriz de teclado lida pelo AY-3-8910 com o registrador 7
reescrito a cada varredura, e desenho incremental (o
labirinto é desenhado uma vez por fase; por quadro só os
sprites são apagados e redesenhados, e o HUD só muda quando
os números mudam).

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1** (linha
Y1 da matriz: sobe=I, desce=Q, esquerda=Y, direita=1, fogo=9).
Não misture os modos no meio do jogo.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Cima | `Q` | cima |
| Baixo | `A` | baixo |
| Esquerda / direita | `O` / `P` | esquerda/direita |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

A direção pode ser pedida antes da esquina: o caçador vira na
primeira casa em que a virada é possível. Se o joystick de
tela do MAME4droid não responder mesmo começando pelo fogo,
confira nas configurações da máquina/DIP switches do MAME a
opção **"JOYSTICK A (P1) keyboard mapping" = On**: sem ela o
joystick 1 não entra na matriz e nenhum código do jogo
consegue ligá-la de dentro. O teclado virtual funciona
independentemente.

## Como carregar no MAME4droid Current (Android)

Arquivos principais: **`ghost-hunter-mc1000.wav`** (CG6,
cerca de **1 min 57 s** de fita) e
**`ghost-hunter-mc1000-gr.wav`** (GR, cerca de **1 min 53 s**).

1. Copie o `.wav` escolhido para a pasta **`MAME4droid/roms`**
   do celular (nome exato, sem sufixo `(1)`).
2. Abra o MAME4droid e inicie o **MC-1000 vazio**
   (`[Inicia vazio]`), até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN** juntos) → **File Manager →
   Cassette** → selecione o `.wav`.
4. **Tape Control → Rewind**.
5. No BASIC, digite **`TLOAD`** e aperte Enter. A tela fica
   parada enquanto a máquina escuta — é esperado, não é falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):** `ghost-hunter-mc1000-basic.wav`
  (CG6) ou `ghost-hunter-mc1000-gr-basic.wav` (GR), monte do
  mesmo jeito, rebobine, digite **`LOAD`**, dê Play e, no
  prompt `OK`, digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play depois
  do `TLOAD`/`LOAD`. O arquivo estar na pasta não monta a
  fita: é preciso selecionar no File Manager.

Os `.cas` são o mesmo programa para outros emuladores; no
MAME, `.wav`.

## Arquivos

- `src/ghost.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; GR com `-DGR_MODE`).
- `ghost.bin` / `.cas` / `.wav` — CG6, modo de jogo/TLOAD
  (12.112 bytes; BSS termina por volta de `0x3040`, folga de
  pilha até `0x3FFF` nos 16 KB).
- `ghost-basic.bin` / `.cas` / `.wav` — CG6, reserva
  `LOAD` + `RUN` (11.865 bytes).
- `ghost-gr.bin` / `.cas` / `.wav` — GR, modo de jogo/TLOAD
  (11.669 bytes; BSS por volta de `0x2E90`).
- `ghost-gr-basic.bin` / `.cas` / `.wav` — GR, reserva
  `LOAD` + `RUN` (11.422 bytes).
- `ghost.map`, `ghost-basic.map`, `ghost-gr.map`,
  `ghost-gr-basic.map` — símbolos dos builds (o smoke test lê
  as variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o `zcc` do
  PATH. Usa `-pragma-define:CRT_ENABLE_STDIO=0` (o jogo não
  usa stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico,
  para as duas versões.
- `preview.png` / `preview-title.png` — telas CG6 do jogo e
  do título capturadas nesse teste.
- `preview-gr.png` / `preview-gr-title.png` — idem, versão GR
  (128×64 ampliado 4×, sem o esticamento vertical da TV).

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost src/ghost.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-basic src/ghost.c
zcc +mc1000 -subtype=gaming -create-app -m -O3 -DGR_MODE -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-gr src/ghost.c
zcc +mc1000 -create-app -m -O3 -DGR_MODE -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o ghost-gr-basic src/ghost.c
```

## O que foi testado

- Compilação limpa das quatro variantes; tamanhos e fim do
  BSS conferidos contra os 16 KB.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do
  AY simulada impondo a direção do registrador 7 (começando
  com a direção errada de propósito), nas **duas versões**:
  **29/29 verificações em cada uma** — modo de vídeo
  (`0x98` CG6 / `0x88` GR), registrador 7 no título e
  reescrito nas varreduras, linhas Y0/Y1/Y4/Y5/Y7, variáveis
  do modo de jogo, vetor IM1 próprio, título, `M` começando
  no modo teclado, labirinto desenhado, caçador comendo
  pontos e pontuando, fantasmas saindo do centro, `Q`/`A`/
  `P`/`O` movendo, placar espelhado em `MC_SCOREA`, lanterna
  acendendo e fantasma comido pontuando 200, fantasma sem
  lanterna tirando uma vida, limpar o labirinto avançando
  para a fase 2, fogo começando no modo joystick com as
  quatro direções funcionando. Os previews saíram daí.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e flicker no aparelho, teclado e
  joystick de tela no MAME4droid de verdade — é o teste no
  aparelho. Se algo parecer errado, uma foto da tela ajuda a
  diagnosticar.

Para rodar o smoke test: `pip install z80 pillow`, depois

```sh
python3 tests/smoke_z80.py ghost /tmp/ghost.ppm cg6
python3 tests/smoke_z80.py ghost-gr /tmp/ghost-gr.ppm gr
```

## Limitações e próximos passos

- Um jogador só.
- O labirinto é o mesmo em todas as fases; a dificuldade sobe
  pela velocidade dos fantasmas e pela lanterna mais curta.
- Na versão GR os sprites são miniatura 4×3: lê-se a cor e a
  posição, mas sem o detalhe da versão CG6. É o preço dos
  2 KiB de VRAM.
- Quadro em torno de 24 fps no emulador genérico, com
  compensação por ticks; sem sincronização com a varredura de
  vídeo, pode haver flicker leve nos sprites no aparelho.
- Placar limitado a 30000 pontos (int de 16 bits); vida extra
  a cada 5000.
- Os WAV usam `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de velocidade dos
  fantasmas e do tempo da lanterna depois do primeiro teste
  real, e um segundo labirinto para as fases pares se sobrar
  espaço.
