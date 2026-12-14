// "Comunicação" da versão sequencial: um bloco só, com as bordas copiadas dentro dele mesmo.
// comm_mpi.hpp oferece as mesmas funções, e o motor não percebe a diferença.
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "core/domain.hpp"
#include "core/grid.hpp"

namespace cellsim {

// Região de uma troca de bordas no eixo "axis", começando na posição "at" desse eixo e com a
// largura da moldura. Nos eixos já trocados, inclui os ghosts; nos que faltam, só células reais.
// É assim que os cantos recebem o valor certo sem cópias diagonais.
inline Box halo_slab(const Vec3& size, const Vec3& ghost, std::size_t axis, int at) {
  Box box{{0, 0, 0}, size};
  for (std::size_t done = 0; done < axis; ++done) {
    box.lo[done] = -ghost[done];
    box.hi[done] = size[done] + ghost[done];
  }
  box.lo[axis] = at;
  box.hi[axis] = at + ghost[axis];
  return box;
}

// Bordas periódicas em um eixo que não foi dividido: o fim encosta no começo do próprio bloco.
template <class T>
void wrap_axis(Grid<T>& grid, std::size_t axis) {
  const Vec3 n = grid.size(), g = grid.ghost();
  const auto copy = [&](int from, int to) {
    const Box src = halo_slab(n, g, axis, from);
    const std::ptrdiff_t shift = [&] {
      Vec3 d{0, 0, 0};
      d[axis] = to - from;
      return grid.offset(d);
    }();
    for (int z = src.lo[2]; z < src.hi[2]; ++z)
      for (int y = src.lo[1]; y < src.hi[1]; ++y)
        for (int x = src.lo[0]; x < src.hi[0]; ++x) {
          T* cell = &grid(x, y, z);
          cell[shift] = *cell;
        }
  };
  if (g[axis] == 0) return;
  copy(n[axis] - g[axis], -g[axis]);  // fim -> ghost do início
  copy(0, n[axis]);                   // início -> ghost do fim
}

// Tempo gasto em comunicação por um processo, incluída a espera pelos outros.
struct CommTimes {
  double halo = 0;    // troca de bordas
  double reduce = 0;  // soma das contagens
};

class SerialComm {
 public:
  explicit SerialComm(const Vec3& global) : domain_(Domain::whole(global)) {}
  // Mesma forma de construir da versão MPI, que precisa da largura da moldura.
  SerialComm(const Vec3& global, const Vec3&) : SerialComm(global) {}

  const Domain& domain() const { return domain_; }
  Vec3 process_grid() const { return {1, 1, 1}; }
  int processes() const { return 1; }
  bool is_root() const { return true; }

  CommTimes times() const { return {}; }  // não há comunicação
  // Um valor de cada processo, reunidos no principal.
  std::vector<double> collect(double value) const { return {value}; }

  template <class T>
  void exchange(Grid<T>& grid) const {
    for (std::size_t axis = 0; axis < 3; ++axis) wrap_axis(grid, axis);
  }

  // Soma entre processos. Com um só processo, os valores locais já são os totais.
  // std::span é uma "janela" sobre um vetor existente: ponteiro e tamanho, sem copiar dados.
  void sum(std::span<std::int64_t>) const {}

  // Reúne no processo principal os pedaços de uma região. Aqui só existe um pedaço.
  std::vector<std::uint8_t> gather(const Vec3&, const Vec3&, std::vector<std::uint8_t> piece) const {
    return piece;
  }

 private:
  Domain domain_;
};

}  // namespace cellsim
