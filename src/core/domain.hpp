// Divisão da grade entre processos e relação entre o bloco local e a grade inteira.
#pragma once

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>

#include "core/grid.hpp"

namespace cellsim {

struct Domain {
  Vec3 global;  // tamanho da grade inteira
  Vec3 local;   // tamanho do bloco deste processo
  Vec3 origin;  // coordenada global da primeira célula do bloco

  // Na versão sequencial, o bloco é a própria grade.
  static Domain whole(const Vec3& global) { return {global, global, {0, 0, 0}}; }

  // Número único da célula na grade inteira. Alimenta o gerador aleatório, então não pode
  // depender da divisão entre processos. São 64 bits porque 2000³ já não cabe em 32.
  std::int64_t global_index(int x, int y, int z) const {
    return (origin[0] + x) +
           static_cast<std::int64_t>(global[0]) *
               ((origin[1] + y) + static_cast<std::int64_t>(global[1]) * (origin[2] + z));
  }
};

// Trecho de um eixo: primeira célula e quantidade.
struct Range {
  int start, size;
};

// Divide n células em partes quase iguais. O resto vai para as primeiras, uma célula a mais cada,
// como partition_rows fazia no Game of Life.
inline Range split_axis(int n, int parts, int index) {
  const int base = n / parts, extra = n % parts;
  return {index * base + std::min(index, extra), base + (index < extra ? 1 : 0)};
}

// Bloco do processo que ocupa a posição "coords" na grade de processos.
inline Domain block_of(const Vec3& global, const Vec3& processes, const Vec3& coords) {
  Domain d{global, {}, {}};
  for (std::size_t a = 0; a < 3; ++a) {
    const Range r = split_axis(global[a], processes[a], coords[a]);
    d.origin[a] = r.start;
    d.local[a] = r.size;
  }
  return d;
}

// Parte de uma região (em coordenadas globais) que cai dentro do bloco. Pode ser vazia.
struct Box {
  Vec3 lo, hi;  // hi não é incluído
  Vec3 size() const { return {hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}; }
};
inline Box intersect(const Domain& d, const Vec3& origin, const Vec3& size) {
  Box box{};
  for (std::size_t a = 0; a < 3; ++a) {
    box.lo[a] = std::max(origin[a], d.origin[a]);
    box.hi[a] = std::max(box.lo[a], std::min(origin[a] + size[a], d.origin[a] + d.local[a]));
  }
  return box;
}

// Um eixo sem ghosts não troca bordas (z em 2D) e por isso não pode ser cortado. Nos outros, o
// menor bloco precisa ter ao menos a largura da moldura.
inline bool process_grid_fits(const Vec3& global, const Vec3& ghost, const Vec3& processes) {
  for (std::size_t a = 0; a < 3; ++a)
    if (processes[a] < 1 ||
        (processes[a] > 1 && (ghost[a] == 0 || global[a] / processes[a] < ghost[a])))
      return false;
  return true;
}

// Escolhe quantos processos colocar em cada eixo, testando todas as fatorações possíveis.
// Vence a que troca menos células de borda por processo. No empate, prefere não cortar x e
// depois y: bordas em x ficam espalhadas na memória e são as mais caras de copiar.
inline Vec3 choose_process_grid(const Vec3& global, const Vec3& ghost, int processes) {
  Vec3 best{0, 0, 0};
  std::int64_t best_cost = std::numeric_limits<std::int64_t>::max();
  for (int px = 1; px <= processes; ++px) {
    if (processes % px != 0) continue;
    for (int py = 1; py <= processes / px; ++py) {
      if ((processes / px) % py != 0) continue;
      const Vec3 p{px, py, processes / px / py};
      if (!process_grid_fits(global, ghost, p)) continue;
      Vec3 block{};
      for (std::size_t a = 0; a < 3; ++a) block[a] = (global[a] + p[a] - 1) / p[a];  // maior bloco do eixo
      std::int64_t cost = 0;
      for (std::size_t a = 0; a < 3; ++a)
        if (p[a] > 1) cost += 2 * static_cast<std::int64_t>(ghost[a]) * (volume(block) / block[a]);
      if (cost < best_cost) {
        best_cost = cost;
        best = p;
      }
    }
  }
  if (best[0] == 0)
    throw std::invalid_argument("a grade é pequena demais para " + std::to_string(processes) + " processos");
  return best;
}

}  // namespace cellsim
