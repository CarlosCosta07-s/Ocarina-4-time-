# Ocarina 4 Time

Mod de multiplayer local para Ship of Harkinian, com objetivo de permitir que até quatro pessoas joguem na mesma máquina, em tela dividida, tanto em sessões livres/PvP quanto na campanha.

> Estado atual: núcleo experimental 0.4.0. Esta versão acrescenta entrada e saída automática de participantes: cada controle conectado pode entrar ao pressionar Start; jogadores são removidos quando o controle desconecta. Ainda não é um mod carregável nem um executável modificado do Ship of Harkinian.

## Recursos no núcleo independente

- Viewports para 1–4 jogadores, com layouts horizontal e vertical para dois jogadores.
- Quatro slots locais com atribuição exclusiva das portas de controle.
- Entrada automática em sessão ao pressionar Start e saída ao desconectar o controle.
- Consumo do Start na entrada para não abrir o menu de pausa junto com a ação de entrar.
- Amostragem independente dos pads por porta e detecção de botões recém-pressionados.
- Movimento, câmera e ações separadas por jogador, com dead zones radiais.
- Mapeamentos lógicos configuráveis para interagir, atacar, mirar, itens, agarrar e arremessar.
- Câmeras independentes no núcleo, com acompanhamento suave e recentralização opcional.
- Interação de festa sem dano: agarrar, carregar e arremessar.

## Estado da integração com o jogo

| Componente | Estado |
|---|---|
| Slots e atribuição de portas 0–3 | Implementado e testado |
| Entrar com Start / sair ao desconectar | Implementado e testado no núcleo |
| Amostragem de OSContPad compatível com quatro portas | Implementada e testada com estrutura compatível |
| Detecção de botões pressionados por borda | Implementada e testada |
| Entrada de gameplay independente por slot | Implementada e testada no núcleo |
| Núcleo de câmera e tela dividida | Implementado e testado no núcleo |
| Agarrar/carregar/arremessar | Núcleo implementado; física real pendente |
| Chamar a ponte dentro do loop Shipwright | Pendente |
| Criar instâncias adicionais de Link | Pendente |
| Câmeras e composição split-screen no renderer | Pendente |
| Menu visual de lobby e configuração dentro do jogo | Pendente |
| Campanha cooperativa | Pendente |
| Build integrada e teste dentro do jogo | Pendente |

## Compilar e testar

Requisitos: CMake 3.16+ e compilador C++17.

    cmake -S . -B build -DPARTY_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

Os testes mantêm as asserções ativas também em Release.

## Integração com Shipwright

A camada de controles do upstream oferece quatro portas e expõe os pads atuais via `LUS::ControlDeck::GetPads()`. A ponte amostra as portas e produz eventos de sessão/entrada por jogador. Ainda será necessário integrar esses dados ao loop de gameplay, que continua com várias rotinas centralizadas no jogador principal.

Consulte [docs/INPUT_PIPELINE.md](docs/INPUT_PIPELINE.md), [docs/UPSTREAM_ARCHITECTURE.md](docs/UPSTREAM_ARCHITECTURE.md) e [docs/SHIPWRIGHT_INTEGRATION.md](docs/SHIPWRIGHT_INTEGRATION.md).

## Regras

- O single-player original deve permanecer inalterado com a sessão local desligada.
- Cada jogador terá entrada, estado, câmera e HUD próprios.
- PvP é opcional e não bloqueia a campanha.
- Agarrar/arremessar é uma brincadeira de movimento sem dano ou perda de vida.
- Eventos globais da campanha não podem executar várias vezes por frame.
- Nenhuma ROM, arquivo extraído ou asset protegido será incluído neste repositório.

## Referências

- Shipwright: https://github.com/HarbourMasters/Shipwright
- Guia de modding: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md
- Guia de build: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/BUILDING.md
