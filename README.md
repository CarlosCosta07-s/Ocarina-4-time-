# Ocarina 4 Time

Mod de multiplayer local para Ship of Harkinian, com objetivo de permitir que até quatro pessoas joguem na mesma máquina, em tela dividida, tanto em sessões livres/PvP quanto na campanha.

> Estado atual: núcleo experimental 0.2.0. Esta versão adiciona gerenciamento de sessão para quatro portas de controle e estado independente de câmera por jogador ao protótipo C++17. Ainda não é um mod carregável nem um executável modificado do Ship of Harkinian.

## Recursos no núcleo independente

- Cálculo de viewports para 1, 2, 3 e 4 jogadores, incluindo layouts lado a lado e empilhado para dois jogadores.
- Gerenciamento de slots locais: entrada, saída, atribuição exclusiva das quatro portas de controle e consulta de jogador por porta.
- Normalização radial dos analógicos com dead zone configurável e proteção contra valores inválidos.
- Estado de câmera independente por jogador, com movimento pelo analógico direito, suavização de acompanhamento, limites de inclinação e recentralização.
- Interação de festa sem dano: agarrar, carregar, arremessar e simulação simplificada de aterrissagem.
- Testes automatizados em C++17.

## Estado da integração com o jogo

| Componente | Estado |
|---|---|
| Cálculo de viewports 1–4 | Implementado e testado |
| Slots locais e atribuição de portas 0–3 | Implementado e testado no núcleo |
| Dead zone e estado de câmera independente | Implementado e testado no núcleo |
| Agarrar/carregar/arremessar | Núcleo implementado e testado; física real pendente |
| Leitura de controles independentes no loop de jogo | Pendente |
| Instâncias jogáveis adicionais de Link | Pendente |
| Câmeras reais e renderização com scissor/viewport | Pendente |
| Menu de sessão e remapeamento no jogo | Pendente |
| Campanha cooperativa completa | Pendente |
| Build integrada e teste dentro do jogo | Pendente |

## Compilar os testes

Requisitos: CMake 3.16+ e compilador C++17.

    cmake -S . -B build -DPARTY_BUILD_TESTS=ON
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

## Próxima integração no Shipwright

A API de controles do upstream oferece quatro portas lógicas. Isso resolve a origem dos comandos, mas não cria quatro jogadores: o jogo ainda contém muitas rotinas que usam a entrada do índice zero e obtêm Link pelo ator principal. O mod precisa introduzir contexto de jogador por slot, atualizar atores/câmeras por contexto e compor o render de cada viewport.

Leia a análise da arquitetura do upstream em docs/UPSTREAM_ARCHITECTURE.md, o plano de integração em docs/SHIPWRIGHT_INTEGRATION.md e o perfil de controles em docs/CONTROLS.md.

## Regras de projeto

- O modo single-player permanece inalterado quando a sessão local está desligada.
- Cada jogador precisa de entrada, estado, câmera e HUD próprios.
- PvP é opcional e não pode bloquear a campanha.
- Carregar/arremessar é uma interação de festa sem dano; não altera armas, vida ou dano do jogador.
- Eventos globais da campanha não podem executar quatro vezes por frame.
- Nenhuma ROM, arquivo extraído ou asset protegido do jogo será incluído neste repositório. O usuário deve fornecer sua própria cópia compatível seguindo as exigências oficiais do Shipwright.

## Referências

- Shipwright: https://github.com/HarbourMasters/Shipwright
- Guia oficial de modding: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md
- Documentação oficial de build: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/BUILDING.md
