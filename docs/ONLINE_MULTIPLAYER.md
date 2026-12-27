# Multiplayer online — núcleo de sessão

Estado: primeira camada de estado online adicionada ao núcleo. Ela não abre sockets nem torna a sessão jogável sozinha. O transporte Anchor/relay e a criação dos avatares remotos no Shipwright ainda precisam ser conectados.

## Modelo atual

\`party::OnlineSession\` gerencia a identidade de uma sala, o peer local e os assentos remotos. A primeira etapa considera um personagem por conexão de jogo, até quatro participantes no total. O modelo é independente do transporte: um adaptador de rede deverá traduzir as mensagens recebidas em \`RegisterRemotePlayer\`, \`ApplyRemoteSnapshot\`, \`RemoveRemotePlayer\` e \`ExpireRemotePlayers\`.

\`\`\`cpp
party::OnlineSession online;

online.OpenRoom("ABCD-1234", localPeerId, 0);
online.RegisterRemotePlayer(1, remotePeerId);

party::OnlinePlayerSnapshot snapshot{};
snapshot.peerId = remotePeerId;
snapshot.playerId = 1;
snapshot.sequence = 1;
snapshot.sceneId = currentScene;
snapshot.roomId = currentRoom;
snapshot.entranceIndex = currentEntrance;
snapshot.player.position = {x, y, z};
snapshot.player.facingX = facingX;
snapshot.player.facingZ = facingZ;

online.ApplyRemoteSnapshot(snapshot, monotonicTimeMs);
\`\`\`

## Regras de segurança e consistência

- Códigos de sala aceitam de 4 a 32 caracteres ASCII: letras, números, \`-\` e \`_\`.
- IDs de peer zero são reservados e rejeitados; IDs de jogador devem estar no intervalo de 0 a 3.
- O slot local não pode ser registrado novamente como remoto, nem um peer pode ocupar dois slots nesta versão.
- Cada snapshot é validado antes de atualizar o estado: coordenadas, velocidades e orientação devem ser finitas e limitadas; estados de movimento e vínculos de carregar/arremessar precisam ser coerentes.
- A sequência é de 32 bits e compara corretamente a volta de \`0xFFFFFFFF\` para \`0\`, desde que a janela de pacotes não alcance metade do espaço de sequência.
- Snapshots repetidos ou antigos não sobrescrevem estados mais recentes.
- Participantes sem snapshot novo por 5 segundos são expirados por padrão. O adaptador deve chamar \`ExpireRemotePlayers()\` no thread principal e remover os atores correspondentes.
- O tempo recebido deve ser monotônico, não o relógio civil do sistema.

## Integração com PartyRuntime

\`PartyRuntime\` é dono da instância \`OnlineSession\`, acessível por \`GetOnlineSession()\`. \`Reset()\` fecha a sala e limpa todos os peers junto com o restante do runtime. O registro de peers e o estado remoto ainda não entram em \`PlayerContextRegistry\`; isso será feito na próxima etapa, junto com o adaptador de transporte, para evitar que os quatro slots locais atuais sejam sobrescritos por dados da rede.

## Transporte planejado

O caminho escolhido é abrir uma conexão de relay por sala usando um identificador de sala isolado (\`o4t-<código>\`), reaproveitando o serviço Anchor compatível com Shipwright. O relay deve encaminhar apenas mensagens; a simulação, as colisões e as interações continuam sendo responsabilidade dos clientes. Mensagens de estado devem ser pequenas e frequentes; comandos importantes (entrada, saída, agarrar, carregar e arremessar) devem possuir validação e sequência próprias.

## Limitações desta etapa

- Ainda não há conexão TCP, descoberta de sala, convite por código ou UI online.
- O servidor relay não foi conectado e não foi validada compatibilidade de rede ponta a ponta.
- Os avatares remotos ainda não são criados pelo \`CoopAvatarActor\`.
- A sincronização de campanha, transições de cena, interações autoritativas e reconexão ainda não estão implementadas.
