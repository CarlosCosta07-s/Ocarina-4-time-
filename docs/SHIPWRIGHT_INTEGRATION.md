# Integração com Shipwright


## Painel de configuração

`integration/shipwright/PartyMenu.cpp` registra `Network → Ocarina 4 Time` com as opções de runtime, modo de tela, host/porta/nome/código de sala e estado da conexão Anchor. A seção de aparência foi removida desse painel para que a edição visual do personagem aconteça dentro do jogo. O toggle experimental de peças modulares fica no menu de configuração; ele permanece desligado por padrão. O painel salva as CVars e mantém os campos experimentais documentados em `ONLINE_MULTIPLAYER.md`.

## Menu de aparência dentro do jogo

`InGameCharacterMenu.cpp` conecta a entrada ao evento `OnKaleidoscopeUpdate` da tela de pausa e desenha o painel pelo evento dedicado `OnPauseMenuDraw`. Com a tela de pausa totalmente aberta, pressione **C-baixo** para abrir ou fechar o painel. Use **C-cima** para percorrer os quatro espaços de jogador, **C-cima + C-esquerda/C-direita** para navegar pelas categorias (túnica e os 18 slots de peças) e **C-esquerda/C-direita** para alternar a opção da categoria atual. A combinação evita conflitar com `L` (depuração) e `R` (troca de página) usados pelo pause menu nativo. Para cada slot, o seletor mostra apenas peças registradas compatíveis com a idade atual de Link; a opção **None** restaura a malha original daquele slot. Na página de itens de missão (`PAUSE_QUEST`), o painel fecha automaticamente; mude para outra página da pausa para reabri-lo. Ao sair da pausa, o estado do painel é reiniciado.

O painel usa `GfxPrint`, a fonte gráfica nativa, sobre uma placa semitransparente em tom de madeira, com moldura dourada e detalhe verde. A composição reutiliza o pipeline de sobreposição já empregado pelo editor de pausa do Shipwright (`Gfx_SetupDL_39Opa`, `G_RM_XLU_SURF`, primitivas e `Graph_BranchDlist`). A lista de comandos é acrescentada à lista `POLY_OPA` após `KaleidoScopeCall_Draw`, preservando a lista de desenho original. A categoria **Tunic** grava as CVars `Ocarina4TimePlayer1Tunic` até `Ocarina4TimePlayer4Tunic`, enquanto as categorias de peças atualizam `CharacterAppearance` do jogador selecionado, ativam `gEnhancements.Ocarina4TimePartsEnabled` e persistem o catálogo/perfis em `Ocarina4Time/character_customization.o4t`. A opção **None** remove a seleção daquele slot e volta ao membro original de Link. Ao mudar a idade, opções incompatíveis são filtradas antes de aplicar uma nova peça; os outros slots compatíveis são preservados. A aplicação visual ainda depende do hook experimental de membro e não altera equipamento, inventário ou proteção.

**Estado real:** o seletor de pausa agora navega pelas categorias e aplica peças que já estejam registradas no catálogo, mas não cria conteúdo por conta própria. A calibração continua no explorador técnico. Ainda não há presets preenchidos por padrão, miniaturas, visualização prévia ou editor de bounds dentro do seletor comum. O código depende do patch `integration/shipwright/patches/shipwright-pause-menu-draw-hook.patch`; ainda não foi compilado contra um fork completo nem validado visualmente no jogo.

## Montagem modular de personagem

O núcleo independente agora possui `CharacterPartCatalog` e `CharacterAppearance` em `include/party/CharacterCustomization.hpp`. O modelo-base continua sendo o esqueleto do Link; a aparência seleciona peças em 18 slots (cabeça, cabelo, rosto, capacete, torso, cintura, ombros, braços, mãos, pernas, pés e acessórios). Uma definição de peça pode conter vários fragmentos de malha provenientes de membros diferentes de um esqueleto doador.

Cada fragmento registra sua própria origem (modelo, esqueleto, membro e display lists), o ponto de encaixe no rig do Link, bounds de origem/destino, âncoras e correção de rotação. Assim, uma única peça composta pode misturar malhas de vários esqueletos doadores sem perder a referência individual de cada fragmento. `ComputeCharacterFitTransform` calcula escala uniforme sem distorcer as proporções, aplica a rotação aos oito cantos dos bounds, limita a escala pelas margens em torno da âncora de destino e alinha a âncora de origem já rotacionada. As definições declaram compatibilidade com Link criança, adulto ou ambos. A montagem é validada antes de ser entregue ao adaptador para impedir IDs desconhecidos, slots incompatíveis e peças inadequadas à idade selecionada. Cada fragmento também declara se substitui a malha-base do membro ou se é sobreposto; acessórios, cabelo, face e capacete são tratados como sobreposições por padrão.

**Estado real:** o catálogo, o validador e o cálculo de encaixe têm testes automatizados. O scanner agora mede bounds AABB de membros Standard/LOD cujas referências OTR de vértices podem ser resolvidas. BuildCharacterPartDefinitionFromLimb cria a primeira entrada a partir de um membro rígido com bounds completos; AppendCharacterAssetLimbToPart permite anexar mais membros, inclusive de esqueletos diferentes, preservando caminho de modelo, esqueleto e display lists em cada fragmento. A função exige que slot, ponto de encaixe, bounds de destino e âncoras sejam fornecidos explicitamente. Isso evita classificar automaticamente um modelo por nome ou usar bounds parciais. Ainda não há um catálogo de presets preenchido, thumbnails, calibração automática dos bounds de Link ou um editor final de todos os slots. O explorador técnico já permite criar peças calibradas e o hook experimental `CharacterModelRenderer` substitui/sobrepõe display lists no Link principal e nos avatares cooperativos locais pelo comportamento vanilla `VB_PLAYER_OVERRIDE_LIMB_DRAW`. Ele identifica o slot de cada avatar, respeita a idade correspondente e permanece desligado por padrão pela CVar `gEnhancements.Ocarina4TimePartsEnabled`. Jogadores remotos online são ignorados até que o protocolo sincronize as definições modulares. Esse caminho ainda precisa de build integrado e validação visual no jogo. As definições e aparências criadas pelo explorador agora usam o formato versionado `O4T_CUSTOMIZATION` e são salvas em `Ocarina4Time/character_customization.o4t`, dentro do diretório de dados do Shipwright. O arquivo é carregado na inicialização e contém catálogo, origem de cada fragmento, bounds, âncoras, rotações, política de substituição/sobreposição e aparência/idade dos quatro slots. A leitura valida o arquivo inteiro antes de substituir o estado em memória; conteúdo inválido é rejeitado. Se uma gravação for interrompida durante a substituição do arquivo principal, a inicialização também tenta recuperar o arquivo de backup `.bak`. A persistência já tem testes do núcleo, mas o caminho de I/O do adaptador ainda precisa ser compilado e confirmado no fork completo. O hook de desenho agora identifica Link principal e avatares cooperativos locais pelo ator e slot; os perfis locais dos quatro jogadores podem receber as peças calibradas. Avatares online remotos são deliberadamente excluídos, porque o protocolo ainda não sincroniza as definições modulares. O painel de pausa agora também permite escolher peças já registradas para os 18 slots; o preenchimento do catálogo continua sendo uma tarefa do editor técnico.

## Inspeção técnica de recursos 3D

O scanner de `CharacterAssetScanner.cpp` permanece como ferramenta de desenvolvimento, não como parte da interface comum do jogador. Ele só aparece no painel de configurações quando `gEnhancements.Ocarina4TimeDeveloperTools=1`; por padrão, fica oculto. O explorador permite escolher um membro rígido com bounds completos, informar bounds/âncoras de destino e criar uma peça. É possível anexar fragmentos de outros esqueletos antes de registrar a definição e aplicá-la temporariamente ao Link principal. A varredura continua manual para não causar uma pausa inesperada na inicialização. O scanner enumera `objects/*` e `alt/objects/*` através de `ResourceMgr_ListFiles`, filtra os caminhos que seguem a convenção `g<Name>Skel` e confirma o tipo de recurso `SOH_Skeleton` antes de abrir os membros. Também registra recursos `Fast::ResourceType::DisplayList` cujos nomes terminam em `DL` ou `DList`, incluindo a pasta de objeto, número de comandos e marcação de asset customizado. A varredura cruza os caminhos encontrados nos membros dos esqueletos e marca quais display lists já pertencem a um rig, deixando os recursos não referenciados como candidatos avulsos para inspeção. As variantes originais e `alt/` são mantidas como caminhos distintos.

Para cada esqueleto aceito, o resultado registra caminho do recurso, tipo de rig (Normal/Flex/Curve), número de membros, e para cada membro o índice usado pelos callbacks de desenho (base zero + 1), tipo (Standard/LOD/Skin/Curve), posição de articulação e caminhos das display lists principal/secundária. Só membros Standard e LOD com display list são oferecidos como doadores rígidos imediatos. Membros Curve e Skinned são listados como geometria especial porque exigem processamento de hierarquia/deformação por vértices.

**Limites:** a varredura agora calcula bounds AABB a partir de comandos OTR de carregamento de vértices e percorre display lists aninhadas por caminho/hash. O resultado é marcado como completo somente quando todos os carregamentos de vértices encontrados puderam ser resolvidos; comandos segmentados antigos, ponteiros diretos e referências inválidas deixam a medição parcial ou indisponível. O orçamento global limita instruções e vértices para evitar uma varredura excessiva. Ainda não há thumbnails, classificação automática nem instanciação de peças no personagem. Uma display list avulsa pode pertencer a um esqueleto, cenário ou efeito; a descoberta não a classifica automaticamente como parte de corpo. O renderer aplica apenas peças que tenham sido calibradas, registradas no catálogo e atribuídas a uma aparência. A aplicação está limitada ao Link principal e ainda não foi validada em um build completo do jogo.

## Estado da integração 0.12.1

O núcleo C++17 já contém lobby, associação de controles, contextos de jogador, poses de câmera e seleção entre tela única ou tela dividida. A integração experimental com o engine agora está em `integration/shipwright` e possui cinco partes:

- `CoopAvatarActor.cpp/.hpp`: registra um ator auxiliar na categoria `ACTORCAT_NPC`, usando armazenamento `sizeof(Player)` e callbacks próprios. Não executa `Player_Update`; `GET_PLAYER(play)` continua encontrando o Link principal.
- `PartyRuntimeBridge.cpp/.hpp`: conecta o `PartyRuntime` aos hooks `GameInteractor::OnGameFrameUpdate` e `OnPlayerUpdate`, lê `LUS::ControlDeck`, dimensão da janela, rede e estado dos atores.
- `PartyMenu.cpp`: registra `Network → Ocarina 4 Time` para runtime, layout e conexão Anchor; a inspeção técnica de assets fica oculta por padrão.
- `InGameCharacterMenu.cpp/.hpp`: navegação e desenho do primeiro painel de aparência diretamente na tela de pausa.
- `CharacterAssetScanner.cpp/.hpp`: enumera recursos articulados, mede bounds de membros rígidos e fornece a calibração de peças doadoras.
- `CharacterModelRenderer.cpp/.hpp`: aplica os fragmentos registrados por meio de `VB_PLAYER_OVERRIDE_LIMB_DRAW`, preservando a matriz da junta com uma transformação temporária por display list.
- `CMakeLists.txt`: anexa os módulos do núcleo, adaptadores e painel ao target `soh`.

O ator auxiliar reaproveita o inicializador de modelo do Shipwright (`play->playerInit`) e usa `LinkAnimation_Update`, além de `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`. A movimentação e a colisão de cenário são executadas pelo engine. Ainda não existem estados independentes de inventário, combate, itens, diálogo ou cutscenes. O callback `Destroy` desvincula o `actorToken` do contexto antes de a memória ser liberada; atualização e desenho também são interrompidos enquanto o Link original não estiver disponível.

## Incluir no fork Shipwright

Antes de configurar o CMake, aplique o patch que acrescenta o evento `OnPauseMenuDraw` ao GameInteractor e o dispara logo depois de `KaleidoScopeCall_Draw`. Execute a partir da raiz do Shipwright:

```bash
git apply /caminho/para/Ocarina-4-time/integration/shipwright/patches/shipwright-pause-menu-draw-hook.patch
```

Esse patch é necessário porque o evento existente `OnInterfaceUpdate` é de atualização, enquanto `OnPlayDrawEnd` acontece antes da composição da pausa. O evento novo fornece o ponto correto para desenhar sobre a interface nativa.

Depois, no `CMakeLists.txt` raiz do Shipwright, acrescente o subdiretório do repositório Ocarina 4 Time imediatamente depois de `add_subdirectory(soh)`:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

O caminho pode ser absoluto ou relativo ao diretório raiz do Shipwright, conforme a localização do repositório do mod. O `CMakeLists.txt` em `integration/shipwright` exige que o target `soh` já exista. Ele anexa doze arquivos `.cpp` do núcleo e sete arquivos `.cpp` de integração (`CoopAvatarActor`, `PartyRuntimeBridge`, `PartyMenu`, `InGameCharacterMenu`, `CharacterAssetScanner`, `CharacterModelRenderer` e `OnlineRelayClient`), além dos headers.

A configuração CMake desse manifesto foi verificada em um projeto de teste com um target `soh` simulado. Isso valida a estrutura e a relação de target, não substitui a configuração nem a compilação do fork real.

## Ativação em runtime

O bridge é registrado com `RegisterShipInitFunc` e executa pelos hooks `GameInteractor::OnGameFrameUpdate`, `OnPlayerUpdate`, `OnKaleidoscopeUpdate`, `OnPauseMenuDraw`, `OnPlayDrawBegin`, `OnPlayDrawEnd` e `OnPlayDestroy`. O menu recebe entrada durante a atualização da pausa. O evento `OnPauseMenuDraw` é executado por uma pequena alteração no `Play_DrawOverlayElements`, imediatamente após `KaleidoScopeCall_Draw`; o painel usa `Graph_GfxPlusOne`, `GfxPrint` e `Graph_BranchDlist` para acrescentar a lista de desenho sem substituir a lista original. A varredura de modelos só aparece quando a CVar de ferramentas de desenvolvedor está ativada. O painel `Network → Ocarina 4 Time` controla as opções abaixo:

- `gEnhancements.Ocarina4TimeEnabled`: padrão `0` (desligado).
- `gEnhancements.Ocarina4TimeDisplayMode`: `0` para tela dividida e `1` para tela única.
- `gEnhancements.Ocarina4TimeOnlineEnabled`: ativa a conexão experimental; também liga o runtime principal.
- `gEnhancements.Ocarina4TimePartsEnabled`: padrão `0`; habilita o hook experimental de substituição/sobreposição de malhas do Link principal.
- `gEnhancements.Ocarina4TimeDeveloperTools`: padrão `0`; revela o scanner e o editor de calibração no painel.
- `gEnhancements.Ocarina4TimeOnlineHost`, `OnlinePort`, `OnlinePlayerName` e `OnlineRoomCode`: dados de conexão editáveis no painel. O toggle online reserva as portas 1–3 imediatamente, mesmo antes de a configuração estar completa.

O hook `OnGameFrameUpdate` é chamado depois de `gameState->main` e da chamada de desenho do frame. Por isso, o núcleo lê os controles e calcula interações no fim do frame; os avatares consomem os inputs na próxima atualização dos atores, com latência de até um frame. Esse hook também limpa o estado do painel de aparência quando `gPlayState` deixa de existir ou quando a pausa é encerrada, evitando reset durante a própria renderização da pausa. O hook `OnPlayerUpdate` é executado dentro da atualização de Link e aplica os estados de transporte ao jogador original.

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
