#include "game/Maze.hpp"

#include <algorithm>
#include <fstream>
#include <queue>
#include <sstream>

namespace pac {

// Le o arquivo inteiro e delega a validacao a loadFromText; em erro prefixa a mensagem com o caminho.
bool Maze::loadFromFile(const std::string& path, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = "nao foi possivel abrir '" + path + "'";
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (!loadFromText(ss.str(), error)) {
        error = path + ": " + error;
        return false;
    }
    return true;
}

// Passos: separa linhas (ignora vazias e ';'), iguala larguras, valida caracteres e marcadores
// (P, X, 1, 2, 3 exatamente uma vez), exige ao menos um ponto e confere por BFS que todos os pontos
// sao alcancaveis pelo jogador. Marcadores viram espaco no layout. So instala o mapa se tudo for valido.
bool Maze::loadFromText(const std::string& text, std::string& error) {
    std::vector<std::string> rows;
    {
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == ';') continue;
            rows.push_back(line);
        }
    }
    if (rows.empty()) { error = "mapa vazio"; return false; }

    // largura = linha mais longa; linhas menores sao completadas com espacos
    // (editores costumam cortar espacos do fim, o que apagaria o tunel das bordas)
    size_t maxLen = 0;
    for (const std::string& r : rows) maxLen = std::max(maxLen, r.size());
    for (std::string& r : rows) r.resize(maxLen, ' ');

    const int w = static_cast<int>(maxLen);
    const int h = static_cast<int>(rows.size());
    if (w < 5 || h < 5) { error = "mapa muito pequeno (minimo 5x5)"; return false; }

    Cell player{}, spawn[4]{};
    int found[5] = {0, 0, 0, 0, 0}; // P, X, 1, 2, 3
    int dots = 0;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            char& c = rows[y][x];
            switch (c) {
                case '#': case '-': case ' ': break;
                case '.': case 'o': ++dots; break;
                case 'P': player = {x, y}; ++found[0]; c = ' '; break;
                case 'X': spawn[0] = {x, y}; ++found[1]; c = ' '; break;
                case '1': case '2': case '3': spawn[c - '0'] = {x, y}; ++found[c - '0' + 1]; c = ' '; break;
                default:
                    error = std::string("caractere invalido '") + c + "' na linha " + std::to_string(y + 1) +
                            ", coluna " + std::to_string(x + 1);
                    return false;
            }
        }
    }

    const char* names[5] = {"P", "X", "1", "2", "3"};
    for (int i = 0; i < 5; ++i) {
        if (found[i] != 1) {
            error = std::string("o marcador '") + names[i] + "' deve aparecer exatamente uma vez (aparece " +
                    std::to_string(found[i]) + ")";
            return false;
        }
    }
    if (dots == 0) { error = "o mapa nao tem pontos"; return false; }

    // instala e valida que todos os pontos sao alcancaveis a partir do jogador
    layout_ = std::move(rows);
    w_ = w;
    h_ = h;
    player_ = player;
    for (int i = 0; i < 4; ++i) spawn_[i] = spawn[i];
    reset();

    std::vector<char> seen(static_cast<size_t>(w_) * h_, 0);
    std::queue<int> q;
    seen[player_.y * w_ + player_.x] = 1;
    q.push(player_.y * w_ + player_.x);
    while (!q.empty()) {
        const int cur = q.front();
        q.pop();
        for (int d = 0; d < 4; ++d) {
            const int nx = ((cur % w_) + kDX[d] + w_) % w_, ny = cur / w_ + kDY[d];
            if (!passable(nx, ny, false) || seen[ny * w_ + nx]) continue;
            seen[ny * w_ + nx] = 1;
            q.push(ny * w_ + nx);
        }
    }
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x)
            if ((layout_[y][x] == '.' || layout_[y][x] == 'o') && !seen[y * w_ + x]) {
                error = "o ponto em (coluna " + std::to_string(x + 1) + ", linha " + std::to_string(y + 1) +
                        ") nao e alcancavel pelo jogador";
                return false;
            }
    return true;
}

// Move o bit do id da celula de origem para a de destino, se o destino for passavel (e livre de
// outros fantasmas quando avoidGhosts).
bool Maze::moveEntity(int id, int fx, int fy, int tx, int ty, bool door, bool avoidGhosts) {
    if (!passable(tx, ty, door)) return false;
    if (avoidGhosts && ghostAt(tx, ty, id)) return false; // dois fantasmas nao ocupam a mesma celula
    occ_[idx(fx, fy)] &= static_cast<unsigned char>(~(1u << id));
    occ_[idx(tx, ty)] |= static_cast<unsigned char>(1u << id);
    return true;
}

// Limpa a ocupacao, restaura a grade a partir do layout original e recalcula os pontos.
void Maze::reset() {
    clearEntities();
    grid_ = layout_;
    dots_ = 0;
    for (const std::string& row : grid_)
        for (char c : row)
            if (c == '.' || c == 'o') ++dots_;
    totalDots_ = dots_;
}

// Parede nunca passa; porta so com door=true; x faz wrap; y fora da grade nao passa.
bool Maze::passable(int x, int y, bool door) const {
    if (w_ == 0) return false;
    x = (x % w_ + w_) % w_;
    if (y < 0 || y >= h_) return false;
    const char c = grid_[y][x];
    if (c == '#') return false;
    if (c == '-') return door;
    return true;
}

// BFS a partir da origem guardando, para cada celula, a direcao do primeiro passo (lambda expand:
// visita os 4 vizinhos nao visitados e propaga a direcao herdada).
int Maze::bfsDir(int sx, int sy, int tx, int ty) const {
    if (sx == tx && sy == ty) return -1;
    std::vector<int> first(static_cast<size_t>(w_) * h_, -2);
    std::queue<int> q;
    first[sy * w_ + sx] = -3;
    auto expand = [&](int cx, int cy, int inherit) {
        for (int d = 0; d < 4; ++d) {
            const int nx = (cx + kDX[d] + w_) % w_, ny = cy + kDY[d];
            if (!passable(nx, ny, true)) continue; // quem usa bfs (fantasmas) atravessa a porta
            const int idx = ny * w_ + nx;
            if (first[idx] != -2) continue;
            first[idx] = (inherit < 0) ? d : inherit;
            q.push(idx);
        }
    };
    expand(sx, sy, -1);
    while (!q.empty()) {
        const int cur = q.front();
        q.pop();
        if (cur == ty * w_ + tx) return first[cur];
        expand(cur % w_, cur / w_, first[cur]);
    }
    return -1;
}

// Troca '.' / 'o' por espaco e decrementa o contador; devolve o item comido ou 0.
char Maze::consume(int x, int y) {
    if (w_ == 0 || y < 0 || y >= h_) return 0;
    x = (x % w_ + w_) % w_;
    char& c = grid_[y][x];
    if (c != '.' && c != 'o') return 0;
    const char eaten = c;
    c = ' ';
    --dots_;
    return eaten;
}

} // namespace pac
