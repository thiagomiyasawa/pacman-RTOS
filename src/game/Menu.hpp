#pragma once
// Lista de opcoes com uma selecionada (usada no menu principal e no de pausa).
// Nao desenha nada.
#include <string>
#include <utility>
#include <vector>

namespace pac {

/**
 * Menu de opcoes com selecao circular.
 */
class Menu {
public:
    /** Construtor. Parametro items: textos das opcoes (nao pode ser vazio, senao move() divide por zero). */
    explicit Menu(std::vector<std::string> items) : items_(std::move(items)) {}

    /**
     * Move a selecao com wrap-around (volta ao inicio/fim da lista).
     *
     * Parametro delta: deslocamento (+1 = proxima opcao, -1 = anterior).
     */
    void move(int delta) {
        const int n = static_cast<int>(items_.size());
        selected_ = ((selected_ + delta) % n + n) % n;
    }
    /** Volta a selecao para a primeira opcao. */
    void reset() { selected_ = 0; }

    /** Retorno: indice da opcao selecionada. */
    int selected() const { return selected_; }
    /** Retorno: lista de textos das opcoes. */
    const std::vector<std::string>& items() const { return items_; }

private:
    std::vector<std::string> items_;
    int selected_{0};
};

} // namespace pac
