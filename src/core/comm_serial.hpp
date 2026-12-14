// "Comunicação" da versão sequencial: as bordas periódicas são copiadas dentro do próprio bloco.
// A versão MPI oferecerá as mesmas funções, e o motor não percebe a diferença.
#pragma once

#include <cstdint>
#include <span>

#include "core/grid.hpp"

namespace cellsim {

class SerialComm {
 public:
  // Preenche os ghosts um eixo por vez. Cada eixo copia também os ghosts já preenchidos nos
  // eixos anteriores; é assim que os cantos recebem o valor certo sem cópias diagonais.
  template <class T>
  void exchange(Grid<T>& grid) const {
    const Vec3 n = grid.size(), g = grid.ghost();
    for (int axis = 0; axis < 3; ++axis) {
      Vec3 lo{0, 0, 0}, hi = n;
      for (int done = 0; done < axis; ++done) {
        lo[done] = -g[done];
        hi[done] = n[done] + g[done];
      }
      for (int layer = 1; layer <= g[axis]; ++layer) {
        copy_plane(grid, axis, n[axis] - layer, -layer, lo, hi);         // fim -> ghost do início
        copy_plane(grid, axis, layer - 1, n[axis] + layer - 1, lo, hi);  // início -> ghost do fim
      }
    }
  }

  // Soma entre processos. Com um só processo, os valores locais já são os totais.
  // std::span é uma "janela" sobre um vetor existente: ponteiro e tamanho, sem copiar dados.
  void sum(std::span<std::int64_t>) const {}

 private:
  template <class T>
  static void copy_plane(Grid<T>& grid, int axis, int from, int to, Vec3 lo, Vec3 hi) {
    lo[axis] = 0;
    hi[axis] = 1;
    Vec3 p;
    for (p[2] = lo[2]; p[2] < hi[2]; ++p[2])
      for (p[1] = lo[1]; p[1] < hi[1]; ++p[1])
        for (p[0] = lo[0]; p[0] < hi[0]; ++p[0]) {
          Vec3 src = p, dst = p;
          src[axis] = from;
          dst[axis] = to;
          grid(dst[0], dst[1], dst[2]) = grid(src[0], src[1], src[2]);
        }
  }
};

}  // namespace cellsim
