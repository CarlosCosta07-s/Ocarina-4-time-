# Ocarina 4 Time

Mod de multiplayer local para Ship of Harkinian, com objetivo de permitir que até quatro pessoas joguem na mesma máquina, em tela dividida, tanto em sessões livres/PvP quanto na campanha.

> Estado atual: núcleo experimental 0.3.0. Esta versão adiciona uma ponte de entrada que amostra quatro portas em layout compatível com OSContPad e produz comandos independentes para cada jogador. Ainda não é um mod carregável nem um executável modificado do Ship of Harkinian.

## Recursos implementados no núcleo independente

- Cálculo de viewports para 1, 2, 3 e 4 jogadores, incluindo layouts lado a lado e empilhado para dois jogadores.
- Slots locais para quatro jogadores e atribuição exclusiva de portas de controle.
- Amostragem independente de pads por porta, com detecção de botão recém-pressionado.
- Conversão dos eixos analógicos esquerdo/direito para entradas de movimento e câmera com dead zones independentes.
- Ações de jogo separadas: interagir, atacar, mirar, itens, menu, agarrar e arremessar.
- Mapeamentos lógicos configuráveis por perfil.
- Estado de câmera independente por jogador, com recentralização opcional e suavização de acompanhamento.
- Interação de festa sem dano: agarrar, carregar, arremessar e simulação simplificada de aterrissagem.
- Testes automatizados em C++17.

## Estado da integração com o jogo

| Componente | Estado |
|---|---|
| Cálculo de viewports 1–4 | Implementado e testado |
| Slots locais e atribuição de portas 0–3 | Implementado e testado no núcleo |
| Ponte de amostragem OSContPad para quatro portas | Implementada e testada com estrutura compatível |
| Detecção de pressionamento por borda | Implementada e testada |
| Movimento/câmera/ações independentes por slot | Implementado e testado no núcleo |
| Estado de câmera independente | Implementado e testado no núcleo |
| Agarrar/carregar/arremessar | Núcleo implementado e testado; física real pendente |
| Leitura da ponte no loop de jogo Shipwright | Pendente |
| Instâncias adicionais de Link | Pendente |
| Câmeras reais e composição no renderizador | Pendente |
| Menu de sessão e remapeamento no jogo | Pendente |
| Campanha cooperativa completa | Pendente |
| Build integrada e teste dentro do jogo | Pendente |

## Compilar os testes

Requisitos: CMake 3.16+ e compilador C++17.

    cmake -S . -B build -DPARTY_BUILD_TESTS=ON
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

## Próxima integração no Shipwright

A camada de controle do upstream tem quatro portas lógicas e expõe os pads atuais via LUS::ControlDeck::GetPads(). O núcleo agora consegue amostrar esses pads, detectar novos pressionamentos e gerar um PlayerFrameInput para cada slot. Isso ainda não altera o loop de gameplay: o Shipwright continua com várias rotinas que tratam o jogador principal como único jogador.

Leia docs/INPUT_PIPELINE.md para o exemplo de ligação da ponte, docs/UPSTREAM_ARCHITECTURE.md para as interfaces verificadas e docs/SHIPWRIGHT_INTEGRATION.md para as etapas restantes.

## Regras de projeto

- O modo single-player permanece inalterado quando a sessão local está desligada.
- Cada jogador precisa de entrada, estado, câmera e HUD próprios.
- PvP é opcional e não pode bloquear a campanha.
- Carregar/arremessar é uma interação de festa sem dano; não altera armas, vida ou dano.
- Eventos globais da campanha não podem executar quatro vezes por frame.
- Nenhuma ROM, arquivo extraído ou asset protegido será incluído neste repositório.

## Referências

- Shipwright: https://github.com/HarbourMasters/Shipwright
- Guia oficial de modding: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md
- Documentação oficial de build: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/BUILDING.md
