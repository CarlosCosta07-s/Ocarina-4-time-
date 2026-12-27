# Multiplayer online

Estado: protótipo de transporte e presença online integrado ao núcleo e ao bridge Shipwright. A integração usa um cliente TCP próprio sobre SDL_net e o protocolo de salas do Anchor; não deriva da classe \`Network\` do Shipwright. A integração ainda não foi compilada dentro de um fork completo do Shipwright nem validada entre duas instâncias do jogo.

## Arquitetura

- O relay Anchor recebe a conexão, atribui um \`clientId\`, mantém os clientes organizados por sala e encaminha mensagens. Ele não executa Ocarina of Time, não simula física e não mantém o estado autoritativo da campanha.
- Cada sessão Ocarina 4 Time usa o identificador de sala \`o4t-<código>\`, isolando seus pacotes das salas comuns do Anchor.
- O host padrão configurado é \`anchor.hm64.org:43383\`; os campos de host e porta são configuráveis. A disponibilidade atual do serviço público precisa ser verificada no teste real.
- A implementação suporta um Link por instância do jogo e uma lista determinística de até quatro participantes por sala. Como o Anchor não limita o tamanho das salas, o bridge escolhe os quatro menores IDs de cliente (incluindo o próprio); clientes fora desse grupo permanecem conectados ao relay, mas não entram na sessão nem enviam snapshots. Ao ligar online, as portas locais 1–3 são reservadas imediatamente, inclusive enquanto o código ainda está sendo digitado e durante conexão/reconexão; multiplayer local misturado com jogadores online ainda não está suportado. Desativar online libera essas portas para o modo local.
- O cliente anuncia a versão de protocolo `o4t-proto-4` junto ao hash do Shipwright; cada cliente verifica a versão dos participantes antes de aceitar snapshots, impedindo que builds com formatos diferentes tentem sincronizar. O relay pode ser substituído por uma instância Anchor compatível. Não é necessário criar um servidor dedicado para cada partida.

## Configuração experimental

As CVars registradas pelo bridge são:

| CVar | Padrão / finalidade |
|---|---|
| \`gEnhancements.Ocarina4TimeEnabled\` | \`0\`; ativa o mod local |
| \`gEnhancements.Ocarina4TimeOnlineEnabled\` | \`0\`; ativa a conexão online |
| \`gEnhancements.Ocarina4TimeOnlineRoomCode\` | vazio; código compartilhado entre os participantes |
| \`gEnhancements.Ocarina4TimeOnlineHost\` | \`anchor.hm64.org\` |
| \`gEnhancements.Ocarina4TimeOnlinePort\` | \`43383\` |
| \`gEnhancements.Ocarina4TimeOnlinePlayerName\` | \`Player\` |

O mod local precisa estar ativado e todos os participantes precisam usar builds compatíveis. O painel `Network → Ocarina 4 Time` já expõe as configurações de conexão, customização visual por slot, campo de código, nome, host/porta e estado básico (offline, conectando, aguardando, pronto ou sala cheia). Quando a sessão está pronta, também mostra os participantes admitidos no roster, seus slots, nomes anunciados ao Anchor e IDs de peer. Convites, chat e mensagens de erro detalhadas ainda não estão implementados.

## Personagens modulares — sincronização pendente

O catálogo explorado nesta etapa é local ao cliente. O scanner lê nomes e membros dos recursos instalados, mas não envia os caminhos nem tenta carregá-los vindos de outro peer. A sincronização das aparências modulares continuará pendente até existir um catálogo versionado e IDs estáveis para as peças, para que os clientes possam confirmar que possuem exatamente os mesmos assets.



O núcleo já representa uma aparência como IDs de peças por slot e monta uma lista validada de fragmentos de malha a partir do catálogo local. A transmissão desses IDs e a verificação de que todos os clientes possuem o mesmo catálogo ainda não foram conectadas ao protocolo online. Não envie caminhos de recursos arbitrários recebidos pela rede para o carregador de assets: a futura mensagem deverá transportar apenas IDs validados de peças, com uma versão/assinatura de catálogo compatível entre participantes.

## Aparência dos participantes

O seletor de túnica visual do painel é independente para cada slot local. O snapshot `O4T_PLAYER_STATE` envia o estilo escolhido pelo jogador que controla o Link; os clientes remotos aplicam esse valor ao modelo recebido, sem alterar o equipamento salvo ou as regras de gameplay do remetente. O modo `Use equipped tunic` envia a túnica real que o jogo está usando. O formato JSON não mudou nesta etapa, portanto a versão do protocolo continua `o4t-proto-4`.

## Mensagens implementadas

- \`HANDSHAKE\`: entrada no relay Anchor com sala isolada e metadados do cliente.
- \`ALL_CLIENT_STATE\`: identificação da lista de participantes e atribuição dos slots remotos 1–3; os nomes são vinculados ao slot pelo `clientId`, e não pela posição no array recebido do relay.
- \`SERVER_MESSAGE\` e \`DISABLE_ANCHOR\`: avisos administrativos do Anchor; o bridge preserva a mensagem do servidor e a apresenta no painel, mesmo quando o transporte passa temporariamente ao estado não pronto.
- \`O4T_PLAYER_STATE\`: snapshot periódico próprio do mod. O relay Anchor encaminha tipos desconhecidos por broadcast para todos os outros clientes da sala, portanto um snapshot com 24 juntas é transmitido uma única vez por frame em vez de ser duplicado para cada peer.
- Cada snapshot inclui sequência (`o4tSequence`), cena (`sceneNum`), sala (`o4tRoomId`), entrada, posição/rotação (`posRot`), velocidade/direção (`o4tVelocity`/`o4tFacing`), idade do Link, 24 rotações do esqueleto, deslocamento anterior, rotação do braço superior e dados de equipamento/modelo. O relay preserva o JSON e o retransmite aos outros clientes da mesma sala.
- O bridge publica snapshots a cada dois frames de jogo (aproximadamente 30 Hz em uma execução estável a 60 Hz).
- O bridge rejeita snapshots com campos ausentes, tipos incorretos ou estados de movimento ainda não suportados; o núcleo também descarta sequências repetidas/antigas, rejeita valores numéricos fora dos limites e expira um participante após 5 segundos sem atualização.
- O ator auxiliar usa o snapshot remoto para posicionar e suavizar o avatar com amortecimento exponencial baseado no tempo decorrido, evitando que a resposta varie com a taxa de quadros. A pose esquelética recebida é aplicada diretamente, sem avançar uma animação local por cima dela; dados de equipamento e grupo de modelo também são aplicados. Em uma diferença de posição grande ou após uma pausa longa, ele reposiciona diretamente para evitar perseguir um estado antigo.

## Limites atuais — não declarar como recursos concluídos

- O fluxo de conexão, handshake, lista de participantes e envio/recepção de snapshots está codificado. O envio usa `O4T_PLAYER_STATE` em broadcast de sala. O relay Anchor encaminha qualquer tipo que não tenha `targetClientId` ou `targetTeamId` para todos os outros clientes da sala; essa rota genérica evita repetir o payload completo da pose para cada destinatário. O cliente tenta novamente com intervalo de 1 segundo, faz envio completo de mensagens TCP e limita filas/buffer. A fila de saída serializa a checagem de conexão com a limpeza da fila para impedir que snapshots de uma sessão antiga atravessem uma reconexão. A abertura TCP e a resolução DNS ainda podem ser operações bloqueantes no worker; ainda é necessário teste ponta a ponta com duas ou mais instâncias Shipwright.
- O avatar remoto já recebe pose esquelética e dados básicos de equipamento/modelo. O campo `currentTunic` também carrega a escolha visual do Link quando a customização está ativa. Efeitos de itens, mira, ações contextuais, animações de efeitos e sincronização de movimento especial ainda não estão completos.
- Agarrar/carregar/arremessar entre jogadores remotos ainda não é sincronizado. O coop local agora permite que Link também seja carregado por um secundário, mas a regra não se aplica aos peers online: o núcleo continua evitando selecionar um jogador remoto como alvo para não criar estados divergentes.
- Não há PvP online, combate sincronizado, dano, sincronização de inventário, flags da campanha, diálogos, cutscenes, salvamento ou autoridade de transição de cenas.
- A aceitação de snapshots atualmente exige que cena e sala coincidam. Transições coordenadas entre áreas ainda não foram implementadas.
- Reconexão, reconciliação de estado, interpolação temporal com buffer, previsão de movimento e tratamento de latência variável precisam de validação e trabalho adicional.
- A interface do lobby e os controles de exibição tela única/tela dividida ainda não foram conectados ao renderer. A seleção de tela que existe no núcleo não é evidência de que quatro câmeras sejam apresentadas corretamente no jogo.
- O código \`integration/shipwright\` continua experimental. É necessário compilar o fork e testar o ciclo de vida dos atores antes de distribuir builds.

## Validação disponível

O teste isolado de \`OnlineSession\` cobre códigos de sala, identidade dos peers, slots, seleção determinística dos quatro participantes, rejeição de clientes excedentes, snapshots inválidos, sequência, expiração e remoção. O teste de \`PartyRuntime\` também cobre a mesclagem de um snapshot remoto no contexto do jogador e a reserva das portas locais secundárias.

Ainda não há um resultado de build do target \`soh\`, nem teste de rede entre dois clientes neste repositório. Esses dois critérios são obrigatórios antes de anunciar o multiplayer online como funcional.
