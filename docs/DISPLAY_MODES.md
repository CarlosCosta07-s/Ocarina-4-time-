# Modos de tela

A partir da versão 0.8.0, o núcleo aceita duas apresentações para a sessão multiplayer local. A seleção é feita através de `PartyRuntime::SetDisplayMode()` e pode ser consultada com `GetDisplayMode()`.

## Tela única compartilhada

`DisplayMode::SingleScreen` mantém uma única área de renderização para todos os jogadores. Cada jogador continua com seu próprio `PlayerContext`, input, porta de controle e estado. O runtime não funde controles nem transforma o multiplayer em um único jogador.

O runtime calcula uma câmera compartilhada:

- O foco acompanha a posição média dos jogadores ativos.
- A distância aumenta com a separação entre os personagens, para tentar mantê-los no mesmo enquadramento.
- O jogador ativo com menor ID controla a rotação pelo analógico direito e o comando de recentralização.
- O enquadramento tem distância máxima; se os jogadores se afastarem demais, a câmera não consegue garantir que todos permaneçam visíveis.

O resultado de `PartyRuntime::Tick()` informa `sharedCameraActive`, `sharedViewport` e `sharedCameraPose`. O renderer deve usar essa câmera e desenhar o mundo compartilhado uma única vez, incluindo todos os personagens locais.

## Tela dividida

`DisplayMode::SplitScreen` mantém uma viewport e um rig de câmera por jogador. Para dois jogadores, o layout pode ser lado a lado ou empilhado. Para três ou quatro, são usados os layouts de mosaico do núcleo.

## Alteração em runtime

```cpp
runtime.SetDisplayMode(party::DisplayMode::SingleScreen);
// Mais tarde, sem reiniciar a sessão:
runtime.SetDisplayMode(party::DisplayMode::SplitScreen);
```

O modo passa a valer no próximo `Tick()`. As câmeras individuais continuam sendo atualizadas durante o modo de tela única, de modo que a volta para tela dividida não exige recriar os jogadores nem limpar suas entradas.

## Integração pendente

O núcleo e sua API de escolha estão implementados e testados. Ainda falta criar as opções visuais no menu de configurações do Shipwright, guardar a preferência no sistema de configuração do jogo e adaptar o renderer para interpretar `sharedCameraPose` e `sharedViewport`. Até essas etapas serem integradas e testadas no jogo, não há uma opção clicável dentro do executável.
