# Ponte de entrada: quatro controles locais

## Interface do upstream usada como referência

A implementação atual do libultraship fornece:

- `Ship::ControlDeck::GetControllerBits()`, que retorna o bitmask de portas conectadas.
- `LUS::ControlDeck::GetPads()`, que retorna o buffer com os estados `OSContPad`.
- O tipo `OSContPad` expõe `button`, `stick_x`, `stick_y`, `right_stick_x` e `right_stick_y`.

A classe `party::PadInputSampler` usa um template sobre esses campos, evitando que o núcleo independente precise incluir cabeçalhos internos do Shipwright. Ela calcula o pressionamento por borda (`pressedButtons = current & ~previous`) separadamente para cada porta. Ao desconectar uma porta, o histórico dela é zerado para que uma reconexão não herde botões presos.

## Exemplo de uso na camada Shipwright

O código abaixo mostra a ligação pretendida; ainda precisa ser chamado pelo ponto de atualização apropriado no fork do Shipwright:

```cpp
auto baseDeck = Ship::Context::GetRawInstance()->GetControlDeck();
auto lusDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseDeck);

if (lusDeck != nullptr && baseDeck->GetControllerBits() != nullptr) {
    const auto rawPads = padSampler.Sample(
        lusDeck->GetPads(),
        party::kMaxControllerPorts,
        *baseDeck->GetControllerBits()
    );
    const auto playerInputs = party::ReadPlayerInputs(localSession, rawPads, inputSettings);
    // Encaminhar playerInputs[playerId] ao contexto de gameplay daquele jogador.
}
```

O exemplo não deve ser chamado em paralelo nem em mais de um ponto por frame: a detecção de borda depende de uma única amostragem consistente por frame.

## Contrato dos dados

Cada slot ativo recebe `PlayerFrameInput` com ID estável, porta física, movimento, câmera, botões segurados e eventos de pressão. Slots inativos ou com controle desconectado recebem `active = false`.

- `move` usa o analógico esquerdo e dead zone radial.
- `look` usa o analógico direito e dead zone radial.
- `attackHeld` é nível de botão; `attackPressed` é evento de borda.
- `grabPressed` e `tossPressed` são ações do modo festa e só devem ser consumidas quando este modo estiver habilitado.
- A recentralização vem desabilitada por padrão porque o layout N64 de `OSContPad::button` não garante um bit portátil para clique do analógico direito.

## Limite atual

Esta ponte gera dados separados; ela não cria atores adicionais nem substitui automaticamente as leituras globais de `play->state.input[0]` existentes no jogo. A integração ainda precisa introduzir contexto de jogador, atualização de atores/câmeras e composição de renderização.
