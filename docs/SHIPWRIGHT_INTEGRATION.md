# Integração com Shipwright

## Adaptador de entrada 0.6.0

O núcleo agora tem `party::ShipwrightInputAdapter`, um adaptador header-only para a API já exposta pelo libultraship. Ele aceita um `LUS::ControlDeck` diretamente: lê `GetPads()` e a máscara apontada por `GetControllerBits()`, e entrega os snapshots ao `PadInputSampler`. A classe não inclui headers de Shipwright nem SDL; isso mantém o núcleo compilável e testável fora do jogo.

Exemplo no fork, mantendo uma instância por sessão:

```cpp
party::ShipwrightInputAdapter shipwrightInput;

// Dentro do update por frame, após obter LUS::ControlDeck* lusDeck:
if (lusDeck != nullptr) {
    auto rawPads = shipwrightInput.Sample(*lusDeck);
    auto sessionEvents = party::UpdateLocalSession(localSession, rawPads);
    auto playerInputs = party::ReadPlayerInputs(localSession, rawPads, inputSettings);
    // Encaminhar playerInputs[playerId] ao contexto de gameplay correspondente.
}
```

O adaptador deve ser chamado uma vez por frame. Recriar a instância continuamente apagaria o histórico de botões e quebraria a detecção de borda. `Reset()` é reservado para reinicialização explícita do estado de entrada.

## Estado do núcleo

A versão 0.6.0 possui `ShipwrightInputAdapter` e `PlayerContextRegistry`, que mantém um contexto por slot local. Cada contexto guarda a porta de controle, entrada de frame, estado de movimento, token opaco do ator, câmera independente e viewport. O registro preserva posição/câmera se o mesmo jogador permanecer no mesmo slot e porta, e limpa o contexto após a saída.

O núcleo também escolhe um único participante ativo como proprietário das ações globais da campanha (pausa, diálogos, cutscenes, transições e salvamento). Se esse participante sair, o próximo slot ativo assume a propriedade.

## O que isso não faz ainda

O token de ator é apenas uma identidade opaca; não cria, atualiza, desenha ou destrói atores do Shipwright. BuildCameraPose() produz posição e alvo no mundo, mas ainda não escreve nas estruturas Camera reais. Viewport descreve o retângulo; ainda não configura viewport/scissor no renderer.

## Bloqueio estrutural do jogo

O jogador e a entrada ainda são centralizados em várias rotinas. GET_PLAYER(play) retorna a cabeça da lista ACTORCAT_PLAYER, enquanto callbacks como play->playerInit, play->playerUpdate e vários sistemas consultam estado global. Player_Init também prepara interfaces e estado compartilhado do jogo. Portanto, instanciar uma cópia adicional sem separar esses caminhos pode causar compartilhamento indevido de inventário, idade, efeitos, colisões, diálogo, cutscenes e salvamento.

O DummyPlayer do Anchor é uma referência para inicialização visual/animação de jogadores remotos, mas ele recebe estado sincronizado e não é um segundo jogador local com gameplay independente.

## Próximas etapas de integração

1. Ligar `ShipwrightInputAdapter` ao update por frame do fork e encaminhar seus snapshots ao `PlayerContextRegistry` (adaptador do núcleo já implementado; ponto de chamada no fork pendente).
2. Implementar um ator cooperativo de teste com ciclo de vida próprio, sem tocar no ator principal, começando por um personagem sem inventário nem ações globais.
3. Roteá-lo para uma porta de controle específica e validar movimento independente no mesmo cenário.
4. Separar colisão/atualização do segundo personagem dos caminhos globais do jogador principal.
5. Aplicar CameraPose a uma câmera real e testar o alvo/seguimento com duas instâncias.
6. Configurar viewport/scissor no renderizador e desenhar o mundo em duas regiões.
7. Migrar diálogos, pause, cutscenes, portas, itens únicos, checkpoints, troca de idade e save/load para uma política cooperativa explícita.
8. Só então expandir para quatro jogadores.

Não declarar multiplayer funcional até existir build integrada, atores jogáveis reais e teste manual com controles físicos.

## Testes manuais futuros

Validar floresta, interiores, cavernas, escadas, água, Epona, mira, itens, menus, diálogos, cutscenes, transições, morte/reset, troca de idade e save/load. Repetir em 1, 2, 3 e 4 jogadores e garantir que desligar o mod restaure o single-player.
