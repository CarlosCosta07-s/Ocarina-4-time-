# Shipwright: pontos de integração verificados

Esta nota registra interfaces e limites encontrados no código público do Shipwright e no commit do submódulo libultraship usado pela branch develop no momento da análise. Serve como guia de integração, não como declaração de que o mod está conectado ao jogo.

## Entrada e portas

- Ship::ControlDeck declara GetControllerByPort(uint8_t), GetConnectedPhysicalDeviceManager() e GetControllerBits().
- LUS::ControlDeck declara GetPads(), retornando o buffer OSContPad com um estado por porta.
- OSContPad expõe button, stick_x, stick_y, right_stick_x e right_stick_y.
- A ponte do Ocarina 4 Time lê esses campos, identifica portas conectadas e calcula botões recém-pressionados por porta.

## Jogador e câmeras

- soh/include/z64camera.h declara NUM_CAMS como 4, e PlayState contém mainCamera, subcâmeras e cameraPtrs[NUM_CAMS].
- GET_PLAYER(play) devolve a cabeça da lista ACTORCAT_PLAYER.
- Player_InitVars em soh/src/code/z_player_call.c registra os callbacks globais PlayerCall_Init/Destroy/Update/Draw.
- PlayerCall_* carrega o overlay do jogador e despacha por ponteiros de função estáticos.
- Player_Init em soh/src/overlays/actors/ovl_player_actor/z_player.c configura callbacks globais de PlayState, usa gSaveContext.linkAge, inicializa itens/equipamento e aloca recursos ligados ao jogador.
- Várias rotinas de gameplay/câmera continuam lendo diretamente state.input[0].

Por isso, reservar quatro câmeras e conseguir ler quatro pads não significa que quatro Links possam executar gameplay independente. Os callbacks, o alvo de GET_PLAYER, o estado global e o renderer precisam ser tratados.

## Anchor e DummyPlayer

O subsistema soh/soh/Network/Anchor/ cria atores DummyPlayer para representar participantes remotos. A inicialização reutiliza parte das rotinas de jogador para preparar esqueleto/modelo, mas o estado visual/animação chega por pacotes da rede. Isso não é a implementação de um segundo jogador local.

## Referências

- ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/ship/controller/controldeck/ControlDeck.h
- LUS ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/libultraship/controller/controldeck/ControlDeck.h
- OSContPad: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/libultraship/libultra/controller.h
- PlayerCall: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_player_call.c
- Player actor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/overlays/actors/ovl_player_actor/z_player.c
- GET_PLAYER: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Anchor DummyPlayer: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
