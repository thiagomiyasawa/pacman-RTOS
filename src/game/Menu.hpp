#pragma once
// Lista de opcoes com uma selecionada (usada no menu principal e no de pausa).
// Nao desenha nada.
#include <string>
#include <utility>
#include <vector>

namespace pac {

class Menu {
public:
    explicit Menu(std::vector<std::string> items) : items_(std::move(items)) {}

    void move(int delta) {
        const int n = static_cast<int>(items_.size());
        selected_ = ((selected_ + delta) % n + n) % n;
    }
    void reset() { selected_ = 0; }

    int selected() const { return selected_; }
    const std::vector<std::string>& items() const { return items_; }

private:
    std::vector<std::string> items_;
    int selected_{0};
};

} // namespace pac
