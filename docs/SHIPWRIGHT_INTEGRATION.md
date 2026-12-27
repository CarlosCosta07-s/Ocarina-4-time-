# Integração com Shipwright

## Ciclo completo do núcleo 0.7.0

`party::PartyRuntime` agora reúne as etapas que antes precisavam ser conectadas manualmente: amostra o `LUS::ControlDeck` uma única vez por frame, processa o lobby e desconexões, traduz os inputs dos jogadores, sincroniza `PlayerContextRegistry` e atualiza os rigs de câmera.

O objeto `PartyRuntime` precisa manter sua vida útil durante a sessão local. Não o recrie dentro do callback de frame, porque ele possui histórico de borda dos botões, slots de jogadores e estado das câmeras.

Exemplo pretendido no fork:

```cpp
// Persistent state owned by the local multiplayer subsystem.
party::PartyRuntime partyRuntime;

// Called once per game frame after the platform has updated controller pads.
auto baseDeck = Ship::Context::GetRawInstance()->GetControlDeck();
auto lusDeck = std::dynamic_pointer_cast<LUS::ControlDeck>(baseDeck);
if (lusDeck != nullptr) {
    const auto frame = partyRuntime.Tick(*lusDeck, outputWidth, outputHeight, deltaSeconds);

    for (std::uint8_t playerId = 0; playerId < party::kMaxLocalPlayers; ++playerId) {
        const party::PlayerContext* context = partyRuntime.GetContexts().Get(playerId);
        if (context == nullptr) {
            continue;
        }
        // Route context->input to a cooperative actor/controller implementation.
        // The current code does not yet create or update a second Link actor.
    }
}
```

O exemplo é uma integração proposta para o fork, não uma chamada já inserida no upstream. A build independente valida `PartyRuntime` com uma implementação mock da interface `LUS::ControlDeck`; ainda falta inserir o ponto de chamada no repositório Shipwright e compilar o fork inteiro.

## O que o ciclo faz

- Faz uma única amostragem por frame e preserva as bordas de botões por porta física.
- Permite entrada por Start e remove esse evento no mesmo frame para não disparar o menu.
- Remove o jogador cuja porta desconectou e limpa somente seu contexto.
- Gera `PlayerFrameInput` para cada slot ativo, com os analógicos e eventos já normalizados.
- Atualiza os viewports de acordo com a quantidade de jogadores ativos.
- Atualiza cada câmera a partir do input e do estado do jogador correspondente.
- Mantém um proprietário para as ações globais da campanha.
- Preserva a última viewport válida se a janela for minimizada, sem interromper o processamento do lobby.

## Limite do ciclo

`PartyRuntime` é a orquestração do núcleo, não o loop completo de gameplay do Shipwright. Ele não movimenta um ator de jogo, não cria cópias de Link e não substitui todas as leituras globais de `play->state.input[0]`. O `actorToken` nos contextos é apenas uma identidade opaca. A câmera calculada ainda precisa ser aplicada a uma instância real de `Camera`, e os viewports precisam ser usados pelo renderer.

## Bloqueio estrutural do jogo

O jogador e a entrada ainda são centralizados em várias rotinas. `GET_PLAYER(play)` retorna a cabeça da lista `ACTORCAT_PLAYER`, enquanto callbacks como `play->playerInit`, `play->playerUpdate` e vários sistemas consultam estado global. `Player_Init` também prepara interfaces e estado compartilhado do jogo. Portanto, instanciar uma cópia adicional sem separar esses caminhos pode causar compartilhamento indevido de inventário, idade, efeitos, colisões, diálogo, cutscenes e salvamento.

O `DummyPlayer` do Anchor é uma referência para inicialização visual/animação de jogadores remotos, mas ele recebe estado sincronizado e não é um segundo jogador local com gameplay independente.

## Próximas etapas de integração

1. Adicionar `PartyRuntime` ao subsistema do fork e chamar `Tick()` uma única vez por frame.
2. Implementar um ator cooperativo de teste com ciclo de vida próprio, sem tocar no ator principal, começando por um personagem sem inventário nem ações globais.
3. Roteá-lo para a porta de controle de seu slot e validar movimento independente no mesmo cenário.
4. Separar colisão/atualização do segundo personagem dos caminhos globais do jogador principal.
5. Aplicar `CameraPose` a uma câmera real e testar o alvo/seguimento com duas instâncias.
6. Configurar viewport/scissor no renderizador e desenhar o mundo em duas regiões.
7. Migrar diálogos, pause, cutscenes, portas, itens únicos, checkpoints, troca de idade e save/load para uma política cooperativa explícita.
8. Só então expandir para quatro jogadores.

Não declarar multiplayer funcional até existir build integrada, atores jogáveis reais e teste manual com controles físicos.

## Testes manuais futuros

Validar floresta, interiores, cavernas, escadas, água, Epona, mira, itens, menus, diálogos, cutscenes, transições, morte/reset, troca de idade e save/load. Repetir em 1, 2, 3 e 4 jogadores e garantir que desligar o mod restaure o single-player.
