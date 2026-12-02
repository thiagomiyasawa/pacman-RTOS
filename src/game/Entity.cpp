#include "game/Entity.hpp"

namespace pac {

/** Inicializa posicao atual/anterior/origem e direcao com os valores iniciais, guardando-os para reset(). */
Entity::Entity(int sx, int sy, int sdx, int sdy)
    : x_(sx), y_(sy), px_(sx), py_(sy), ox_(sx), oy_(sy), dx_(sdx), dy_(sdy),
      startX_(sx), startY_(sy), startDx_(sdx), startDy_(sdy) {}

/** Restaura posicao, direcao e dados de movimento iniciais e publica o estado. */
void Entity::reset() {
    x_ = px_ = ox_ = startX_;
    y_ = py_ = oy_ = startY_;
    moveStartUs_ = 0;
    periodUs_ = 1.0f; // movimento "ja terminado": desenha parado na celula
    dx_ = startDx_;
    dy_ = startDy_;
    publish();
}

/**
 * Aplica o Move: atualiza a direcao (se m.setDir) e anda uma celula (se m.dir >= 0),
 * registrando origem, instante e duracao do movimento para a interpolacao. Publica ao final.
 */
void Entity::apply(const Move& m, std::int64_t nowUs, float periodMs) {
    beginStep();
    if (m.setDir) {
        dx_ = m.newDx;
        dy_ = m.newDy;
    }
    if (m.dir >= 0) {
        ox_ = x_;
        oy_ = y_;
        moveDir(m.dir, maze_->width());
        moveStartUs_ = nowUs;
        periodUs_ = periodMs * 1000.0f;
    }
    publish();
}

/** Pede ao mapa compartilhado para mover esta entidade uma celula (com wrap horizontal); retorna se conseguiu. */
bool Entity::stepInMaze(int d, bool door, bool avoidGhosts) {
    const int w = maze_->width();
    return maze_->moveEntity(id_, x_, y_, (x_ + kDX[d] + w) % w, y_ + kDY[d], door, avoidGhosts);
}

/** Atualiza a direcao para d e avanca uma celula localmente (wrap em x); nao consulta o mapa. */
void Entity::moveDir(int d, int mazeWidth) {
    dx_ = kDX[d];
    dy_ = kDY[d];
    x_ = (x_ + dx_ + mazeWidth) % mazeWidth;
    y_ += dy_;
}

/** Escreve o DrawInfo atual no estado compartilhado, se houver view ligada. */
void Entity::publish() {
    if (view_) view_->write(makeDrawInfo());
}

/** Preenche o DrawInfo com posicao, origem, tempo do movimento e direcao; describe() define o sprite. */
DrawInfo Entity::makeDrawInfo() const {
    DrawInfo info;
    info.x = x_;
    info.y = y_;
    info.prevX = ox_;
    info.prevY = oy_;
    info.moveStartUs = moveStartUs_;
    info.periodUs = periodUs_;
    info.dx = dx_;
    info.dy = dy_;
    describe(info);
    return info;
}

} // namespace pac
