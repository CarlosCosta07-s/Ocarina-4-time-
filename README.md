# Ocarina 4 Time

Mod experimental de multiplayer local e online para Ship of Harkinian. O núcleo suporta até quatro jogadores locais e até quatro participantes por sessão online via relay Anchor.

> Estado atual: núcleo experimental 0.12.1, com melhorias de estabilidade local e online. O modo local possui até quatro controles, tela única compartilhada ou tela dividida, e permite agarrar/carregar/arremessar jogadores em ambos os sentidos, inclusive o Link original. O protótipo online usa sessão por relay Anchor, snapshots de posição, pose esquelética e equipamento básico, seleção determinística de até quatro participantes e proteção da fila contra pacotes antigos após reconexão. Foi adicionado um adaptador de movimento e um ator auxiliar. Nesta versão, os IDs dos jogadores passaram a corresponder às portas físicas (P1 = porta 0, sempre o Link original), e um bridge nos hooks `OnGameFrameUpdate` e `OnPlayerUpdate` conecta o `PartyRuntime` ao `LUS::ControlDeck`. O bridge tem ativação por CVar, desativada por padrão. O ator secundário agora desassocia seu token no callback de destruição e evita atualizar/desenhar quando o Link original não está disponível. Os arquivos ainda precisam ser incluídos e compilados em um fork Shipwright; o projeto não é um mod carregável. O protótipo online agora possui sessão, cliente do relay Anchor e snapshots de personagens, mas ainda não foi validado entre duas instâncias do jogo e não deve ser anunciado como multiplayer online funcional. As poses recebidas já incluem 24 rotações de esqueleto e dados básicos de aparência/equipamento. O primeiro teste visual também oferece seleção de túnica. Foi iniciado um sistema de montagem modular com 18 slots, fragmentos de vários esqueletos doadores, compatibilidade de idade, bounds AABB e encaixe por âncoras. O explorador técnico agora mede bounds de membros rígidos, permite calibrar manualmente os bounds/âncoras no espaço local do membro de Link e montar peças compostas de vários modelos. Um adaptador experimental usa `VB_PLAYER_OVERRIDE_LIMB_DRAW` para substituir ou sobrepor display lists no Link principal, preservando a matriz da junta; ele fica desligado por padrão. O catálogo e as aparências criados pelo explorador são salvos em `Ocarina4Time/character_customization.o4t` no diretório de dados do Shipwright e recarregados na inicialização. O renderer agora resolve o slot do Link principal e dos avatares cooperativos locais no hook de desenho; os perfis dos quatro slots podem ser escolhidos no explorador técnico. Avatares online remotos são ignorados para não aplicar perfis locais sem sincronização. O adaptador ainda não foi compilado em um fork Shipwright completo nem validado visualmente no jogo. O painel de aparência na pausa agora permite selecionar o jogador, navegar entre a túnica e os 18 slots de peças registradas e percorrer opções compatíveis com a idade atual de Link. As peças só aparecem depois de calibradas e registradas no editor técnico; ainda não há presets de fábrica nem pré-visualização no seletor normal.

## Recursos do núcleo independente

- Viewports para 1–4 jogadores, com layouts horizontal e vertical para dois jogadores.
- Quatro slots locais ligados às portas físicas: jogador 0 = porta 0; jogadores 1–3 entram com Start e saem ao desconectar.
- Amostragem de quatro portas compatíveis com OSContPad e entradas individuais para cada jogador.
- Adaptador `ShipwrightInputAdapter` para `LUS::ControlDeck::GetPads()` + `Ship::ControlDeck::GetControllerBits()`.
- `PartyRuntime` para amostrar uma vez por frame, processar eventos do lobby, produzir os inputs individuais, sincronizar contextos e atualizar câmeras.
- Modo de apresentação selecionável em runtime: `SingleScreen` (câmera compartilhada) ou `SplitScreen` (câmeras individuais).
- Câmera de grupo na tela única: acompanha o centro dos jogadores e aumenta a distância conforme eles se afastam; o jogador ativo com menor ID controla a rotação pelo analógico direito.
- Mudança entre tela única e dividida sem reiniciar a sessão nem fundir os inputs dos jogadores.
- Histórico de botões isolado por porta, com tratamento de desconexão/reconexão e máscaras/arrays incompletos.
- Contextos persistentes por slot com input, estado de jogador, câmera, viewport e token de ator independente.
- Proteção contra vincular o mesmo token de ator a dois jogadores.
- Um proprietário ativo para ações globais da campanha: pausa, diálogo, cutscene, transição de sala e salvamento.
- Câmeras independentes atualizadas a partir da entrada de cada jogador e convertidas para posição/alvo em espaço de mundo.
- Simulador independente de movimento local, com direção relativa à câmera, aceleração/desaceleração e estados de carregamento/arremesso respeitados.
- Adaptador de movimento para Shipwright: converte stick/câmera em velocidade e yaw para `Actor_MoveXZGravity`; colisão e gravidade continuam pertencendo ao engine.
- Avatares locais usam ciclos nativos de idle, caminhada e corrida selecionados pelo tipo de modelo, com transição curta; ações de salto, queda e aterrissagem ainda estão pendentes.
- Base independente de montagem modular de personagem: 18 slots de peças, fragmentos de malha por membro de esqueleto de origem, pontos de encaixe no rig do Link, compatibilidade criança/adulto e cálculo de encaixe proporcional com alinhamento de âncoras.
- Ações de agarrar e arremessar acionadas pelos botões individuais no `PartyRuntime`; seleção automática do jogador local elegível mais próximo, incluindo o Link original como possível passageiro, respeitando alcance horizontal e diferença de altura entre pisos.
- Validação de alcance, deslocamento e impulsos para evitar que valores NaN/infinito contaminem os estados de transporte ou arremesso.
- Estado de carregamento sincronizado com o portador, deslocamento à frente do personagem e limpeza de vínculos quando um jogador desconecta.
- Arremesso convertido para impulso na escala de mundo de Ocarina of Time; gravidade e colisão continuam no engine.

## Estado da integração com o jogo

| Componente | Estado |
|---|---|
| Slots e lobby de quatro controles | Implementado e testado no núcleo |
| Entrada individual por porta | Implementada e testada |
| Adaptador do ControlDeck do Shipwright/libultraship | Implementado no núcleo e testado com mock compatível com OSContPad |
| Ciclo por frame (entrada → lobby → contexto → câmera) | Implementado e testado no núcleo |
| Seleção de tela única ou tela dividida via API do runtime | Implementada e testada no núcleo |
| Câmera compartilhada com enquadramento dinâmico do grupo | Implementada e testada no núcleo |
| Painel `Network → Ocarina 4 Time` no menu do Shipwright | Implementado para ativação, modo de tela e conexão Anchor; não é a interface de personalização do personagem |
| Contextos independentes por jogador | Implementados e testados no núcleo |
| Simulador de movimento independente por jogador | Implementado e testado como protótipo isolado; não conectado à física do jogo |
| Vínculo e separação de tokens de ator | Implementados e testados |
| Proprietário de ações globais | Implementado e testado no núcleo |
| Menu de aparência na pausa | Seletor in-game de jogador, túnica e 18 slots de peças registradas, com filtro por idade e persistência; depende do patch `OnPauseMenuDraw` e ainda precisa de compilação integrada e validação visual no Shipwright |
| Inspeção técnica de modelos 3D | Scanner manual de `objects/*` e `alt/objects/*`, oculto por padrão atrás de `gEnhancements.Ocarina4TimeDeveloperTools`; mede bounds OTR resolvíveis e marca medições parciais quando há comandos antigos ou referências não resolvidas |
| Calibração de peças doadoras | Editor técnico para escolher membro rígido, slot, ponto de encaixe, bounds/âncoras e anexar fragmentos de esqueletos diferentes; catálogo e aparências são salvos no diretório de dados do Shipwright |
| Renderer modular dos jogadores locais | Hook experimental `VB_PLAYER_OVERRIDE_LIMB_DRAW` para Link e avatares cooperativos locais nos quatro slots, com matriz por fragmento e validação de idade; jogadores remotos online aguardam sincronização de aparência. Ainda sem build completo nem teste visual no jogo |
| Núcleo de montagem modular | Catálogo de 18 slots, fragmentos multi-rig, compatibilidade criança/adulto, encaixe e serialização versionada testados; sincronização online de aparências ainda não existe |
| Entradas de agarrar/arremessar no `PartyRuntime` | Implementadas e aprovadas na CI do núcleo, incluindo carregar/arremessar o Link |
| Seleção de alvo e saneamento de vínculos | Implementados no núcleo; testes adicionados |
| Limite vertical para agarrar | Implementado: alcance vertical máximo de 64 unidades no runtime |
| Transporte e arremesso no ator Shipwright | Adaptadores experimentais para avatares secundários e para o Link original; precisam de build e teste in-game |
| Poses independentes de câmera | Implementadas e testadas no núcleo |
| Viewports 1–4 | Implementados e testados no núcleo |
| Hook de ciclo de frame do PartyRuntime | Código adicionado em `integration/shipwright/PartyRuntimeBridge.cpp`; ainda não compilado no fork |
| Registro de um ator cooperativo independente pelo ActorDB | Implementado no código de integração, ainda sem build do fork | 
| Ator auxiliar com armazenamento/modelo de Player e callbacks próprios | Código de integração experimental adicionado; não compilado no fork |
| Movimento do ator auxiliar pela física/colisão do cenário | Callback implementado com `Actor_MoveXZGravity` e `Actor_UpdateBgCheckInfo`; não testado no jogo |
| Criar/atualizar jogadores adicionais com gameplay completo | Pendente |
| Aplicar câmera real ao objeto Camera do Shipwright | Pendente |
| Compor viewports no renderizador | Pendente |
| Colisão e física integradas | Pendente |
| Campanha cooperativa completa | Pendente |
| Build integrada e teste no jogo | Pendente |

## Compilar e testar

Requisitos: CMake 3.16+ e compilador C++17.

    cmake -S . -B build -DPARTY_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build --output-on-failure

Os onze executáveis de teste mantêm as asserções ativas também em Release.

## Limite da integração

O núcleo organiza dados para um personagem por jogador; o runtime agora processa agarrar/carregar/arremessar, e o código de integração experimental aplica os estados aos avatares secundários por meio do bridge que lê controles, janela, CVars e atualiza o runtime no hook de frame. O Shipwright tem muitas rotinas que leem o jogador principal via GET_PLAYER(play), além de callbacks de jogador e estado global de save. A integração precisa migrar essas rotinas com cuidado antes de permitir gameplay independente. O token de ator é apenas uma identidade opaca; não possui o ator. O callback de destruição limpa o vínculo antes de o engine liberar a memória do ator. O simulador de movimento 0.9.0 também é apenas uma base de teste e não substitui a física/colisão do jogo. No modo cooperativo, a porta 0 é registrada automaticamente sem consumir Start (preservando o pause original); as portas 1–3 entram com Start e seus IDs não são compactados.

Consulte docs/INPUT_PIPELINE.md, docs/PARTY_RUNTIME.md, docs/DISPLAY_MODES.md, docs/PLAYER_CONTEXTS.md, docs/PLAYER_MOVEMENT.md, docs/UPSTREAM_ARCHITECTURE.md, docs/COOP_AVATAR_ACTOR.md, docs/SHIPWRIGHT_INTEGRATION.md e docs/ONLINE_MULTIPLAYER.md.

## Ativação experimental no fork

O caminho de integração agora tem um `CMakeLists.txt` próprio. No `CMakeLists.txt` raiz do Shipwright, logo depois de `add_subdirectory(soh)`, adicione:

```cmake
add_subdirectory(path/to/Ocarina-4-time/integration/shipwright)
```

Antes de compilar a integração, aplique `integration/shipwright/patches/shipwright-pause-menu-draw-hook.patch` a um fork Shipwright para registrar o desenho após a pausa nativa. Depois esse subdiretório anexa o núcleo, os adaptadores e o painel ao target `soh` sem precisar copiar fontes manualmente. O painel `Network → Ocarina 4 Time` controla runtime, modo de tela e conexão Anchor. A aparência é editada dentro do jogo: abra a pausa e pressione `C-baixo` para abrir/fechar; `C-cima` percorre os jogadores; `C-cima + C-esquerda/direita` percorre as categorias (túnica e 18 slots de peças); `C-esquerda/C-direita` escolhe a opção. A combinação dos botões C evita os comandos nativos de depuração e troca de páginas em L/R. Cada escolha de peça é filtrada pela idade de Link e salva no perfil do jogador selecionado. Para testar peças modulares, ative `gEnhancements.Ocarina4TimeDeveloperTools=1`, abra o explorador de modelos, selecione um membro com bounds completos e calibre manualmente os bounds/âncoras de destino. É possível anexar fragmentos de outros esqueletos, registrar e aplicar a peça ao Link principal. O toggle `Enable experimental modular Link parts` controla a CVar `gEnhancements.Ocarina4TimePartsEnabled` (padrão `0`) e o hook `VB_PLAYER_OVERRIDE_LIMB_DRAW`; o catálogo e as aparências são persistidos em `Ocarina4Time/character_customization.o4t`; o editor também recupera a aparência salva do Link ao reabrir a calibração. A integração completa ainda precisa de build no fork Shipwright e validação visual; a CI pública deste repositório compila apenas o núcleo independente.

## Regras

- O single-player original deve permanecer inalterado quando a sessão local estiver desligada.
- Cada jogador recebe entrada, estado, câmera e viewport próprios.
- Ações globais de campanha têm um único proprietário ativo para evitar execução duplicada.
- O PvP é opcional; agarrar/arremessar não causa dano nem altera vida. No modo local, o Link original (jogador 0) e os jogadores secundários podem carregar e arremessar uns aos outros. A integração experimental ainda precisa de build e teste in-game.
- Nenhuma ROM, arquivo extraído ou asset protegido será incluído neste repositório.

## Referências

- Shipwright: https://github.com/HarbourMasters/Shipwright
- Guia de modding: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md
- Guia de build: https://github.com/HarbourMasters/Shipwright/blob/develop/docs/BUILDING.md


