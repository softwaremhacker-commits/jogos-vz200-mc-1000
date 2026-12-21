# Hoppy MC-1000

Conversão homebrew do **Hoppy** para o **CCE MC-1000**, parte do
conjunto **MC 1000 - VZ200**. Recriada do zero em C (z88dk, alvo
`+mc1000`): um sapo atravessa uma rua de cinco faixas de
trânsito, um canteiro e um rio de cinco faixas de troncos e
tartarugas, até preencher os cinco ninhos da margem oposta.

**Base declarada:** título **"Hoppy"** do catálogo Dick Smith
Electronics (DSE) para o VZ-200 e as regras genéricas do gênero
de atravessar rua e rio pulando entre faixas. A implementação é
original: nenhum código, gráfico ou som do jogo original (nem de
Frogger) foi copiado; desenhos, ritmos das faixas e sons são
próprios, feitos para o hardware do MC-1000.

## Duas versões de vídeo: GR e CG6

O mesmo jogo, as mesmas regras, controles e ritmo, em dois
modos de vídeo do MC6847:

| | **GR** | **CG6** |
|---|---|---|
| Resolução | 64×64 pontos lógicos, 4 cores | 128×192, 4 cores |
| VRAM | 2 kB em `0x8000` (modo GR/GM2 do MC-1000, 128×64 físicos, porta `0x80 = 0x88`; cada ponto lógico é desenhado com pixel dobrado na horizontal) | 6 kB em `0x8000` (GM6, porta `0x80 = 0x98`) |
| Desenho | faixas, carros, troncos e sapo mais grossos; HUD simplificado (pontos, fase e sapos das vidas, sem rótulos) | desenho fino, sprite do sapo 8×8, HUD completo com rótulos |
| Arquivos | `hoppy-gr*` | `hoppy*` |
| Prévia | `preview-gr.png` | `preview.png` |

Nas duas, a paleta é o conjunto CSS=0 (verde, amarelo, azul,
vermelho): verde é a margem, o canteiro e o sapo; azul é a água
e os painéis; amarelo são os troncos, o tracejado da rua e o
HUD; vermelho são os olhos do sapo, carros e o xadrez
azul/vermelho que faz o asfalto escuro da rua. O CSS=1 (buff,
ciano, magenta, laranja) não tem verde nem azul de verdade para
margem e água.

**Desenho incremental** nas duas versões: o fundo (margens,
rio, rua em xadrez com tracejado) é pintado uma vez; a cada
quadro só os retângulos anteriores dos objetos e do sapo são
repintados com o fundo da faixa e os objetos redesenhados na
posição nova. Nada de apagar a tela inteira, que é o que fazia
piscar nos primeiros portes.

## Regra do projeto: modo de jogo do MC-1000

Pedido do Marcelo: **usar o modo de jogo (gaming mode) do
MC-1000 na implementação de jogos**. Como ficou usado aqui, nas
duas versões:

- A fita principal de cada versão é compilada com
  `zcc +mc1000 -subtype=gaming` (startup=2): carregamento por
  **TLOAD**, origem `0x0100`, entrada em `0x0200`, página de
  variáveis de sistema do modo de jogo em `0x0100`–`0x01FF`.
- Na partida, o jogo **reinicializa essa página** nos valores
  seguros do cabeçalho do crt0: música/shape desligados com
  `0xFF`, ganchos `MC_JOB`/`MC_JOBM` como `RET`, `MC_KEY0` sem
  tecla pendente, placares zerados — e **espelha o placar** em
  `MC_SCOREA` (pontos/10) e `MC_SCOREB` (recorde/10).
- Os serviços da **IRQ da ROM** (música, shape, teclado) **não
  são encadeados**: eles mexem no AY-3-8910 e na tela no meio do
  quadro. A IRQ de 368 Hz é própria (só conta ticks) e entrada,
  som e desenho são diretos no hardware.
- A versão BASIC (`LOAD` + `RUN`) de cada modo de vídeo é só
  reserva; roda o mesmo código e a mesma inicialização.

## O jogo

- Pulos de uma faixa por vez (ou 8 px para o lado no CG6, 4
  pontos no GR). Segurar a direção repete o pulo.
- **Rua:** 5 faixas de carros e caminhões em sentidos
  alternados. Encostar num veículo perde uma vida.
- **Canteiro** central seguro, com flores.
- **Rio:** 5 faixas de troncos e uma de tartarugas que
  mergulham em ciclo (afundam de verdade: sem apoio, o sapo
  cai). Cair na água perde uma vida; tronco e tartaruga
  **carregam** o sapo, e ser carregado para fora da tela
  também perde uma vida.
- **Ninhos:** chegar a um dos 5 ninhos da margem oposta
  pontua e volta ao início. Ninho já ocupado ou margem fora
  do ninho perde uma vida. Completar os 5 sobe de fase:
  faixas mais rápidas e menos tempo por sapo.
- **Tempo** por sapo, com barra embaixo que fica vermelha no
  fim; zerar perde uma vida.
- **Pontos:** avançar de faixa 10, ninho 50 + segundos
  restantes, fase completa 500. Vida extra a cada 5000
  pontos. 3 vidas iniciais; recorde guardado enquanto o
  programa estiver ligado.
- Som AY original: pulo, morte/mergulho, ninho, fase completa
  e aviso de tempo acabando.

## Controles

Quem começa o jogo escolhe o modo, porque a tecla **Q é
eletricamente o mesmo ponto do "baixo" do joystick 1** (linha Y1
da matriz: sobe=I, desce=Q, esquerda=Y, direita=1, fogo=9). A
leitura é direta da matriz pelo AY-3-8910, com o registrador 7
reescrito a cada varredura.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Pular para cima | `Q` (ou `I`) | cima (ou `I`) |
| Pular para baixo | `A` | baixo |
| Pular para esquerda/direita | `O` / `P` (ou `Y`/`1`) | esquerda/direita (ou `Y`/`1`) |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Não misture os modos no meio da partida. Se o joystick de tela
do MAME4droid não responder mesmo começando pelo fogo, confira
nas configurações da máquina/DIP switches do MAME a opção
**"JOYSTICK A (P1) keyboard mapping" = On**: sem ela o joystick
1 não entra na matriz e nenhum código do jogo consegue ligá-la
de dentro. O teclado virtual funciona independentemente.

## Como carregar no MAME4droid Current (Android)

Arquivos principais (fita em áudio, carregamento de cerca de
**2 min** no CG6 e **2 min 20 s** no GR):

- CG6: **`hoppy-cg6-mc1000.wav`**
- GR: **`hoppy-gr-mc1000.wav`**

1. Copie o `.wav` escolhido para a pasta **`MAME4droid/roms`**
   do celular (nome exato, sem sufixo `(1)`).
2. Abra o MAME4droid e inicie o **MC-1000 vazio**
   (`[Inicia vazio]`), até o prompt `OK` do BASIC.
3. Menu do MAME (**START+COIN** juntos, com a máquina rodando)
   → **File Manager → Cassette** → selecione o `.wav`. O
   arquivo estar na pasta não monta a fita; é preciso selecionar
   aqui.
4. **Tape Control → Rewind** (rebobinar antes de carregar).
5. No BASIC, digite **`TLOAD`** e aperte Enter. A tela fica
   parada enquanto a máquina escuta — é esperado, não é falha.
6. Menu do MAME → **Tape Control → Play** e aguarde carregar.
7. Na tela de título, comece com **`M`** (teclado) ou com o
   **fogo do joystick** (joystick).

### Se não carregar

- **Versão alternativa (BASIC):** `hoppy-cg6-mc1000-basic.wav`
  ou `hoppy-gr-mc1000-basic.wav`, monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play depois
  do `TLOAD`/`LOAD`.

O `.cas` de cada versão é o mesmo programa para outros
emuladores; no MAME, use o `.wav`.

## Arquivos

- `src/hoppy.c` — código-fonte completo e original, com as
  duas versões de vídeo (`-DGR_MODE` compila a GR).
- `hoppy.bin` / `.cas` / `.wav` — CG6 principal (modo de
  jogo/TLOAD, origem `0x0100`, 12.819 bytes; BSS termina em
  `0x3313`).
- `hoppy-basic.bin` / `.cas` / `.wav` — CG6 reserva
  `LOAD` + `RUN` (12.572 bytes; BSS em `0x34F1`).
- `hoppy-gr.bin` / `.cas` / `.wav` — GR principal (modo de
  jogo/TLOAD, 14.500 bytes; BSS em `0x39A4`).
- `hoppy-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (14.253 bytes; BSS em `0x3B82`).
- `*.map` — símbolos de cada build (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro fitas com o z88dk local do
  projeto do Freeway (`../freeway-mc1000/tools/z88dk` ou o
  caminho do workspace). Usa
  `-pragma-define:CRT_ENABLE_STDIO=0` (o jogo não usa stdio;
  sem isso o binário não cabe nos 16 KB).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico,
  nas duas versões (`cg6` e `gr`).
- `tests/gen_sprites.py` — gera os sprites 2bpp do sapo a
  partir dos mapas de caracteres originais.
- `preview.png` / `preview-title.png` — telas do jogo e do
  título no CG6, capturadas nesse teste.
- `preview-gr.png` / `preview-gr-title.png` — idem no GR
  (64×64 pontos lógicos ampliados com o aspecto de TV).

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o hoppy src/hoppy.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o hoppy-basic src/hoppy.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o hoppy-gr src/hoppy.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o hoppy-gr-basic src/hoppy.c
```

## O que foi testado

- Compilação limpa das quatro variantes; tamanhos e fim do BSS
  conferidos contra os 16 KB em todas.
- Smoke test em emulador Z80 genérico (sem BIOS), matriz do AY
  simulada impondo a direção do reg7 (começando com a direção
  errada de propósito), **28/28 verificações em cada versão**:
  vídeo (porta `0x80 = 0x98` no CG6, `0x88` no GR), reg7 no
  título e reescrito nas varreduras, linhas Y0/Y1/Y4/Y5/Y7,
  variáveis do modo de jogo, vetor IM1 próprio, título, `M`
  começando no modo teclado, cena e 20 objetos nas 10 faixas,
  `Q` pulando e pontuando o avanço, `O`/`P`/`A` pulando,
  tempo correndo, carro atropelando, tronco carregando o sapo
  sem morrer, queda na água afogando, pulo para o ninho
  preenchendo e pontuando, tempo zerado tirando vida, fogo
  começando no modo joystick com cima/esquerda/direita/baixo
  pulando. As prévias saíram daí.
- **Não provado pelo smoke test:** carregamento da fita, cores
  exatas, ritmo e flicker no aparelho, teclado e joystick de
  tela no MAME4droid de verdade — é o teste do Marcelo. Se
  algo parecer errado, uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só.
- Quadro em torno de 7 fps no CG6 e 5 fps no GR no emulador
  genérico (20 objetos redesenhados por quadro é o custo
  dominante); a velocidade do jogo é compensada por `dt`, mas
  o movimento é menos suave que o do original. Ajuste fino de
  velocidade/densidade depois do primeiro teste real.
- Sem bônus ocasional no ninho nem predador na margem; as
  tartarugas mergulham, mas não há faixa de jacarés.
- Placar limitado a 30000 pontos (int de 16 bits); vida extra
  a cada 5000.
- O WAV usa `--fast` (pensado para emulador); para um MC-1000
  real, gerar sem `--fast`.
