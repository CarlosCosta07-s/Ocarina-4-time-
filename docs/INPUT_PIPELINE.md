# Pipeline de entrada: quatro controles locais

## Interfaces do Shipwright/libultraship

O núcleo usa duas interfaces do libultraship:

- `Ship::ControlDeck::GetControllerBits()`, que aponta para a máscara de portas conectadas.
- `LUS::ControlDeck::GetPads()`, que fornece um estado `OSContPad` por porta.

Os campos consumidos são `button`, `stick_x`, `stick_y`, `right_stick_x` e `right_stick_y`. `ShipwrightInputAdapter` é template/header-only e mantém o núcleo independente dos headers de plataforma e SDL.

## Caminho recomendado: PartyRuntime

Para uso normal, mantenha uma instância de `party::PartyRuntime` durante toda a sessão e chame `Tick()` uma vez por frame:

```cpp
party::PartyRuntime partyRuntime;

// Dentro do update por frame, com o LUS::ControlDeck já atualizado:
if (lusDeck != nullptr) {
    const party::PartyFrameResult frame =
        partyRuntime.Tick(*lusDeck, outputWidth, outputHeight, deltaSeconds);
    // frame.sessionEvents informa entradas/saídas/rejeições.
    // frame.playerInputs contém os inputs individuais por playerId.
    // partyRuntime.GetContexts() expõe os contextos e câmeras atuais.
}
```

O runtime agrupa as operações que antes eram manuais: amostragem, lobby, tradução dos inputs, sincronização dos contextos, viewports e câmeras. `TickPads()` é a variante para testes e plataformas que já possuem `ControllerPadArray`.

## Lobby automático

- Um controle conectado ainda não atribuído entra quando pressiona Start.
- O Start é removido dos eventos de pressionamento no frame de entrada, para não abrir o pause/menu ao mesmo tempo.
- Um jogador é removido quando sua porta deixa de aparecer no bitmask de controles conectados.
- Ao reconectar, o controle precisa pressionar Start novamente para entrar.
- A ordem de entrada define os IDs dos slots livres. O primeiro controle a entrar recebe o slot 0.

## Dados por jogador

Cada `PlayerFrameInput` ativo contém ID do jogador, porta, analógicos normalizados, botões segurados e eventos de pressão.

- `move`: analógico esquerdo com dead zone radial.
- `look`: analógico direito com dead zone radial.
- `attackHeld` é nível contínuo; `attackPressed` é evento de borda.
- `grabPressed` e `tossPressed` só devem ser consumidos quando o modo festa estiver ligado.
- O binding de recentralização da câmera vem desativado por padrão, pois o layout lógico de `OSContPad::button` não garante um bit portátil para clique do analógico direito.

## Limites e cuidados

Mantenha a instância de `PartyRuntime` viva e não chame `Tick()` mais de uma vez por frame: o histórico de borda depende dessa ordem. `Reset()` limpa o histórico de botões, o lobby e os contextos.

O pipeline gera dados por jogador, mas não cria personagens adicionais nem substitui todas as leituras globais de `play->state.input[0]`. A integração exige atores com ciclo de vida independente, adaptação de colisão/atualização, aplicação das câmeras reais e composição no renderer. A compilação isolada do core não valida a integração completa do jogo.
