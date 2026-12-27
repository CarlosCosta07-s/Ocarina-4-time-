# PartyRuntime

`party::PartyRuntime` é o ponto único de entrada do núcleo para processar um frame de multiplayer local.

## Uso com Shipwright

Mantenha uma instância enquanto a sessão estiver ativa e chame `Tick()` uma única vez por frame:

```cpp
party::PartyRuntime runtime;

// Dentro do update do jogo:
const party::PartyFrameResult frame =
    runtime.Tick(*lusControlDeck, outputWidth, outputHeight, deltaSeconds);
```

O adaptador lê `GetPads()` e `GetControllerBits()` do ControlDeck. O núcleo permanece sem dependência direta de headers de Shipwright/libultraship, permitindo testes independentes.

## Ordem do frame

1. Snapshot dos quatro pads e detecção de borda dos botões.
2. Entrada de novos jogadores por Start e remoção de portas desconectadas.
3. Conversão dos snapshots em `PlayerFrameInput` por slot.
4. Sincronização de `PlayerContextRegistry` e viewports.
5. Atualização dos rigs de câmera individuais.
6. Retorno dos eventos de sessão, inputs, quantidade de jogadores e proprietário das ações globais.

`TickPads()` oferece o mesmo fluxo para plataformas ou testes que já tenham snapshots em `ControllerPadArray`.

## Estado e reinício

`GetSession()` e `GetContexts()` expõem as estruturas atuais para o adaptador de gameplay. `Reset()` limpa o histórico de botões, o lobby e todos os contextos. Para iniciar uma nova sessão depois de `Reset()`, os controles devem pressionar Start novamente.

## Contrato e limites

- `Tick()` deve ser chamado uma vez por frame; chamadas duplicadas no mesmo frame fazem a detecção de borda avançar duas vezes.
- O objeto `PartyRuntime` deve persistir entre frames.
- A saída de janela minimizada preserva o último viewport válido, mas não suspende lobby, inputs ou câmeras.
- O runtime não cria atores do Shipwright, não aplica câmera ao renderer e não executa movimento de personagem. Essas são etapas de integração posteriores.
