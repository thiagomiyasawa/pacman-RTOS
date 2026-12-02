#pragma once
// PORT de mapas: de onde vem o texto dos mapas (arquivos no PC, dados embutidos no
// executavel/flash, cartao SD...). O adapter so ENTREGA o texto; quem interpreta e valida
// o layout e o Maze (Maze::loadFromText).
#include <string>
#include <vector>

namespace pac {

/** Um mapa ainda em formato texto, com um nome para mensagens de erro/log. */
struct MapSource {
    std::string name; // nome para exibicao (caminho do arquivo ou nome embutido)
    std::string text; // conteudo bruto do mapa
};

/** Interface de fonte de mapas. */
class IMapAdapter {
public:
    virtual ~IMapAdapter() = default;

    /**
     * Coleta todos os mapas disponiveis nesta fonte.
     *
     * Retorno: lista de mapas em texto, em ordem deterministica; vazia se nada foi encontrado.
     * Fontes que nao conseguem ler um item registram o aviso e o ignoram.
     */
    virtual std::vector<MapSource> loadAll() = 0;
};

} // namespace pac
