# Referência de funções

Lista, classe por classe, das funções do projeto e para que serve cada uma. Gerada a partir dos headers em `src/` (os comentários de documentação do código são a fonte).

| Nota | Conteúdo |
|------|----------|
| [[Ref - Jogo]] | `Game`, `Screen`, `Level`, `EntityManager`, `Entity`, `Player`, `Ghost` (e as 4 estratégias), `Maze`, `SharedMaze`, `SharedEntityState`, `GameState`/`SharedGameState`/`StateQueue`, `Menu`, `DesiredDirection`, `Difficulty`, `Direction` |
| [[Ref - Gráficos e Entrada]] | `GraphicsManager`, `Sprites`/`loadSprites`, interfaces de `Scene.hpp`, `InputManager` |
| [[Ref - Ports]] | Interfaces (portas): `IGraphicsAdapter`, `IInputAdapter`, `IInterruptAdapter`, `IMapAdapter`, `IRandomAdapter`, `IThreadAdapter` |
| [[Ref - Adapters]] | Implementações concretas: SDL2, simulação (`Sim*`), FreeRTOS, mapas, aleatório |
| [[Ref - Threading e Assets]] | `ActionQueue`, `CriticalSection`, prioridades, `SpriteData`, `MapData`, ferramentas de build |

## Convenções

- **Retorno / Parâmetro:** descritos só quando ajudam a entender; a assinatura completa está no header.
- **Thread:** quando importa, a descrição diz em qual contexto a função roda (thread de UI, tarefa da entidade, thread gráfica ou ISR).
- Funções `private`/`protected` aparecem marcadas.
