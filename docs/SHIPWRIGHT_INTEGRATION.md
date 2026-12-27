# Integração com Shipwright


## Painel de configuração

`integration/shipwright/PartyMenu.cpp` registra `Network → Ocarina 4 Time` usando `RegisterMenuInitFunc`. O painel permite ligar/desligar o runtime, escolher tela dividida ou tela única, configurar host/porta/nome/código de sala e consultar o estado da conexão Anchor. Ativar online também ativa o runtime principal; desativá-lo desliga a solicitação online. A interface salva as CVars e usa os mesmos campos experimentais documentados em `ONLINE_MULTIPLAYER.md`.

## Estado da integração 0.12.0

O núcleo C++17 já contém lobby, associação de controles, contextos de jogador, poses de câmera e seleção entre tela única ou tela dividida. A integração experimental com o engine agora está em `integration/shipwright` e possui três partes:

- `CoopAvatarActor.cpp/.hpp`: registra um ator auxiliar na categoria `ACTORCAT_NPC`, usando armazenamento `sizeof(Player)` e callbacks próprios. Não executa `Player_Update`; `GET_PLAYER(play)` continua encontrando o Link principal.
- `PartyRuntimeBridge.cpp/.hpp`: conecta o `PartyRuntime` ao hook `GameInteractor::OnGameFrameUpdate`, lê `LUS::ControlDeck`, dimensão da janela e atualiza atores.
- `CMakeLists.txt`: anexa os módulos do núcleo e adaptadores ao target `soh`.

O ator auxiliar reaproveita o inicializador de modelo do Shipwright (`play->playerInit`) e usa `LinkAnimation_Update`, além de `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`. A movimentação e a colisão de cenário são executadas pelo engine. Ainda não existem estados independentes de inventário, combate, itens, diálogo ou cutscenes. O callback `Destroy` desvincula o `actorToken` do contexto antes de a memória ser liberada; atualização e desenho também são interrompidos enquanto o Link original não estiver disponível.

## Incluir no fork Shipwright

No `CMakeLists.txt` raiz do Shipwright, acrescente o subdiretório do repositório Ocarina 4 Time imediatamente depois de `add_subdirectory(soh)`:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

O caminho pode ser absoluto ou relativo ao diretório raiz do Shipwright, conforme a localização do repositório do mod. O `CMakeLists.txt` em `integration/shipwright` exige que o target `soh` já exista. Ele anexa os nove arquivos `.cpp` do núcleo e os dois arquivos de integração ao executável.

A configuração CMake desse manifesto foi verificada em um projeto de teste com um target `soh` simulado. Isso valida a estrutura e a relação de target, não substitui a configuração nem a compilação do fork real.

## Ativação em runtime

O bridge é registrado com `RegisterShipInitFunc` e executa pelo hook `GameInteractor::OnGameFrameUpdate`. A opção de ativação é:

- `gEnhancements.Ocarina4TimeEnabled`: padrão `0` (desligado).
- `gEnhancements.Ocarina4TimeDisplayMode`: `0` para tela dividida e `1` para tela única.

A interface visual dessas opções ainda não foi adicionada ao menu de configurações. O bridge retorna sem alterar a sessão quando a opção principal está desligada.

O hook ocorre no fim do update atual do jogo. Por isso, o input dos jogadores secundários é consumido na próxima atualização dos atores, com latência de até um frame.

## Mapeamento de controles

A identidade dos jogadores é fixa por porta física: jogador 0 = porta 0, jogador 1 = porta 1, jogador 2 = porta 2 e jogador 3 = porta 3.

A porta 0 é automaticamente associada ao jogador 0 quando está conectada, sem consumir Start. Assim, o controle original de Link e seu menu de pause permanecem nativos. Portas 1–3 entram ao pressionar Start; apenas esse evento secundário é consumido para não acionar o menu do jogo.

Ao desconectar uma porta, o contexto correspondente é removido e o ator auxiliar daquele jogador é destruído. Ao desligar o bridge, o runtime é resetado e os avatares secundários são removidos.

## Interações de grupo

Os botões configurados em `InputBindings` para agarrar e arremessar são processados no `PartyRuntime`. O núcleo procura o jogador local elegível mais próximo no alcance horizontal de 80 unidades e com diferença vertical de até 64 unidades, evitando agarrões entre pisos; o Link original também pode ser passageiro; em seguida marca a relação de transporte e atualiza a posição do passageiro à frente e acima do portador. A ação de arremessar aplica impulso na direção do portador. O adaptador do ator converte a velocidade de mundo por segundo em valores por frame e deixa gravidade/chão para `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`.

O Link real (jogador 0) e os avatares secundários podem ser portadores ou passageiros no modo local. Um hook `OnPlayerUpdate` aplica o posicionamento de transporte ao Link após sua atualização nativa; o callback do ator auxiliar aplica o estado aos jogadores secundários. Essa integração salva e restaura o valor original de gravidade de Link ao entrar/sair do estado de passageiro; ainda precisa ser compilada e testada no jogo. Ao desconectar qualquer participante, o runtime remove as relações de transporte inválidas. As ações não causam dano e não alteram a vida.

## Limites atuais

O ator auxiliar é uma primeira etapa visual/de movimento, não um segundo Link com gameplay completo. As seguintes partes continuam pendentes:

- Transições de idle/caminhada/corrida foram adicionadas para avatares locais, selecionadas por `modelAnimType` e com morph curto; animações específicas de salto, queda, aterrissagem e ações contextuais continuam pendentes.
- Inventário, equipamento, uso de itens, mira, lock-on e combate próprios.
- Colisão física entre jogadores e interações PvP dentro do engine.
- Câmeras reais independentes, viewports, scissor e composição do renderer.
- Opções visuais e persistência no menu de configurações.
- Política cooperativa para transições de sala, diálogos, cutscenes, pause, checkpoints e salvamento.
- Verificação in-game de agarrar/carregar/arremessar com portas 0–3 e cenas com diferentes alturas de chão.
- Compilação integrada do fork e validação manual com dois ou mais controles.

Não declarar multiplayer funcional até compilar o fork, executar o jogo e verificar que o Link principal permanece intacto e que o ator auxiliar responde exclusivamente ao seu próprio controle.

## Referências upstream

- ActorDB: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/ActorDB.h
- Registro dinâmico no IvanCoop: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/ExtraModes/IvanCoop.cpp
- Inicialização/desenho de avatar no Anchor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
- Hook de frame: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/game-interactor/GameInteractor_HookTable.h
- CMake do executável: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/CMakeLists.txt
- GET_PLAYER: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Movimento/colisão do ator: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_actor.c
