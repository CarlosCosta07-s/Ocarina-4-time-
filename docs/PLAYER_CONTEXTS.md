# Contextos independentes de jogador

O PlayerContextRegistry organiza até quatro contextos persistentes, um por jogador ativo. Cada contexto contém o ID e a porta do controle, a entrada do frame, o estado de movimento, a câmera, a viewport e um token opaco para identificar o ator associado.

## Ciclo

1. Chamar PlayerContextRegistry::Sync() uma vez depois de atualizar o lobby e amostrar PlayerFrameInput. O método preserva estado e câmera se o mesmo jogador continuar no mesmo slot e porta.
2. O adaptador do jogo associa o ator real com BindActor(playerId, token). O token deve representar a identidade do ator; não é dereferenciado nem possui o objeto.
3. Atualizar posição e orientação do estado do jogador a partir do ator verdadeiro.
4. Chamar UpdateCameras(deltaSeconds) para atualizar as câmeras independentes a partir dos analógicos direitos.
5. Obter BuildCameraPose(context.camera) para converter o rig em posição/alvo em espaço de mundo.
6. Usar context.viewport para configurar a região correspondente do renderer.

## Ações globais

CanPerformGlobalAction(playerId, action) permite apenas ao jogador ativo com menor ID assumir ações compartilhadas: pausa, diálogo, cutscene, transição de sala e salvamento. Se ele sair, a autoridade passa para o próximo jogador ativo.

Essa regra é um ponto de partida para evitar que vários jogadores acionem o mesmo evento global. Mais tarde o jogo poderá oferecer regras por tipo de evento, por exemplo, permitir que qualquer jogador peça pausa mas apenas o líder confirme transições.

## Exemplo ilustrativo no adaptador do fork

    contexts.Sync(localSession, playerInputs, outputWidth, outputHeight);
    for (std::uint8_t id = 0; id < party::kMaxLocalPlayers; ++id) {
        auto* context = contexts.Get(id);
        if (context == nullptr) continue;
        // O fork deve ligar aqui o ator real ao ID do jogador.
        // Atualize posição/orientação do estado a partir do ator.
    }
    contexts.UpdateCameras(deltaSeconds);
    if (const auto* player = contexts.Get(0)) {
        const party::CameraPose pose = party::BuildCameraPose(player->camera);
        // Aplicar pose e viewport a uma Camera/renderer real do Shipwright.
    }

## Limite

Esse registro ainda não instancia atores, não atualiza física real, não configura a câmera nativa e não chama o renderer. Ele fornece o contrato de estado necessário para escrever esse adaptador sem misturar entrada, câmera e identidade dos jogadores.
