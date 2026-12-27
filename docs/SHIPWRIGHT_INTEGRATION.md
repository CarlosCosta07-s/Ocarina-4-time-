# Integração com Shipwright

## Ponte de entrada e lobby disponível

A versão 0.4.0 lê as quatro portas do libultraship, detecta pressionamentos por borda, permite entrar com Start e remove jogadores quando o controle desconecta. A ponte cria um `PlayerFrameInput` independente por slot. Veja [INPUT_PIPELINE.md](INPUT_PIPELINE.md).

## Bloqueio estrutural do jogo

O jogador e a entrada ainda são centralizados em várias rotinas. A macro `GET_PLAYER(play)` devolve a cabeça da lista `ACTORCAT_PLAYER`, e muitas rotinas consultam diretamente `state.input[0]`. Sistemas globais como inventário, diálogo, pause, cutscene, transição de sala, flags e salvamento também precisam de regras de propriedade para cooperação.

Criar três atores extras sem contexto de jogador faria personagens compartilharem estado global ou disputarem sistemas que foram projetados para Link único. A ponte de input não resolve isso sozinha.

## Fases restantes

1. **Integração de entrada:** amostrar o ControlDeck uma vez por frame e encaminhar cada PlayerFrameInput ao contexto correspondente.
2. **Contexto de jogador:** criar um objeto por jogador contendo ator, entrada, câmera, HUD e estado de interação.
3. **Primeiro protótipo de dois personagens:** criar dois Links jogáveis no mesmo cenário, com update e colisão independentes, antes de ativar split-screen.
4. **Câmeras:** usar câmeras próprias, com regras para câmeras fixas e cutscenes.
5. **Renderização:** configurar viewport/scissor, desenhar mundo por jogador e compor HUDs.
6. **Campanha:** sincronizar diálogos, itens únicos, puzzles, portas, checkpoints, troca de idade e save/load sem duplicar eventos globais.
7. **Modo festa/PvP:** conectar agarrar/arremessar à colisão real, paredes, plataformas, água e transições. A interação permanece opcional e sem dano.
8. **Menu:** configurar jogadores, controles, layout, perfis moderno/clássico, dead zones e regras da sessão.

## Ordem recomendada

- A — Validar a entrada com dois controles e eventos de lobby separados por slot.
- B — Construir dois contextos locais de personagem sem split-screen.
- C — Ligar duas câmeras e duas regiões de renderização.
- D — Resolver campanha cooperativa e eventos globais.
- E — Expandir para três e quatro jogadores.

Não declarar multiplayer funcional até existir uma build integrada com dois ou mais controles físicos, câmera real e teste manual dentro do jogo.
