# Ator cooperativo independente

Estado: código experimental de integração adicionado em `integration/shipwright/CoopAvatarActor.cpp` e `.hpp`. O núcleo independente inclui um adaptador testável de movimento. O código dependente do engine ainda não foi compilado em um fork Shipwright nem validado em jogo; não declarar multiplayer jogável.

## Estratégia implementada

O Shipwright permite registrar um tipo de ator dinâmico por `ActorDBInit`. O arquivo de integração registra `Ocarina4Time_CoopAvatar` com ID dinâmico, categoria `ACTORCAT_NPC`, `OBJECT_GAMEPLAY_KEEP`, armazenamento `sizeof(Player)` e callbacks próprios de inicialização, destruição, atualização e desenho.

O ator auxiliar não entra na categoria `ACTORCAT_PLAYER`. Assim, a macro `GET_PLAYER(play)` continua retornando o Link original e o novo ator não substitui o jogador principal.

A inicialização visual segue o caminho restrito já usado pelo Anchor `DummyPlayer`: prepara o item vazio, define o grupo de modelo, chama `play->playerInit` e `play->func_11D54`, remove o efeito de arma que o avatar não utiliza e chama `Player_Draw` na fase de desenho. Não chama `Player_Init`, `Player_Update` ou `PlayerCall_Update`.

## Movimento

O novo módulo do núcleo `ShipwrightMovementAdapter` transforma os eixos de movimento relativos ao yaw da câmera em dois parâmetros consumidos pelo ator: `speedXZ` e `yawRadians`. O módulo limita o vetor diagonal, trata NaN/infinito e respeita deadzone e velocidade máxima.

No callback do ator, a velocidade aproxima-se do alvo com aceleração limitada por frame. Em seguida, o código chama `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`; a simulação de gravidade e a colisão com o chão/cenário continuam no Shipwright, não no simulador independente do núcleo.

A animação atual avança por `SkelAnime_Update` e usa o modelo Player inicializado. Ainda não há transições completas entre idle, corrida, salto e ações contextuais.

## Contrato de integração

O fork deve incluir os dois arquivos de `integration/shipwright` no target de código C++ do Shipwright e chamar:

```cpp
Ocarina4Time::CoopAvatarActor_Sync(play, partyRuntime);
```

A chamada deve ocorrer uma vez por frame na thread principal do jogo, depois de `PartyRuntime::Tick()` produzir os contextos atuais e antes da próxima atualização dos atores. Ela gerencia somente jogadores secundários (IDs 1–3). O ID 0 continua sendo o Link original. Para cada jogador ativo, registra o ator se necessário, cria-o ao lado do Link, entrega seu input e yaw de câmera e publica a posição/velocidade do ator no contexto do núcleo. Quando o slot deixa de estar ativo, o ator auxiliar é morto.

O repositório principal ainda não contém um ponto de chamada automático dentro do loop do Shipwright.

## Limitações atuais

- O ator é um avatar local auxiliar, não um segundo jogador com gameplay completo.
- Não tem inventário, equipamentos próprios, uso de itens, mira, combate, lock-on, diálogo ou ações globais.
- Não foi adicionada colisão entre jogadores nem interação física PvP no engine.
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
