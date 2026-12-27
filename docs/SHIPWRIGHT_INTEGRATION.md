# Integração com Shipwright

## O que a API do upstream já oferece

A camada Ship::ControlDeck mantém portas de controle lógicas e permite obter o controlador por porta com GetControllerByPort(port). A implementação LUS::ControlDeck também expõe o buffer N64 de pads por GetPads(), com um OSContPad por porta. Isso oferece uma fonte viável para quatro controles locais.

O jogo também declara quatro câmeras (NUM_CAMS = 4) e um vetor cameraPtrs[NUM_CAMS] em PlayState. Isso é espaço reservado para múltiplas câmeras, não uma implementação pronta de tela dividida.

## O bloqueio estrutural

O jogador e a entrada ainda são centralizados em várias rotinas. A macro GET_PLAYER(play) devolve a cabeça da lista de atores da categoria ACTORCAT_PLAYER, e muitas rotinas consultam diretamente state.input[0]. A câmera e partes do HUD também assumem o jogador principal.

Criar três atores extras sem contexto de jogador faria os quatro compartilharem estado global ou faria sistemas como pausa, inventário, diálogo, cutscene, vida e progressão disputarem o mesmo jogador. Do mesmo modo, quatro retângulos de renderização não bastam se cada câmera não receber seu próprio alvo e sua própria entrada.

O sistema Anchor do upstream já cria atores auxiliares para representar jogadores remotos em sessões online. Isso é uma referência útil para animação/representação, mas não fornece por si só quatro jogadores locais: o estado vem pela rede e as rotinas de gameplay locais continuam centradas no jogador principal.

## Núcleo existente neste repositório

- LocalSession: associa portas lógicas de controle a slots locais estáveis (até quatro), trata entrada/saída e impede que uma porta seja atribuída a dois jogadores.
- NormalizeStick: dead zone radial e normalização dos analógicos.
- CameraRig: yaw, pitch, recentralização e suavização de foco independentes; uma instância deve ser mantida por jogador.
- ComputeViewports: retângulos de tela para cada jogador.
- PartyInteraction: lógica experimental para agarrar/carregar/arremessar sem dano.

Essas classes são independentes do engine e testáveis. Nenhuma delas altera diretamente PlayState, atores, câmeras reais ou o renderizador.

## Etapas de integração necessárias

1. Gerenciador de sessão no jogo: detectar quais portas estão conectadas, permitir entrar/sair e mapear cada porta para o slot de jogador.
2. Contexto de jogador: criar um objeto por jogador contendo ator, entrada, câmera, HUD e estado de interação. Não reutilizar cegamente o estado global do jogador principal.
3. Roteamento de entrada: substituir as leituras diretas de input[0] nas rotinas usadas por cada jogador por um contexto de entrada. Sistemas globais — pausa geral, cutscene, diálogo, transição e menus de inventário — devem ter regras explícitas de propriedade.
4. Atualização dos atores: atualizar cada personagem com seu próprio contexto. Colisão, alvos, dano e interação com o cenário precisam identificar qual jogador os acionou.
5. Câmeras: manter um CameraRig por jogador e conectá-lo à estrutura Camera correspondente. Cutscenes e câmeras fixas precisam de política específica: câmera compartilhada, bloqueio temporário da tela dividida ou exclusividade do jogador que iniciou o evento.
6. Renderização: para cada viewport, configurar viewport e scissor, desenhar mundo/câmera e HUD correspondente, depois compor a imagem final. Verificar efeitos de tela cheia e elementos 2D.
7. Campanha cooperativa: definir propriedade de diálogos, itens únicos, portas, puzzles, checkpoints, mudança de sala, idade de Link, morte/reset e save/load. Eventos de campanha devem ser sincronizados sem serem executados várias vezes.
8. Modo festa/PvP: integrar agarrar/arremessar à colisão real, paredes, plataformas, água e transições. A interação permanece opcional e sem dano.
9. Menus e controles: atribuição de controle, perfil moderno/clássico, layout, dead zones, sensibilidade, HUD e regras PvP por sessão.

## Ordem recomendada

- A — Sessão e entrada: validar duas portas físicas, atribuição de jogador e leitura independente do buffer de pads.
- B — Dois jogadores: primeiro protótipo com dois atores no mesmo cenário, sem campanha completa.
- C — Duas câmeras: duas câmeras verdadeiras e dois viewports, verificando HUD, pausa e cutscenes.
- D — Campanha cooperativa: resolver eventos globais, itens únicos, progressão e salvamento.
- E — Quatro jogadores: expandir atualização, câmeras, HUD e interações para três e quatro participantes.

Não declarar multiplayer funcional até existir uma build integrada e testes manuais com controles reais.

## Testes manuais necessários

Testar floresta aberta, interiores, cavernas, escadas/plataformas, água, Epona, mira, itens, pause, inventário, diálogos, cutscenes, transições de sala, morte/reset, troca de idade e save/load. Depois repetir em 1, 2, 3 e 4 jogadores e desligar o modo local para confirmar que o single-player continua intacto.
