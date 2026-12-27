# Perfil de controles moderno

O perfil moderno é uma proposta de mapeamento para aventura 3D com dois analógicos. A implementação de captura e remapeamento no Shipwright ainda está pendente. O perfil clássico precisa continuar disponível.

| Ação | Padrão moderno | Comportamento |
|---|---|---|
| Movimento | Analógico esquerdo | Movimento relativo à câmera |
| Câmera | Analógico direito | Controle livre horizontal/vertical |
| Centralizar câmera | Clique do analógico direito | Retorna a câmera atrás do jogador |
| Ação contextual | A | Falar, abrir, interagir e rolar |
| Pulo / ação secundária | X | Configurável por jogador |
| Mira / foco | ZL | Segurar ou alternar |
| Acesso rápido | L / R | Alternar ferramentas/itens rápidos |
| Menu | Plus | Pausa e opções |
| Mapa | Minus | Mapa/visão geral |
| Agarrar / carregar | Botão configurável | Disponível apenas no modo festa |
| Arremessar / soltar | Botão configurável | Solta ou lança o jogador carregado |
| Entrar na sessão | Start / Plus | Primeiro botão de um controle ainda não atribuído |

## Configurações

- Dead zone independente para os dois analógicos.
- Sensibilidade horizontal e vertical da câmera.
- Inversão dos eixos da câmera.
- Recentragem automática opcional.
- Mira por segurar ou alternar.
- Remapeamento completo por controle, com detecção de conflitos.
- Perfil clássico selecionável sem sobrescrever os bindings originais.

## Teclado e mouse

Padrão proposto: WASD para movimento, mouse para câmera, E para ação contextual, Espaço para ação secundária, Shift para corrida e uma tecla configurável para agarrar/arremessar. O menu deve permitir remapeamento de todas as ações.

## Compatibilidade

Os atalhos de agarrar/arremessar são exclusivos do modo festa. Com a sessão local desligada, eles não devem interceptar comandos do jogo original.
