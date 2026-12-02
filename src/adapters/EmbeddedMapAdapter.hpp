#pragma once
// ADAPTER de mapas embutidos: entrega os mapas compilados dentro do executavel
// (tabela kEmbeddedMaps gerada no build por tools/map_packer a partir de maps/*.txt).
// Serve tambem para a placa, que nao tem sistema de arquivos (os dados ficam na flash).
#include "assets/MapData.hpp"
#include "ports/IMapAdapter.hpp"

namespace pac {

/** Fonte de mapas que le a tabela kEmbeddedMaps. */
class EmbeddedMapAdapter final : public IMapAdapter {
public:
    /**
     * Copia todos os mapas embutidos para a lista.
     * Retorno: mapas em texto, na ordem da tabela (alfabetica por nome de arquivo).
     */
    std::vector<MapSource> loadAll() override {
        std::vector<MapSource> result;
        for (unsigned i = 0; i < kEmbeddedMapCount; ++i)
            result.push_back({kEmbeddedMaps[i].name, kEmbeddedMaps[i].text});
        return result;
    }
};

} // namespace pac
