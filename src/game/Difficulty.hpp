#pragma once
// Progressao de dificuldade: todos os parametros que mudam de fase para fase ficam aqui.
// Para ajustar o balanceamento, mexa apenas em forLevel().
#include <algorithm>

namespace pac {

/**
 * Conjunto de parametros de dificuldade de uma fase (velocidades, duracoes e liberacao dos fantasmas).
 */
struct Difficulty {
    int tickMs{125};           // duracao de um passo do jogo (menor = tudo mais rapido)
    float ghostSpeed{0.70f};   // passos do fantasma por passo do jogador (1.0 = mesma velocidade)
    int frightTicks{56};       // duracao do efeito da pastilha de poder (em passos)
    int scatterTicks{56};      // fase de dispersao (fantasmas vao para os cantos)
    int chaseTicks{160};       // fase de perseguicao
    float releaseScale{1.0f};  // multiplica a % de pontos comidos que libera cada fantasma da casa

    // Velocidade = tempo entre duas execucoes da entidade (cada execucao anda SEMPRE 1 celula):
    // quanto MAIOR o periodo, MENOR a velocidade.
    /** Retorno: periodo do jogador em ms (igual ao tickMs). */
    float playerPeriodMs() const { return static_cast<float>(tickMs); }
    /** Retorno: periodo base dos fantasmas em ms (tickMs / ghostSpeed; maior que o do jogador). */
    float ghostPeriodMs() const { return static_cast<float>(tickMs) / ghostSpeed; }

    /**
     * Calcula a dificuldade de uma fase; cada parametro evolui com limite minimo/maximo.
     *
     * Parametro level: numero da fase (1, 2, 3, ...); valores menores que 1 sao tratados como 1.
     * Retorno: Difficulty com os parametros da fase.
     */
    static Difficulty forLevel(int level) {
        const int n = std::max(0, level - 1); // niveis ja vencidos
        Difficulty d;
        d.tickMs       = std::max(80, 125 - 5 * n);            // 125 ms -> 80 ms (nivel 10)
        d.ghostSpeed   = std::min(1.00f, 0.70f + 0.05f * n);   // 70% -> 100% da velocidade do jogador (nivel 7)
        d.frightTicks  = std::max(8, 56 - 6 * n);              // 7 s -> ~1 s
        d.scatterTicks = std::max(16, 56 - 6 * n);             // menos tempo de folga
        d.chaseTicks   = std::min(400, 160 + 20 * n);          // mais tempo perseguindo
        d.releaseScale = std::max(0.30f, 1.0f - 0.10f * n);    // % de saida: 100% -> 30% do valor base (fase 8)
        return d;
    }
};

} // namespace pac
