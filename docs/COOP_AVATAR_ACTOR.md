# Ator cooperativo independente

Estado: código experimental de integração adicionado em `integration/shipwright/CoopAvatarActor.cpp`, `.hpp` e `PartyRuntimeBridge.cpp`. O bridge registra o runtime no hook `OnGameFrameUpdate`, lê o `LUS::ControlDeck` e a resolução da janela do libultraship. O código dependente do engine ainda não foi compilado em um fork Shipwright nem validado em jogo; não declarar multiplayer jogável.

## Estratégia implementada

O Shipwright permite registrar um tipo de ator dinâmico por `ActorDBInit`. O arquivo de integração registra `Ocarina4Time_CoopAvatar` com ID dinâmico, categoria `ACTORCAT_NPC`, `OBJECT_GAMEPLAY_KEEP`, armazenamento `sizeof(Player)` e callbacks próprios de inicialização, destruição, atualização e desenho.

O ator auxiliar não entra na categoria `ACTORCAT_PLAYER`. Assim, a macro `GET_PLAYER(play)` continua retornando o Link original e o novo ator não substitui o jogador principal. O callback `Destroy` limpa o `actorToken` do contexto correspondente antes de o engine liberar a memória do ator; isso evita manter um endereço pendente quando um ator é removido durante uma transição. O callback de atualização também encerra o avatar se o Link principal não estiver disponível, pois `Actor_MoveXZGravity` consulta o jogador global do engine.

A inicialização visual segue o caminho restrito já usado pelo Anchor `DummyPlayer`: prepara o item vazio, define o grupo de modelo, chama `play->playerInit` e `play->func_11D54`, remove o efeito de arma que o avatar não utiliza e chama `Player_Draw` na fase de desenho. Não chama `Player_Init`, `Player_Update` ou `PlayerCall_Update`.

## Movimento

O novo módulo do núcleo `ShipwrightMovementAdapter` transforma os eixos de movimento relativos ao yaw da câmera em dois parâmetros consumidos pelo ator: `speedXZ` e `yawRadians`. O módulo limita o vetor diagonal, trata NaN/infinito e respeita deadzone e velocidade máxima.

No callback do ator, a velocidade aproxima-se do alvo com aceleração limitada por frame. Em seguida, o código chama `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`; a simulação de gravidade e a colisão com o chão/cenário continuam no Shipwright, não no simulador independente do núcleo.

O `play->playerInit` do Shipwright inicializa o esqueleto com a animação-base de espera escolhida para o `modelAnimType` do avatar. O callback avança a animação por `LinkAnimation_Update` e agora alterna entre idle, caminhada e corrida nativos conforme a velocidade do avatar, escolhe a variante pelo `modelAnimType` (normal, fighter e variantes sem arma) e usa uma transição de quatro frames (`LinkAnimation_Change`). As animações de salto, queda, aterrissagem e ações contextuais ainda não foram integradas.

## Agarrar, carregar e arremessar

O `PartyRuntime` agora consome `grabPressed` e `tossPressed` de cada porta. Ao agarrar, escolhe o jogador local elegível mais próximo dentro do alcance horizontal de 80 unidades e com diferença vertical máxima de 64 unidades, para não permitir agarrões entre pisos diferentes. O Link original (slot 0) e os avatares secundários podem ser portadores ou passageiros. O estado é guardado nos contextos: o portador mantém `carrying`, enquanto o passageiro usa `PlayerMotion::Carried` e `carriedBy`. A posição de transporte acompanha o portador com deslocamento vertical e frontal. Alcance, altura e impulsos passam por validação numérica; valores não finitos são rejeitados para evitar corromper o estado de jogo.

O arremesso gera um impulso horizontal na direção para a qual o portador está virado e um impulso vertical. O adaptador converte esses valores para a escala por frame usada pelo ator do Shipwright; depois disso, `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo` resolvem o movimento e a colisão. Ao detectar o chão, o estado volta a `Free`. O núcleo não usa seu simulador simplificado de piso para substituir colisões do cenário.

Quando o portador ou o passageiro sai da sessão, `SanitizeInteractions` remove os vínculos pendentes e libera o jogador restante. O Link original (jogador 0) e os jogadores secundários podem carregar uns aos outros no modo local. O bridge aplica o estado de passageiro ao Link por um hook `OnPlayerUpdate`, depois da atualização nativa do jogador; o ator auxiliar mantém seu próprio callback de transporte. Essa mudança foi coberta no núcleo. O ator principal salva e restaura o valor de gravidade que o engine usava antes do transporte; o hook ainda precisa ser compilado e testado no fork. Não há dano, perda de vida ou combate nesta mecânica.

## Hook do runtime

`PartyRuntimeBridge.cpp` instala um callback `GameInteractor::OnGameFrameUpdate` via `RegisterShipInitFunc`. A ativação é controlada pela CVar `gEnhancements.Ocarina4TimeEnabled` (padrão `0`, desligado). `gEnhancements.Ocarina4TimeDisplayMode` escolhe `0 = SplitScreen` e `1 = SingleScreen`. A interface visual para alterar essas opções ainda não foi implementada.

O hook obtém `LUS::ControlDeck` por `Ship::Context::GetControlDeck()`, lê os pads e a máscara de controles conectados e consulta a resolução com `GetWindow()->GetWidth()/GetHeight()`. Ele é executado no fim da atualização do jogo; o input do avatar secundário é consumido na próxima atualização de atores, com latência de até um frame.

Os IDs são fixos por porta: jogador 0 = porta 0, jogador 1 = porta 1 e assim por diante. A porta 0 é registrada automaticamente enquanto estiver conectada, sem consumir Start, pois o jogo original continua usando Start para abrir o pause do Link. Portas 1–3 entram ao pressionar Start; o evento de entrada é removido apenas dessas portas.

## Contrato de integração

O fork deve incluir `integration/shipwright` pelo `CMakeLists.txt` raiz do Shipwright, depois de `add_subdirectory(soh)`:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

O `CMakeLists.txt` desse diretório anexa o núcleo e os dois adaptadores ao target `soh`. O bridge registra e chama automaticamente `PartyRuntime::Tick()` e `CoopAvatarActor_Sync()` uma vez por frame na thread principal do jogo, pelo hook `OnGameFrameUpdate`, depois da atualização atual. Os avatares recebem o input no update de atores seguinte. O ator auxiliar é criado apenas para os jogadores secundários (IDs 1–3); o ID 0 continua sendo o Link original. Um hook `OnPlayerUpdate` separado aplica o estado de passageiro/arremesso ao Link sem substituir seu ator nativo. Para cada jogador ativo, registra o ator se necessário, cria-o ao lado do Link, entrega seu input e yaw de câmera e publica a posição/velocidade do ator no contexto do núcleo. Quando o slot deixa de estar ativo, o ator auxiliar é morto. O token de ator é desvinculado tanto no callback `Destroy` quanto nos caminhos em que o avatar não pode ser encontrado, registrado ou atualizado.

A chamada automática está implementada no `PartyRuntimeBridge.cpp`; ela só será compilada e executada depois que o diretório `integration/shipwright` for adicionado ao CMake raiz do fork, após `add_subdirectory(soh)`.

## Limitações atuais

- O ator é um avatar local auxiliar, não um segundo jogador com gameplay completo. O transporte/arremesso bilateral está conectado experimentalmente para Link e avatares secundários, mas ainda não foi validado em jogo.
- Não tem inventário, equipamentos próprios, uso de itens, mira, combate, lock-on, diálogo ou ações globais.
- Não foi adicionada colisão física entre jogadores; carregar/arremessar é uma ação de estado com posicionamento do avatar e não aplica dano.
- O código de integração usa as interfaces verificadas de ActorDB, Actor_Spawn, Player model init, Player_Draw e Actor_MoveXZGravity, mas a compilação com os headers e bibliotecas completos do Shipwright ainda precisa ser feita.
- Viewports, câmeras reais e composição do renderer ainda não estão ligados à cena.
- O código experimental não altera diretamente o executável Shipwright e não constitui um mod carregável.

## Critérios de aceitação

1. Compilar o fork com os arquivos de integração adicionados.
2. Entrar em jogo com dois controles e confirmar que o segundo avatar aparece sem substituir o Link principal.
3. Mover o segundo avatar sem mover o primeiro.
4. Confirmar colisão com o chão e paredes, inclinações e transições de sala.
5. Remover o segundo controle e verificar a destruição do ator e a liberação do contexto.
6. Desligar o modo local e confirmar que o single-player permanece inalterado.
7. Repetir em sessão de tela única e tela dividida antes de expandir para 3–4 jogadores.

## Referências upstream

- ActorDB: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/ActorDB.h
- Registro dinâmico no IvanCoop: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/ExtraModes/IvanCoop.cpp
- Inicialização/desenho de avatar no Anchor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
- Spawn: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_actor.c
- GET_PLAYER: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- PlayerCall global: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_player_call.c
