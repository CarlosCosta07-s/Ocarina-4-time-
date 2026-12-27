# Movimento local independente (núcleo experimental)

A versão 0.9.0 adiciona `UpdatePlayerMovement`, um simulador simples de locomoção para validar os contextos locais antes de conectá-los a atores reais do Shipwright.

## Comportamento

- Cada chamada atualiza somente o `PlayerState` e o `PlayerFrameInput` fornecidos.
- A direção do analógico esquerdo é relativa ao yaw da câmera.
- Aceleração e desaceleração são suavizadas, com velocidade máxima configurável.
- A orientação do personagem acompanha a última direção de movimento válida.
- `deltaSeconds` é limitado a 50 ms e valores não finitos são neutralizados.
- Estados `Carried` e `Airborne` não são alterados: carregamento e arremesso continuam sob responsabilidade de `PartyInteraction`.

## Uso

```cpp
party::UpdatePlayerMovement(
    context.player,
    context.input,
    context.camera.yaw,
    deltaSeconds);
```

O integrador deve chamar isso apenas para o simulador/ator de teste. Não deve ser aplicado simultaneamente ao `Player` original do Shipwright: a física nativa do jogo já atualiza esse ator. A função não faz colisão com cenário, gravidade, animação, escalada, natação, interação com objetos ou sincronização com `Actor` do Shipwright. Portanto, ela ainda não representa movimento de Link dentro do jogo.

## Ajustes

`PlayerMovementSettings` permite configurar velocidade máxima, aceleração, desaceleração e deadzone para atualização de direção. O padrão é independente de frame rate e adequado apenas como base de prototipagem; a integração final deverá usar a escala de movimento e a física nativas do jogo.
