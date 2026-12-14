// Vizinhanças como listas de deslocamentos. O motor só percorre a lista, sem saber se é 2D ou 3D.
#pragma once

#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/grid.hpp"

namespace cellsim {

struct Neighborhood {
  std::vector<Vec3> offsets;
  Vec3 ghost;  // largura da moldura necessária em cada eixo
};

// moore:       todas as células que encostam, inclusive em diagonal (8 em 2D, 26 em 3D)
// von_neumann: só as que compartilham um lado ou face (4 em 2D, 6 em 3D)
// triangular:  rede com 6 vizinhas à mesma distância, só em 2D. Guardamos a rede em uma grade
//              quadrada em que cada linha está deslocada meia célula em relação à anterior; nessas
//              coordenadas inclinadas, as vizinhas são as 4 laterais e duas das diagonais.
inline Neighborhood make_neighborhood(const std::string& name, int dims) {
  if (dims != 2 && dims != 3) throw std::invalid_argument("a grade deve ter 2 ou 3 dimensões");
  if (name != "moore" && name != "von_neumann" && name != "triangular")
    throw std::invalid_argument("vizinhança desconhecida: " + name);
  if (name == "triangular" && dims != 2) throw std::invalid_argument("a vizinhança triangular só existe em 2D");

  Neighborhood result{{}, {1, 1, dims == 3 ? 1 : 0}};
  const int rz = result.ghost[2];
  for (int dz = -rz; dz <= rz; ++dz)
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) {
        const int distance = std::abs(dx) + std::abs(dy) + std::abs(dz);
        if (distance == 0) continue;
        if (name == "von_neumann" && distance > 1) continue;
        if (name == "triangular" && dx == dy) continue;  // exclui (1,1) e (-1,-1)
        result.offsets.push_back({dx, dy, dz});
      }
  return result;
}

}  // namespace cellsim
