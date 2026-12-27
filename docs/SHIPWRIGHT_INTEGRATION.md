# Integração com Shipwright

## Ciclo do núcleo 0.9.0

`party::PartyRuntime` agora reúne as etapas que antes precisavam ser conectadas manualmente: amostra o `LUS::ControlDeck` uma única vez por frame, processa o lobby e desconexões, traduz os inputs dos jogadores, sincroniza `PlayerContextRegistry` e atualiza os rigs de câmera.

O objeto `PartyRuntime` precisa manter sua vida útil durante a sessão local. Não o recrie dentro do callback de frame, porque ele possui histórico de borda dos botões, slots de jogadores, modo de exibição e estado das câmeras.

O modo de exibição é definido pela opção de configuração do jogo através de `partyRuntime.SetDisplayMode(party::DisplayMode::SingleScreen)` ou `party::DisplayMode::SplitScreen`. A escolha é consultada com `GetDisplayMode()` para refletir o estado atual no menu. A lógica está pronta no núcleo, mas a opção visual e a persistência da preferência ainda não foram ligadas à interface de configurações do Shipwright.

Exemplo pretendido no fork:

```cpp
party::PartyRuntime partyRuntime;

// Called once per game frame after the platform has updated controller pads.
auto baseDeck = Ship::Context::GetRawInstance()->GetControlDeck();
auto lusDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseDeck);
if (lusDeck != nullptr) {
    const auto frame = partyRuntime.Tick(*lusDeck, outputWidth, outputHeight, deltaSeconds);
    // frame.displayMode selects which camera/viewport path the renderer must use.
    // In SingleScreen, render the shared world once using sharedCameraPose.
}
```

O exemplo é uma integração proposta para o fork, não uma chamada já inserida no upstream. A build independente valida `PartyRuntime` com uma implementação mock da interface `LUS::ControlDeck`; ainda falta inserir o ponto de chamada no repositório Shipwright e compilar o fork inteiro.

## O que o ciclo faz

- Faz uma única amostragem por frame e preserva as bordas de botões por porta física.
- Permite entrada por Start e remove esse evento no mesmo frame para não disparar o menu.
- Remove o jogador cuja porta desconectou e limpa somente seu contexto.
- Gera `PlayerFrameInput` para cada slot ativo, com os analógicos e eventos já normalizados.
- Atualiza os viewports de acordo com a quantidade de jogadores ativos e o modo escolhido.
- Em tela dividida, atualiza cada câmera a partir do input e do estado do jogador correspondente.
- Em tela única, gera uma câmera de grupo centrada nos participantes, aumenta a distância conforme eles se afastam e usa o jogador ativo de menor ID como controlador da câmera.
- Mantém um proprietário para as ações globais da campanha.

## Limite do ciclo

`PartyRuntime` é a orquestração do núcleo, não o loop completo de gameplay do Shipwright. A função `UpdatePlayerMovement` oferece um simulador isolado de movimento relativo à câmera para testes de contexto, mas não movimenta um ator de jogo do Shipwright nem cria cópias de Link e não substitui todas as leituras globais de `play->state.input[0]`. O `actorToken` nos contextos é apenas uma identidade opaca. As poses de câmera ainda precisam ser aplicadas a instâncias reais de `Camera`, e os viewports precisam ser usados pelo renderer. No modo de tela única, o renderer precisa compor a cena compartilhada apenas uma vez; no modo dividido, precisa fazer uma passagem por viewport/câmera.

## Bloqueio estrutural do jogo

O jogador e a entrada ainda são centralizados em várias rotinas. `GET_PLAYER(play)` retorna a cabeça da lista `ACTORCAT_PLAYER`, enquanto callbacks como `play->playerInit`, `play->playerUpdate` e vários sistemas consultam estado global. `Player_Init` também prepara interfaces e estado compartilhado do jogo. Portanto, instanciar uma cópia adicional sem separar esses caminhos pode causar compartilhamento indevido de inventário, idade, efeitos, colisões, diálogo, cutscenes e salvamento.

O `DummyPlayer` do Anchor é uma referência para inicialização visual/animação de jogadores remotos, mas ele recebe estado sincronizado e não é um segundo jogador local com gameplay independente.

## Próximas etapas de integração

1. Adicionar `PartyRuntime` ao subsistema do fork e chamar `Tick()` uma única vez por frame.
2. Adicionar ao menu de configurações as opções Tela única e Tela dividida, ligando-as a `SetDisplayMode()` e persistindo a escolha.
3. Criar um ator cooperativo de teste com ciclo de vida próprio, sem tocar no ator principal e sem inventário/ações globais.
4. Ligar o `PlayerFrameInput` ao controlador de movimento do ator de teste usando a física nativa do jogo; `UpdatePlayerMovement` serve apenas como referência de comportamento e não deve ser executado em paralelo com a física de Link.
5. Roteá-lo para a porta de controle de seu slot e validar movimento independente no mesmo cenário.
6. Aplicar `CameraPose` a câmeras reais: uma câmera de grupo na tela única e uma câmera por jogador na tela dividida.
7. Configurar viewport/scissor e composição no renderer para os dois modos.
8. Separar colisão/atualização do segundo personagem dos caminhos globais do jogador principal.
9. Migrar diálogos, pause, cutscenes, portas, itens únicos, checkpoints, troca de idade e save/load para uma política cooperativa explícita.
10. Só então expandir e validar até quatro jogadores.

Não declarar multiplayer funcional até existir build integrada, atores jogáveis reais e teste manual com controles físicos.

## Testes manuais futuros

Validar floresta, interiores, cavernas, escadas, água, Epona, mira, itens, menus, diálogos, cutscenes, transições, morte/reset, troca de idade e save/load. Repetir em 1, 2, 3 e 4 jogadores e garantir que desligar o mod restaure o single-player.


## Atualização da investigação do ator cooperativo

O upstream foi verificado com mais detalhe. O caminho recomendado para o primeiro avatar local é um tipo de ator dinâmico registrado por ActorDBInit, usando ID próprio, categoria ACTORCAT_NPC, sizeof(Player) como armazenamento do modelo e callbacks independentes. A API ActorDB::Instance->AddEntry() + Actor_Spawn() já é usada pelo IvanCoop.cpp para registrar e criar um ator customizado.

Para o desenho, soh/soh/Network/Anchor/DummyPlayer.cpp comprova que o Shipwright consegue inicializar o esqueleto de um ator com armazenamento Player e reutilizar Player_Draw. Isso ainda não oferece gameplay: DummyPlayer recebe estado da rede e não executa uma rotina local de jogador. A estratégia detalhada e os limites de escopo estão em docs/COOP_AVATAR_ACTOR.md.

A regra de segurança da integração fica explícita: o ator cooperativo adicional não deve pertencer a ACTORCAT_PLAYER e não deve executar PlayerCall_Update/Player_Update. GET_PLAYER(play) continua apontando para o Link principal. O primeiro marco será locomoção com colisão de cenário, sem inventário, itens ou ações globais.

Este avanço é uma confirmação de arquitetura e documentação. Nenhum ator novo foi adicionado ao executável Shipwright, e o fork completo ainda não foi compilado.


## Primeiro código do ator cooperativo (0.10.0)

O repositório agora contém `integration/shipwright/CoopAvatarActor.hpp` e `CoopAvatarActor.cpp`. A camada registra dinamicamente um ator via `ActorDBInit`, na categoria `ACTORCAT_NPC`, com armazenamento `sizeof(Player)` e callbacks próprios. O ator usa a inicialização de modelo observada no Anchor DummyPlayer, mas não executa `Player_Update` nem substitui `GET_PLAYER(play)`.

O movimento foi separado em `party::BuildShipwrightMovementCommand`, que mapeia stick relativo à câmera para velocidade e yaw. O callback usa aceleração limitada e deixa gravidade/colisão com `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`.

O arquivo de integração ainda precisa ser incluído no target C++ do fork Shipwright. `CoopAvatarActor_Sync(play, partyRuntime)` deve ser chamado na thread do jogo depois de `PartyRuntime::Tick()`. Ainda não há ligação automática ao loop do upstream; nem o fork foi compilado nem o ator foi validado em jogo.

O ator inicial representa somente um avatar auxiliar. Inventário, itens, combate, câmeras reais, viewports, tela dividida e PvP no engine continuam pendentes.


## Bridge automático do runtime (0.11.0)

Foi adicionado `integration/shipwright/PartyRuntimeBridge.cpp`. Ele se registra por `RegisterShipInitFunc` e instala o hook `GameInteractor::OnGameFrameUpdate`. A cada frame ativo, obtém `Ship::Context::GetControlDeck()`, faz cast para `LUS::ControlDeck`, lê a janela por `GetWidth()/GetHeight()`, chama `PartyRuntime::Tick()` e sincroniza os atores cooperativos.

A ativação é `gEnhancements.Ocarina4TimeEnabled` (padrão 0, desligado). O modo de exibição é `gEnhancements.Ocarina4TimeDisplayMode`: 0 = tela dividida, 1 = tela única. A interface de opções ainda está pendente.

A identidade agora é fixa por porta física: jogador 0 corresponde à porta 0, jogador 1 à porta 1 etc. A porta 0 é registrada automaticamente e preserva Start para o pause vanilla; portas 1–3 entram com Start e o botão é consumido apenas nelas. Isso corrige a situação anterior em que o primeiro controle secundário poderia ocupar o slot do Link original.

Como o hook é executado ao final do update atual do jogo, o input de jogador secundário é aplicado no próximo update do ator, com latência de até um frame. O bridge e o ator ainda precisam ser adicionados ao target C++ do fork e testados em jogo; não foi executada uma build completa do Shipwright nesta etapa.


## Ligação pelo CMake do mod (0.11.0)

O diretório `integration/shipwright` agora contém um `CMakeLists.txt` que anexa os nove módulos do núcleo e os dois adaptadores ao target `soh`. No CMake raiz do Shipwright, inclua o diretório do mod logo depois de `add_subdirectory(soh)`:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

O caminho pode ser absoluto ou relativo ao diretório raiz do Shipwright, dependendo de onde o repositório do mod está armazenado. A integração falha explicitamente se o target `soh` ainda não existir. Esta etapa foi adicionada, mas não executamos a configuração CMake do fork completo nem uma build do executável nesta sessão.
