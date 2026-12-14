// Relação entre o bloco local de um processo e a grade inteira.
#pragma once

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

}  // namespace cellsim
