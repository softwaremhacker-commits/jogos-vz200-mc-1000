# City Blitz MC-1000

Conversão do **"City Blitz"** do catálogo de software do
**Dick Smith Electronics VZ-200** para o **CCE MC-1000**,
parte do conjunto **"MC 1000 - VZ200"**. Recria as regras
genéricas do gênero — avião cruzando a cidade cada vez mais
baixo, soltando bombas para achatar os prédios, abrir uma
pista e pousar antes de acabar o combustível — com
implementação própria em C (z88dk, alvo `+mc1000`):
**código, desenhos, cenário e sons são originais** — nenhum
código ou gráfico de nenhum programa original foi copiado ou
consultado. A base declarada é o título do catálogo DSE
VZ-200 e as regras genéricas do gênero.

Nome de repositório sugerido no conjunto (um por jogo):
**`mc1000-vz200-city-blitz`**.

**Versão 1** — reaproveita o motor dos portes anteriores do
Marcelo (Freeway v2, H.E.R.O., River Raid, Lunar Lander,
Moon Patrol), já funcionais no aparelho: leitura direta da
matriz pelo AY-3-8910, IRQ própria, modo de jogo inicializado
e desenho incremental (sem piscada).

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
| Fitas | `city-blitz-mc1000-cg6.wav` (+ `-cg6-basic`) | `city-blitz-mc1000-gr.wav` (+ `-gr-basic`) |
| Preview | `preview-cg6.png` | `preview-gr.png` |

A **GR** é o modo gráfico clássico do MC-1000 e tem a mesma
resolução gráfica do VZ-200 (128×64): os pixels ficam altos
na tela, os prédios, o avião e a descida são reescalados
para a tela curta e o HUD vira duas linhas compactas (sem a
linha do recorde). A **CG6** usa a tela inteira de 192
linhas, com céu alto e HUD de três linhas. Regras,
controles, pontuação e sons são os mesmos nas duas; muda a
resolução e o ajuste fino da queda da bomba.

![Tela do jogo CG6](preview-cg6.png)
![Tela do jogo GR](preview-gr.png)

(Os previews GR são esticados para 512×768, como os pixels
altos aparecem na tela de verdade.)

## O jogo

- O avião **cruza a cidade da esquerda para a direita** e
  **desce um andar a cada passagem**. A cidade tem 16
  colunas de prédios com janelas acesas.
- **Combustível** cai sem parar (mostrador COMB no HUD, com
  aviso e bipe quando fica baixo). Voar **devagar** dá mais
  tempo de bombardeio por passagem, mas gasta mais
  combustível nela; voar **rápido** economiza combustível e
  rende bônus maior no pouso.
- A **bomba** cai com a velocidade do avião e destrói até
  **2 andares do prédio atingido e 1 andar de cada
  vizinho**: **+10 por andar** e **+20** ao arrasar um
  prédio até o chão. Uma bomba por vez — mire um pouco
  antes do alvo, porque ela avança enquanto cai.
- Abrindo **4 colunas seguidas totalmente achatadas**, a
  pista fica livre (marcas amarelas no solo e aviso "PISTA
  LIVRE!"): na passagem seguinte o avião faz a aproximação,
  toca na pista, rola até parar e a cidade rende **bônus de
  100 + combustível restante/10**.
- Cidades seguintes têm **prédios mais altos e menos
  combustível**. Enquanto a pista não abre, é preciso ir
  rebaixando também os prédios altos do caminho: a cada
  passagem o avião está um andar mais baixo.
- **Bater num prédio** ou **ficar sem combustível** perde
  um avião; os estragos já feitos na cidade **ficam** para a
  próxima tentativa, com altitude e combustível renovados.
  3 aviões, extra a cada 3000 pontos. Recorde guardado
  enquanto estiver ligado.
- Som AY original: motor cuja altura segue a velocidade,
  apito da bomba caindo, explosão dos andares, fanfarra da
  cidade livre, rolagem do pouso e bipe de combustível
  baixo.

## Controles

Quem começa o jogo escolhe o modo, porque as teclas do
teclado e as linhas do joystick 1 dividem a mesma matriz
(linha Y1: esquerda=Y, direita=1, fogo=9). Não misture os
dois no meio da partida.

| Ação | Teclado (começar por `M`/espaço) | Joystick 1 (começar pelo fogo) |
|---|---|---|
| Soltar bomba | `M` ou espaço | botão de fogo (ou `9`) |
| Reduzir (segurar) | `O` (ou `Y`) | esquerda |
| Acelerar (segurar) | `P` (ou `1`) | direita |
| Título/fim: começar/voltar | `M` ou espaço | botão de fogo (ou `9`) |

Soltou a tecla de velocidade, o avião volta à velocidade
média. O pouso é automático quando a pista está livre: não
há comando de subir/descer, a descida é uma por passagem.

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
  é o céu, verde é o solo, amarelo é o avião, as janelas, a
  lua e o HUD, vermelho são os prédios e os alertas. O CSS=1
  (buff, ciano, magenta, laranja) não tem esse azul.
- **Desenho incremental**: céu, estrelas, lua, prédios e
  solo são desenhados uma vez; avião, bomba e explosão
  apagam repintando só o fundo procedural sob eles (incluindo
  o trecho de prédio e as janelas) e são redesenhados quando
  mudam de pixel; o HUD só redesenha os valores que mudaram.
  Quadro com alvo de ~20 fps e física compensada por `dt`.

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

Arquivo principal: **`city-blitz-mc1000-cg6.wav`** (fita
em áudio; o binário tem 11.087 bytes). Para a versão GR, o
mesmo passo a passo com **`city-blitz-mc1000-gr.wav`**
(10.876 bytes).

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
  `city-blitz-mc1000-cg6-basic.wav` (ou `-gr-basic`),
  monte do mesmo jeito,
  rebobine, digite **`LOAD`**, dê Play e, no prompt `OK`,
  digite **`RUN`**.
- Confira rebobinar antes de tentar de novo e dar Play
  depois do `TLOAD`/`LOAD`.

Os `.cas` (`-cg6.cas`, `-gr.cas`) são os mesmos programas
para outros emuladores; no MAME, `.wav`.

## Arquivos

- `src/city.c` — código-fonte completo e original (as duas
  versões de vídeo saem dele; a GR com `-DGR_MODE`).
- `city.bin` / `city.cas` / `city.wav` — **CG6** principal
  (modo de jogo/TLOAD, origem `0x0100`, 11.087 bytes; BSS
  termina em `0x2C4F`, folga de pilha até `0x3FFF` nos 16 KB).
- `city-basic.bin` / `.cas` / `.wav` — CG6 reserva `LOAD` +
  `RUN` (10.840 bytes; BSS termina em `0x2E2D`).
- `city-gr.bin` / `city-gr.cas` / `city-gr.wav` — **GR**
  principal (TLOAD, 10.876 bytes; BSS termina em `0x2B7C`).
- `city-gr-basic.bin` / `.cas` / `.wav` — GR reserva
  `LOAD` + `RUN` (10.629 bytes; BSS termina em `0x2D5A`).
- `*.map` — símbolos dos builds (o smoke test lê as
  variáveis por eles).
- `build.sh` — recompila as quatro variantes com o z88dk
  local do projeto do Freeway, se existir, senão o do PATH.
  Usa `-pragma-define:CRT_ENABLE_STDIO=0` (sem stdio).
- `tests/smoke_z80.py` — smoke test em emulador Z80 genérico
  (requer os pacotes Python `z80` e `Pillow`); rode com
  `city` (CG6) e `city-gr` (GR).
- `preview-cg6.png` / `preview-gr.png` e
  `preview-title-cg6.png` / `preview-title-gr.png` — telas
  do jogo e do título de cada versão, capturadas nesse teste.

## Como recompilar

```sh
./build.sh
```

Equivalente:

```sh
zcc +mc1000 -subtype=gaming -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o city src/city.c
zcc +mc1000 -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o city-basic src/city.c
zcc +mc1000 -subtype=gaming -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o city-gr src/city.c
zcc +mc1000 -DGR_MODE -create-app -m -O3 -pragma-define:CRT_ENABLE_STDIO=0 -Cz--audio -Cz--fast -o city-gr-basic src/city.c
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
  teclado, voo gastando combustível, `P` acelerando e `O`
  reduzindo, bomba destruindo andares e pontuando, pista de
  4 colunas planas detectada, pouso avançando de cidade com
  bônus sem bater, batida em prédio perdendo avião e
  tentando de novo, fogo começando no modo joystick com
  direita acelerando e fogo soltando a bomba, sem
  combustível na última vida encerrando o jogo e voltando
  ao título. Os quatro previews (`preview-*.png`,
  `preview-title-*.png`) saíram daí, um par por versão de
  vídeo.
- **Não provado pelo smoke test:** carregamento da fita,
  cores exatas, ritmo e sensação da descida e do pouso,
  flicker e teclado/joystick de tela no MAME4droid de
  verdade — é o teste do Marcelo. Se algo parecer errado,
  uma foto da tela ajuda a diagnosticar.

## Limitações e próximos passos

- Um jogador só; recorde só enquanto o programa estiver ligado.
- Uma bomba por vez e pouso automático ao abrir a pista (sem
  controle manual de descida nem defesas antiaéreas): é a
  simplificação declarada desta versão.
- Placar limitado a 30000 pontos (int de 16 bits); avião
  extra a cada 3000.
- O WAV usa `--fast` (pensado para emulador); para um
  MC-1000 real, gerar sem `--fast`.
- Próximos passos naturais: ajuste fino de combustível,
  altura dos prédios e força da bomba depois do primeiro
  teste real, e defesas da cidade se o Marcelo quiser.
