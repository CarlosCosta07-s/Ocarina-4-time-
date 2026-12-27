# Perfil de controles moderno

O objetivo é oferecer uma experiência de aventura 3D moderna sem apagar a identidade de Ocarina of Time. O perfil moderno e o perfil clássico devem ser alternáveis por jogador. Os nomes físicos variam entre Xbox, PlayStation e controles genéricos; o menu final deve mostrar os ícones detectados e permitir remapeamento completo.

## Mapeamento lógico inicial

| Ação | Mapeamento lógico inicial | Comportamento |
|---|---|---|
| Movimento | Analógico esquerdo | Movimento relativo à orientação da câmera |
| Câmera | Analógico direito | Rotação horizontal e vertical |
| Ação contextual | A | Falar, abrir, examinar, rolar e interagir |
| Ataque | B | Espada e ações ofensivas do contexto |
| Foco / Z-targeting | Z | Segurar ou alternar, configurável |
| Item primário/secundário | C-Up / C-Down | Seleção rápida de itens |
| Menu | Start | Pausa e opções |
| Agarrar / carregar | L | Exclusivo do modo festa |
| Arremessar / soltar | R | Exclusivo do modo festa |
| Recentralizar câmera | Não atribuído por padrão | Exige binding explícito de botão compatível |

## Entrada independente

Cada porta de controle é amostrada separadamente. A ponte produz, por jogador:

- Analógico esquerdo normalizado para movimento.
- Analógico direito normalizado para câmera.
- Máscara de botões segurados.
- Máscara de botões recém-pressionados, detectada comparando o frame atual ao anterior.
- Sinais individuais para interagir, atacar, mirar, agarrar, arremessar, usar itens e abrir o menu.

Os masks são configuráveis por jogador. Os valores padrão representam o layout lógico N64/Shipwright e não fazem suposições sobre qual botão físico de um controle Xbox ou PlayStation irá gerar cada bit; isso continua sendo responsabilidade do mapeador de controle do Shipwright.

## Ajustes desejados no menu final

- Dead zone radial e sensibilidade independentes para movimento e câmera.
- Sensibilidade horizontal e vertical da câmera.
- Inversão dos eixos verticais.
- Recentralização manual e assistência de câmera.
- Mira/foco por segurar ou alternar.
- Remapeamento completo com detecção de conflitos.
- Perfil clássico ou moderno.
- Vibração individual quando suportada pelo controle.

## Compatibilidade

Agarrar/arremessar não deve interceptar controles do jogo original fora do modo festa. Desativar a sessão local deve restaurar a experiência single-player.
