# Integração com Shipwright


## Painel de configuração

`integration/shipwright/PartyMenu.cpp` registra `Network → Ocarina 4 Time` usando `RegisterMenuInitFunc`. O painel permite ligar/desligar o runtime, escolher tela dividida ou tela única, configurar host/porta/nome/código de sala, customizar a túnica visual de cada jogador e consultar o estado da conexão Anchor. Ativar online também ativa o runtime principal; desativá-lo desliga a solicitação online. A interface salva as CVars e usa os mesmos campos experimentais documentados em `ONLINE_MULTIPLAYER.md`.

## Customização de aparência

O painel possui uma seção `Character customization` com um seletor independente de túnica para cada slot: usar a túnica equipada, Kokiri (verde), Goron (vermelha) ou Zora (azul). A opção mestre `Ocarina4TimeCustomizationEnabled` ativa a aparência customizada; `Ocarina4TimePlayer1Tunic` até `Ocarina4TimePlayer4Tunic` guardam a seleção de cada jogador. O valor `-1` mantém a túnica equipada.

A aplicação é limitada ao ciclo de renderização: `OnPlayDrawBegin` salva temporariamente o campo visual `Player::currentTunic` e aplica o estilo selecionado antes do desenho; `OnPlayDrawEnd` restaura o valor original. `OnPlayDestroy` limpa os ponteiros temporários durante a troca/saída de cena. Dessa forma, o customizador não altera o inventário, o equipamento salvo nem as regras de proteção do jogo. Os slots 2–4 só têm efeito quando seus avatares locais existem. No online, o snapshot transmite a escolha visual do Link local para que os demais clientes usem a mesma aparência.

## Montagem modular de personagem

O núcleo independente agora possui `CharacterPartCatalog` e `CharacterAppearance` em `include/party/CharacterCustomization.hpp`. O modelo-base continua sendo o esqueleto do Link; a aparência seleciona peças em 18 slots (cabeça, cabelo, rosto, capacete, torso, cintura, ombros, braços, mãos, pernas, pés e acessórios). Uma definição de peça pode conter vários fragmentos de malha provenientes de membros diferentes de um esqueleto doador.

Cada fragmento registra o caminho do esqueleto de origem, o índice do membro de origem, o ponto de encaixe no rig do Link, bounds de origem/destino, âncoras e correção de rotação. `ComputeCharacterFitTransform` calcula escala uniforme sem distorcer as proporções, aplica a rotação aos oito cantos dos bounds, limita a escala pelas margens em torno da âncora de destino e alinha a âncora de origem já rotacionada. As definições declaram compatibilidade com Link criança, adulto ou ambos. A montagem é validada antes de ser entregue ao adaptador para impedir IDs desconhecidos, slots incompatíveis e peças inadequadas à idade selecionada.

**Estado real:** o catálogo, o validador e o cálculo de encaixe já existem no núcleo e têm testes automatizados. Ainda não há um catálogo preenchido com todos os modelos de Ocarina of Time, descoberta visual de peças, extração automática de bounds, editor no menu ou substituição de malhas durante o desenho de Link. Portanto, a montagem 3D completa ainda não está implementada. O próximo passo é o scanner de recursos e um adaptador de renderização que substitua membros do esqueleto sem perder a hierarquia e as animações originais.

## Explorador de modelos 3D

O menu agora inclui `3D model asset explorer`. A varredura é manual para não causar uma pausa inesperada na inicialização. O scanner enumera `objects/*` e `alt/objects/*` através de `ResourceMgr_ListFiles`, filtra os caminhos que seguem a convenção `g<Name>Skel` e confirma o tipo de recurso `SOH_Skeleton` antes de abrir os membros. Também registra recursos `Fast::ResourceType::DisplayList` cujos nomes terminam em `DL` ou `DList`, incluindo a pasta de objeto, número de comandos e marcação de asset customizado. A varredura cruza os caminhos encontrados nos membros dos esqueletos e marca quais display lists já pertencem a um rig, deixando os recursos não referenciados como candidatos avulsos para inspeção. As variantes originais e `alt/` são mantidas como caminhos distintos.

Para cada esqueleto aceito, o resultado registra caminho do recurso, tipo de rig (Normal/Flex/Curve), número de membros, e para cada membro o índice usado pelos callbacks de desenho (base zero + 1), tipo (Standard/LOD/Skin/Curve), posição de articulação e caminhos das display lists principal/secundária. Só membros Standard e LOD com display list são oferecidos como doadores rígidos imediatos. Membros Curve e Skinned são listados como geometria especial porque exigem processamento de hierarquia/deformação por vértices.

**Limites:** a lista não é um catálogo visual de todos os objetos 3D, não extrai thumbnails nem bounds de vértices e não instancia peças no personagem. Uma display list avulsa pode pertencer a um esqueleto, cenário ou efeito; a descoberta não a classifica automaticamente como parte de corpo. Assets que não seguem as convenções de nome podem não aparecer. Os caminhos encontrados servem de base para o próximo adaptador de geometria; a seleção de uma peça ainda não altera o modelo de Link.

## Estado da integração 0.12.1

O núcleo C++17 já contém lobby, associação de controles, contextos de jogador, poses de câmera e seleção entre tela única ou tela dividida. A integração experimental com o engine agora está em `integration/shipwright` e possui cinco partes:

- `CoopAvatarActor.cpp/.hpp`: registra um ator auxiliar na categoria `ACTORCAT_NPC`, usando armazenamento `sizeof(Player)` e callbacks próprios. Não executa `Player_Update`; `GET_PLAYER(play)` continua encontrando o Link principal.
- `PartyRuntimeBridge.cpp/.hpp`: conecta o `PartyRuntime` aos hooks `GameInteractor::OnGameFrameUpdate` e `OnPlayerUpdate`, lê `LUS::ControlDeck`, dimensão da janela, rede e estado dos atores.
- `PartyMenu.cpp`: registra `Network → Ocarina 4 Time`, com controles de ativação, layout, customização visual por jogador, explorador de modelos 3D, Anchor e status básico da sala.
- `CharacterAssetScanner.cpp/.hpp`: enumera recursos articulados e os membros com display lists reutilizáveis.
- `CMakeLists.txt`: anexa os módulos do núcleo, adaptadores e painel ao target `soh`.

O ator auxiliar reaproveita o inicializador de modelo do Shipwright (`play->playerInit`) e usa `LinkAnimation_Update`, além de `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`. A movimentação e a colisão de cenário são executadas pelo engine. Ainda não existem estados independentes de inventário, combate, itens, diálogo ou cutscenes. O callback `Destroy` desvincula o `actorToken` do contexto antes de a memória ser liberada; atualização e desenho também são interrompidos enquanto o Link original não estiver disponível.

## Incluir no fork Shipwright

No `CMakeLists.txt` raiz do Shipwright, acrescente o subdiretório do repositório Ocarina 4 Time imediatamente depois de `add_subdirectory(soh)`:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

O caminho pode ser absoluto ou relativo ao diretório raiz do Shipwright, conforme a localização do repositório do mod. O `CMakeLists.txt` em `integration/shipwright` exige que o target `soh` já exista. Ele anexa onze arquivos `.cpp` do núcleo e cinco arquivos `.cpp` de integração (`CoopAvatarActor`, `PartyRuntimeBridge`, `PartyMenu` e `OnlineRelayClient`), além dos headers.

A configuração CMake desse manifesto foi verificada em um projeto de teste com um target `soh` simulado. Isso valida a estrutura e a relação de target, não substitui a configuração nem a compilação do fork real.

## Ativação em runtime

O bridge é registrado com `RegisterShipInitFunc` e executa pelos hooks `GameInteractor::OnGameFrameUpdate`, `OnPlayerUpdate`, `OnPlayDrawBegin`, `OnPlayDrawEnd` e `OnPlayDestroy`. A varredura de modelos é acionada manualmente pelo explorador no menu. O painel `Network → Ocarina 4 Time` controla as opções abaixo:

- `gEnhancements.Ocarina4TimeEnabled`: padrão `0` (desligado).
- `gEnhancements.Ocarina4TimeDisplayMode`: `0` para tela dividida e `1` para tela única.
- `gEnhancements.Ocarina4TimeOnlineEnabled`: ativa a conexão experimental; também liga o runtime principal.
- `gEnhancements.Ocarina4TimeOnlineHost`, `OnlinePort`, `OnlinePlayerName` e `OnlineRoomCode`: dados de conexão editáveis no painel. O toggle online reserva as portas 1–3 imediatamente, mesmo antes de a configuração estar completa.

O hook `OnGameFrameUpdate` é chamado depois de `gameState->main` e da chamada de desenho do frame. Por isso, o núcleo lê os controles e calcula interações no fim do frame; os avatares consomem os inputs na próxima atualização dos atores, com latência de até um frame. O hook `OnPlayerUpdate` é executado dentro da atualização de Link e aplica os estados de transporte ao jogador original.

## Mapeamento de controles

A identidade dos jogadores é fixa por porta física: jogador 0 = porta 0, jogador 1 = porta 1, jogador 2 = porta 2 e jogador 3 = porta 3.

A porta 0 é automaticamente associada ao jogador 0 quando está conectada, sem consumir Start. Assim, o controle original de Link e seu menu de pause permanecem nativos. Portas 1–3 entram ao pressionar Start; apenas esse evento secundário é consumido para não acionar o menu do jogo.

Ao desconectar uma porta, o contexto correspondente é removido e o ator auxiliar daquele jogador é destruído. Ao desligar o bridge, o runtime é resetado e os avatares secundários são removidos.

## Interações de grupo

Os botões configurados em `InputBindings` para agarrar e arremessar são processados no `PartyRuntime`. O núcleo procura o jogador local elegível mais próximo no alcance horizontal de 80 unidades e com diferença vertical de até 64 unidades, evitando agarrões entre pisos; o Link original também pode ser passageiro; em seguida marca a relação de transporte e atualiza a posição do passageiro à frente e acima do portador. A ação de arremessar aplica impulso na direção do portador. O adaptador do ator converte a velocidade de mundo por segundo em valores por frame e deixa gravidade/chão para `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`.

O Link real (jogador 0) e os avatares secundários podem ser portadores ou passageiros no modo local. Um hook `OnPlayerUpdate` aplica o posicionamento de transporte ao Link após sua atualização nativa; o callback do ator auxiliar aplica o estado aos jogadores secundários. Essa integração salva e restaura o valor original de gravidade de Link ao entrar/sair do estado de passageiro; ainda precisa ser compilada e testada no jogo. Ao desconectar qualquer participante, o runtime remove as relações de transporte inválidas. As ações não causam dano e não alteram a vida.

## Limites atuais

O ator auxiliar é uma primeira etapa visual/de movimento, não um segundo Link com gameplay completo. As seguintes partes continuam pendentes:

- Transições de idle/caminhada/corrida foram adicionadas para avatares locais, selecionadas por `modelAnimType` e com morph curto; animações específicas de salto, queda, aterrissagem e ações contextuais continuam pendentes.
- Inventário, equipamento, uso de itens, mira, lock-on e combate próprios.
- Colisão física entre jogadores e interações PvP dentro do engine.
- Integração de câmeras reais independentes, viewports, scissor e composição do renderer; a escolha de tela única/dividida já está no painel, mas ainda não comprova composição visual correta.
- Política cooperativa para transições de sala, diálogos, cutscenes, pause, checkpoints e salvamento.
- Verificação in-game de agarrar/carregar/arremessar com portas 0–3 e cenas com diferentes alturas de chão.
- Compilação integrada do fork e validação manual com dois ou mais controles.

Não declarar multiplayer funcional até compilar o fork, executar o jogo e verificar que o Link principal permanece intacto e que o ator auxiliar responde exclusivamente ao seu próprio controle.

## Referências upstream

- ActorDB: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/ActorDB.h
- Registro dinâmico no IvanCoop: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/ExtraModes/IvanCoop.cpp
- Inicialização/desenho de avatar no Anchor: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Network/Anchor/DummyPlayer.cpp
- Hook de frame: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/soh/Enhancements/game-interactor/GameInteractor_HookTable.h
- CMake do executável: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/CMakeLists.txt
- GET_PLAYER: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/include/macros.h
- Movimento/colisão do ator: https://github.com/HarbourMasters/Shipwright/blob/develop/soh/src/code/z_actor.c
