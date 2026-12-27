# Integração com Shipwright

## Limite da implementação atual

O núcleo em `src/` é C++17 independente e pode ser compilado/testado sem o Shipwright. Ele ainda **não é um mod carregável**. A pasta `mods` do jogo é voltada a assets; novos jogadores, entradas independentes e câmeras divididas exigem integração de código C++ e uma compilação do executável.

O repositório oficial já contém:
- O sistema Anchor e atores auxiliares para jogadores remotos.
- Atualizações de estado de jogadores e opções de PvP online.
- A camada C++ de enhancements e o sistema GameInteractor.
- Mapeamento configurável de controles.

Esses recursos são referências de implementação, mas Anchor não equivale a multiplayer local: o jogo ainda possui um caminho central de jogador local, e o renderizador precisa desenhar cada câmera em uma região distinta.

## Trabalho necessário

1. **Gerenciador de sessão local:** slots de 1–4 controles, IDs estáveis, entrada/saída e reconexão.
2. **Entrada por jogador:** deixar de assumir que todos os comandos vêm de `state.input[0]`; cada jogador local precisa ter contexto de entrada próprio.
3. **Atores locais:** criar até quatro instâncias jogáveis no mesmo mundo, sem duplicar indevidamente sistemas globais de save/eventos.
4. **Câmeras independentes:** uma câmera por jogador; o modo single-player deve continuar usando o caminho atual.
5. **Renderização:** definir viewport e scissor por jogador, limpar cada região e compor os HUDs. A função `ComputeViewports` deste repositório fornece apenas os retângulos; não modifica o renderer.
6. **Interações físicas:** adaptar agarrar/carregar/arremessar ao sistema real de colisão, chão, paredes e transições. O protótipo usa um plano de chão simplificado para teste, não colisão do jogo.
7. **Campanha cooperativa:** definir quem aciona diálogos, cutscenes, portas, itens únicos, transições de sala, checkpoints e gravação. Eventos globais não podem ser executados quatro vezes.
8. **Menu de opções:** quantidade de jogadores, layout, atribuição de controles, sensibilidade de câmera, perfil clássico/moderno e regras PvP.
9. **Validação manual:** testar interiores, áreas abertas, cavernas, cutscenes, pause, morte/reset, cavalgar, minigames, troca de idade, save/load e compatibilidade com modos adicionais.

## Ordem recomendada

- **A — Controles modernos:** implementar o novo perfil no jogador existente e manter o perfil clássico.
- **B — Dupla local:** dois jogadores, duas câmeras e interação física no mesmo cenário.
- **C — 3–4 jogadores:** layouts, HUDs, atribuição de controle e perfil de desempenho.
- **D — Campanha:** eventos únicos, cutscenes, inventários, save/load e progressão compartilhada.

Não declarar cooperação de campanha ou quatro jogadores funcionando até esses caminhos serem integrados, compilados e testados em uma build real.

## Fontes do upstream

- https://github.com/HarbourMasters/Shipwright
- https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md
- https://github.com/HarbourMasters/Shipwright/blob/develop/AGENTS.md
