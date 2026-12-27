# Ocarina 4 Time

Mod de multiplayer local para **Ship of Harkinian**, com objetivo de permitir que até quatro pessoas joguem na mesma máquina, em tela dividida, tanto em sessões livres/PvP quanto na campanha.

> **Estado atual: núcleo experimental 0.1.0.** Este repositório começou apenas com a descrição do projeto. A primeira implementação adiciona um núcleo C++ independente, testes automatizados e documentação de integração. Ainda não é um mod carregável nem um executável modificado do Ship of Harkinian.

## Objetivos

- Até quatro jogadores locais, cada um com seu próprio controle.
- Tela dividida dinâmica: tela inteira para um jogador, duas metades para dois, layout assimétrico para três e grade 2×2 para quatro.
- Modo festa/PvP com regras configuráveis e interações cômicas: agarrar, carregar e arremessar outro jogador.
- Campanha cooperativa, preservando o progresso e os eventos da história.
- Perfil de controles moderno com dois analógicos, câmera livre, recenter, mira/targeting e atalhos configuráveis.
- Perfil clássico opcional, sem alterar os controles originais quando o modo multiplayer estiver desligado.

## O que já existe neste repositório

| Componente | Estado |
|---|---|
| Cálculo de viewports para 1–4 jogadores | Implementado e testado |
| Núcleo de agarrar/carregar/arremessar | Implementado e testado, sem dano |
| Simulação básica de trajetória e gravidade | Implementada no núcleo isolado |
| Proposta de controles modernos e clássicos | Documentada |
| Integração com atores, câmeras e renderizador do Shipwright | Pendente |
| Entrada de quatro controles no jogo | Pendente |
| Campanha cooperativa completa | Pendente |
| Build executável e teste dentro do jogo | Pendente |

## Compilar os testes do núcleo

Requisitos: CMake 3.16+ e compilador C++17.

```sh
cmake -S . -B build -DPARTY_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Integração com Ship of Harkinian

Um pacote de assets na pasta `mods` não é suficiente para criar novos jogadores, processar entradas separadas ou renderizar quatro câmeras. O modo local exige integração de código C++ e uma compilação própria do Shipwright.

O plano técnico e os pontos de integração estão em [docs/SHIPWRIGHT_INTEGRATION.md](docs/SHIPWRIGHT_INTEGRATION.md). O perfil de controles está em [docs/CONTROLS.md](docs/CONTROLS.md).

## Regras de projeto

- O modo de um jogador deve continuar funcionando sem mudanças quando o modo festa estiver desativado.
- Cada jogador precisa de estado, entrada, câmera e HUD próprios.
- O modo PvP deve ser configurável e não pode bloquear a campanha.
- Carregar/arremessar é uma brincadeira de movimento: não usa armas, dano ou alterações de vida.
- Nenhuma ROM, arquivo extraído ou asset protegido do jogo será incluído neste repositório. O usuário deve fornecer sua própria cópia compatível, seguindo as exigências oficiais do Shipwright.

## Referências técnicas

- [Shipwright — repositório oficial](https://github.com/HarbourMasters/Shipwright)
- [Guia oficial de modding](https://github.com/HarbourMasters/Shipwright/blob/develop/docs/MODDING.md)
- [Arquitetura e integração](docs/SHIPWRIGHT_INTEGRATION.md)
