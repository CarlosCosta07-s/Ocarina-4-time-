# PartyRuntime

`party::PartyRuntime` é o ponto único de entrada do núcleo para processar um frame de multiplayer local. A partir da versão 0.8.0, ele também mantém a escolha de apresentação entre tela única e tela dividida. Na versão 0.12.0, passou a processar as ações de agarrar/carregar/arremessar a partir dos botões individuais. Na versão 0.12.1, o alvo precisa estar dentro do alcance horizontal de 80 unidades e a diferença vertical não pode exceder 64 unidades.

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
5. Processamento de agarrar/arremessar, escolha do alvo elegível mais próximo dentro dos limites horizontal/vertical, atualização do passageiro e saneamento de vínculos inválidos. Todos os jogadores locais podem ser passageiros, inclusive o Link original na porta 0.
6. Atualização dos rigs de câmera individuais e, quando necessário, da câmera compartilhada.
7. Retorno dos eventos de sessão, inputs, quantidade de jogadores e proprietário das ações globais.

`TickPads()` oferece o mesmo fluxo para plataformas ou testes que já tenham snapshots em `ControllerPadArray`. Quando `SetOnlineControlsReserved(true)` está ativo, os pads 1–3 são ignorados desde o momento em que online é selecionado, mesmo antes de o código de sala estar válido ou de a sessão online existir; o slot 0 continua sendo Link. Desativar a reserva devolve os três pads ao lobby local.

## Escolha do modo de tela

A interface de configuração deve chamar `SetDisplayMode()`:

```cpp
runtime.SetDisplayMode(party::DisplayMode::SingleScreen);
// ou
runtime.SetDisplayMode(party::DisplayMode::SplitScreen);
```

`GetDisplayMode()` permite preencher a opção selecionada quando o menu abrir. A troca vale no próximo `Tick()` e não remove nem reassocia jogadores.

- `SplitScreen`: cada jogador recebe seu viewport e seu rig de câmera, com layout de dois jogadores lado a lado ou empilhado; três e quatro jogadores usam os layouts já existentes.
- `SingleScreen`: todos os contextos recebem o mesmo viewport completo. O runtime fornece `sharedCameraPose` e `sharedViewport` no resultado do frame; o renderer deve desenhar a cena compartilhada uma vez, incluindo todos os personagens locais, em vez de repetir uma cena por jogador.

Na tela única, o foco da câmera é o centro médio dos jogadores e a distância aumenta conforme a separação entre eles. O jogador ativo com menor ID (normalmente o primeiro que entrou) controla a rotação da câmera pelo analógico direito. Os outros jogadores continuam controlando seus personagens normalmente. A distância máxima da câmera é limitada; separações extremas podem tirar um personagem do enquadramento.

A API de seleção está implementada no núcleo. O item visual no menu de configurações e a gravação da preferência na configuração do Shipwright ainda dependem da integração no fork.

## Estado e reinício

`GetSession()` e `GetContexts()` expõem as estruturas atuais para o adaptador de gameplay. `Reset()` limpa o histórico de botões, o lobby e todos os contextos. Para iniciar uma nova sessão depois de `Reset()`, os controles devem pressionar Start novamente.

## Contrato e limites

- `Tick()` deve ser chamado uma vez por frame; chamadas duplicadas no mesmo frame fazem a detecção de borda avançar duas vezes.
- O objeto `PartyRuntime` deve persistir entre frames.
- A saída de janela minimizada preserva o último viewport válido, mas não suspende lobby, inputs ou câmeras.
- Valores não finitos de alcance, deslocamento ou impulso são rejeitados; tempos não finitos não avançam a simulação isolada.
- O runtime processa somente o estado lógico de agarrar/carregar/arremessar. O adaptador aplica o posicionamento e o impulso aos avatares secundários; um hook pós-atualização aplica os mesmos estados ao ator original de Link quando ele é carregado/arremessado. A gravidade e a colisão durante o voo continuam sob responsabilidade do engine.
- O runtime não cria atores do Shipwright nem aplica câmera ao renderer. Essas são etapas de integração posteriores.
