# Ator cooperativo independente

Estado: investigação técnica concluída; implementação dentro do fork Shipwright ainda pendente. Esta nota descreve APIs verificadas no upstream e uma arquitetura para o primeiro avatar local adicional. Não declara que já existe um segundo Link jogável.

## O que foi confirmado no upstream

O Shipwright tem um registro dinâmico de atores em ActorDB. ActorDBInit permite declarar nome, categoria, flags, objectId, tamanho da instância e callbacks de inicialização, destruição, atualização e desenho. ActorDB::Instance->AddEntry(entry) registra a entrada e devolve seu ID; Actor_Spawn consulta essa entrada, aloca instanceSize, copia os callbacks para o ator e chama Actor_Init.

O próprio IvanCoop.cpp usa esse caminho: registra um ator customizado com ActorDBInit e o cria por Actor_Spawn. Isso confirma uma forma suportada pelo upstream de registrar um tipo de ator sem alterar a tabela estática de atores.

Há uma segunda referência útil em soh/soh/Network/Anchor/DummyPlayer.cpp. DummyPlayer usa armazenamento do tamanho de Player, prepara o modelo por Player_UseItem, Player_SetModelGroup, play->playerInit e play->func_11D54, e reutiliza Player_Draw para desenhar o modelo. Seu callback de atualização, entretanto, aplica poses e animações recebidas pela rede. Ele não implementa controle local independente.

A macro GET_PLAYER(play) retorna somente o primeiro ator da lista ACTORCAT_PLAYER. Os callbacks PlayerCall_Init/Destroy/Update/Draw também encaminham para ponteiros globais do overlay de Link. Logo, um avatar adicional não deve ser registrado como um segundo jogador normal em ACTORCAT_PLAYER nem executar PlayerCall_Update.

## Arquitetura proposta para o primeiro avatar local

1. Registrar um ator com ID dinâmico via ActorDBInit, categoria ACTORCAT_NPC, objectId OBJECT_GAMEPLAY_KEEP, instanceSize sizeof(Player) e callbacks próprios. A categoria NPC impede que GET_PLAYER(play) passe a tratar o avatar cooperativo como o Link principal.
2. Usar a estrutura Player somente como armazenamento compatível com as rotinas de modelo, esqueleto, animação e desenho que o upstream já reutiliza em DummyPlayer. O avatar terá identidade e callbacks de ator próprios.
3. Guardar o playerId no campo params do ator e fornecer a entrada do jogador por uma ponte executada na thread do jogo. A origem será o PlayerFrameInput produzido pelo PartyRuntime.
4. Implementar o primeiro update como locomoção isolada: direção relativa à câmera, aceleração, movimento do ator, checagem de chão/parede e sincronização de animação. Não chamar Player_Update nem executar a física do Link principal no mesmo objeto.
5. Reutilizar Player_Draw de forma controlada, preservando e restaurando os poucos valores globais necessários durante o desenho, seguindo a precaução usada por DummyPlayer.
6. No callback de destruição, limpar colisores, efeitos e vínculos do jogador. Desconexão e troca de cena precisam remover o avatar sem deixar ponteiros pendurados.
7. Só depois de validar o movimento independente, integrar o ator à câmera e ao renderizador de tela única/tela dividida.

## Limites deliberados do primeiro marco

O primeiro avatar não terá inventário próprio, itens, mira, combate completo, diálogo, pausa, cutscenes, portas, transições de sala ou salvamento independentes. Essas partes dependem de rotinas que consultam GET_PLAYER(play), state.input[0] e gSaveContext. Habilitá-las antes da separação desses estados criaria conflitos com o jogador principal.

Também não se deve chamar Player_Init diretamente para o segundo ator. O caminho de inicialização visual observado no DummyPlayer é mais restrito e exige cuidado com linkAge, itens equipados e os callbacks de PlayState.

## Critérios de aceitação antes de chamar o avatar de jogável

- O segundo ator aparece na mesma cena sem substituir o Link principal.
- O segundo controle movimenta somente o segundo ator.
- O movimento respeita chão, paredes e limites do cenário.
- O desenho e a animação do segundo ator não alteram a idade, o equipamento ou o modelo do jogador principal após o callback.
- Desconectar o controle ou encerrar a sessão remove o ator e seus recursos.
- O Link principal continua funcional quando o modo cooperativo está desligado.
- O fork Shipwright compila e o teste é repetido em jogo real.

Até esses critérios serem atendidos, a funcionalidade permanece classificada como integração em desenvolvimento, e não como multiplayer jogável.

## Referências upstream verificadas

- ActorDB: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/ActorDB.h
- Registro dinâmico de ator no IvanCoop: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/ExtraModes/IvanCoop.cpp
- Avatar visual de rede no Anchor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
- Interceptação do ator Player no Anchor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/HookHandlers.cpp
- Spawn e registro de callbacks: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_actor.c
- Lista de atores e GET_PLAYER: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Despacho global do jogador: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_player_call.c
