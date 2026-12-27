# Shipwright: pontos de integração verificados

Esta nota registra interfaces e limites encontrados no código público do Shipwright e no commit do submódulo libultraship usado pela branch develop no momento da análise. Ela serve como guia de integração, não como declaração de que o mod já está conectado ao jogo.

## Entrada e portas

- `Ship::ControlDeck` declara `GetControllerByPort(uint8_t)`, `GetConnectedPhysicalDeviceManager()` e `GetControllerBits()`.
- `LUS::ControlDeck` declara `GetPads()`, retornando o buffer `OSContPad` com um estado por porta.
- O `OSContPad` usado por esse submódulo expõe os campos `button`, `stick_x`, `stick_y`, `right_stick_x` e `right_stick_y`.
- `soh/soh/Enhancements/controls/InputViewer.cpp` já consulta `GetPads()` para mostrar os dados de entrada.
- `soh/soh/OTRGlobals.cpp` inclui a implementação do ControlDeck e acessa `Ship::Context::GetRawInstance()->GetControlDeck()`.

A ponte deste repositório lê exatamente esses campos por template, usa o bitmask de conexão para identificar portas ativas e calcula eventos de botão recém-pressionado por porta. O ponto de integração deve amostrar uma única vez por frame.

## Câmeras e jogador

- `soh/include/z64camera.h` declara `NUM_CAMS` como 4.
- `PlayState` em `soh/include/z64.h` contém `mainCamera`, subcâmeras e `cameraPtrs[NUM_CAMS]`.
- `soh/include/macros.h` define `GET_PLAYER(play)` como a cabeça da lista `ACTORCAT_PLAYER`.
- O código de câmera e diversas rotinas consultam diretamente `state.input[0]`, incluindo caminhos em `soh/src/code/z_camera.c`.

Quatro estruturas de câmera não equivalem a quatro câmeras split-screen funcionais. Cada jogador precisa de alvo, entrada, atualização, viewport/scissor e HUD próprios.

## Multiplayer existente

O subsistema `soh/soh/Network/Anchor/` envia atualizações de jogador e cria `DummyPlayer` para representar participantes remotos. É uma referência útil para replicar aparência/animação, mas não substitui quatro contextos locais de gameplay.

## Referências

- ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/ship/controller/controldeck/ControlDeck.h
- LUS ControlDeck: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/libultraship/controller/controldeck/ControlDeck.h
- OSContPad: https://github.com/kenix3/libultraship/blob/ed401ba391fac69a6cce6da0f8f723f50173cca7/include/libultraship/libultra/controller.h
- Shipwright z64camera.h: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/z64camera.h
- Shipwright macros.h: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Anchor DummyPlayer: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
