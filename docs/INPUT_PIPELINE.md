# Ponte de entrada: quatro controles locais

## Interfaces usadas como referência

A implementação de libultraship fornece:

- `Ship::ControlDeck::GetControllerBits()`, bitmask de portas conectadas.
- `LUS::ControlDeck::GetPads()`, buffer com um estado `OSContPad` por porta.
- Campos compatíveis com `OSContPad`: `button`, `stick_x`, `stick_y`, `right_stick_x` e `right_stick_y`.

A classe `party::PadInputSampler` lê esses campos por template. A classe `party::ShipwrightInputAdapter` chama o sampler diretamente a partir de um objeto `LUS::ControlDeck`, combinando `GetPads()` com o valor apontado por `GetControllerBits()`. Também há uma sobrecarga de baixo nível para receber buffer, tamanho e ponteiro para a máscara.

O adaptador produz um snapshot por porta e calcula `pressedButtons = current & ~previous` separadamente por controle. Quando uma porta desconecta, seu histórico de botões é zerado. Ponteiro de máscara nulo equivale a nenhuma porta conectada; buffers menores que quatro entradas não são lidos além do tamanho informado.

## Lobby automático

`UpdateLocalSession()` processa os snapshots após a amostragem:

- Um controle conectado ainda não atribuído entra quando pressiona Start.
- O Start é removido dos eventos de pressionamento no frame de entrada, para não abrir o pause/menu ao mesmo tempo.
- Um jogador é removido quando sua porta deixa de aparecer no bitmask de controles conectados.
- Ao reconectar, o controle precisa pressionar Start novamente para entrar.
- A ordem de entrada define os IDs dos slots livres. O primeiro controle a entrar recebe o slot 0.

## Exemplo de ligação na camada Shipwright

O exemplo abaixo mostra a ligação do adaptador; ainda precisa ser chamado uma única vez por frame no fork do Shipwright:

```cpp
// Keep this object alive for the full local session, outside the per-frame callback.
party::ShipwrightInputAdapter shipwrightInput;

auto baseDeck = Ship::Context::GetRawInstance()->GetControlDeck();
auto lusDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseDeck);

if (lusDeck != nullptr) {
    auto rawPads = shipwrightInput.Sample(*lusDeck);
    auto sessionEvents = party::UpdateLocalSession(localSession, rawPads);
    auto playerInputs = party::ReadPlayerInputs(localSession, rawPads, inputSettings);
    // Encaminhar playerInputs[playerId] ao contexto de gameplay correspondente.
}
```

Mantenha uma instância de `ShipwrightInputAdapter` durante a sessão e não chame o sampler mais de uma vez por frame: a detecção de borda e o consumo de Start dependem da ordem de amostragem. Chame `Reset()` ao reiniciar completamente a sessão de entrada.

## Dados por jogador

Cada `PlayerFrameInput` ativo contém ID do jogador, porta, analógicos normalizados, botões segurados e eventos de pressão. Os eventos de sessão são indexados pela porta física e indicam entrada, saída ou rejeição.

- `move`: analógico esquerdo com dead zone radial.
- `look`: analógico direito com dead zone radial.
- `attackHeld` é nível contínuo; `attackPressed` é evento de borda.
- `grabPressed` e `tossPressed` só devem ser consumidos quando o modo festa estiver ligado.
- O binding de recentralização da câmera vem desativado por padrão, pois o layout lógico de `OSContPad::button` não garante um bit portátil para clique do analógico direito.

## Limite atual

Esta camada gera eventos e dados por jogador, mas ainda não cria personagens adicionais nem substitui todas as leituras globais de `play->state.input[0]`. A integração exige contexto próprio de jogador, atualização de atores e câmeras e composição no renderer.
