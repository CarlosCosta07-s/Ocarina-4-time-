# Shipwright: pontos de integração verificados

Esta nota registra interfaces e limites encontrados no código público do Shipwright na branch develop. Ela serve como guia de integração, não como declaração de que o mod já está conectado ao jogo.

## Entrada e portas

- libultraship/include/ship/controller/controldeck/ControlDeck.h declara GetControllerByPort(uint8_t port) e GetConnectedPhysicalDeviceManager().
- libultraship/include/libultraship/controller/controldeck/ControlDeck.h declara LUS::ControlDeck::GetPads(), retornando o buffer de OSContPad por porta.
- soh/soh/Enhancements/controls/InputViewer.cpp já acessa GetPads() para exibir os dados do controle.
- soh/soh/OTRGlobals.cpp inclui a implementação do ControlDeck e usa Ship::Context::GetRawInstance()->GetControlDeck().

Isso torna possível alimentar um slot local com uma porta separada. Ainda é necessário garantir que o código de gameplay consuma a entrada correta para o personagem correto.

## Câmeras e jogador

- soh/include/z64camera.h declara NUM_CAMS como 4.
- PlayState em soh/include/z64.h contém mainCamera, subcâmeras e cameraPtrs[NUM_CAMS].
- soh/include/macros.h define GET_PLAYER(play) como a cabeça da lista ACTORCAT_PLAYER.
- O código da câmera e várias rotinas de jogo usam diretamente state.input[0], incluindo caminhos em soh/src/code/z_camera.c e rotinas de interface/mensagem.

O número de câmeras disponíveis não significa que o renderer já faça composição split-screen. Cada câmera precisará de alvo, entrada, atualização, viewport/scissor e HUD próprios.

## Multiplayer existente

O subsistema soh/soh/Network/Anchor/ envia atualizações de jogador e cria DummyPlayer para representar participantes remotos. O modo PvP de Anchor é orientado a participantes de uma sala online. Não substitui a necessidade de uma simulação local com múltiplos contextos de jogador.

## Referências de código

- ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/ship/controller/controldeck/ControlDeck.h
- LUS ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/libultraship/controller/controldeck/ControlDeck.h
- Shipwright z64camera.h: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/z64camera.h
- Shipwright macros.h: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Anchor DummyPlayer: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
