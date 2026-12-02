#pragma once
// ADAPTER de mapas para PC: le os mapas de arquivos .txt do disco.
#include <string>
#include <vector>

#include "ports/IMapAdapter.hpp"

namespace pac {

/** Le mapas de uma lista de caminhos; cada caminho pode ser um arquivo ou uma pasta de .txt. */
class FileMapAdapter final : public IMapAdapter {
public:
    /**
     * Parametro paths: arquivos (usados diretamente, sem validar a extensao) e/ou pastas (todos os
     * .txt dela, nao recursivo, em ordem alfabetica).
     */
    explicit FileMapAdapter(std::vector<std::string> paths) : paths_(std::move(paths)) {}

    /**
     * Le o conteudo de cada arquivo. Arquivos que nao abrem geram aviso em stderr e sao ignorados.
     * Retorno: mapas em texto, na ordem dos caminhos informados.
     */
    std::vector<MapSource> loadAll() override;

private:
    std::vector<std::string> paths_;
};

} // namespace pac
