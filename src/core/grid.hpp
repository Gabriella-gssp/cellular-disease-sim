// Bloco da grade guardado por um processo, com uma moldura de células fantasma (ghosts).
//
// A grade tem sempre três eixos. Em 2D, nz = 1 e não há ghosts em z.
// Os dados ficam em um único vetor contínuo em que x varia mais rápido, depois y, depois z.
// Percorrer nessa ordem lê posições vizinhas da memória, o que aproveita o cache e o SIMD.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cellsim {

// Tamanho, posição ou largura nos três eixos, na ordem {x, y, z}.
using Vec3 = std::array<int, 3>;

inline std::int64_t volume(const Vec3& v) {
  return static_cast<std::int64_t>(v[0]) * v[1] * v[2];
}

// "template <class T>" gera uma versão da classe para cada tipo: uint8 para estados de célula
// e, mais tarde, float para campos contínuos como oxigênio.
template <class T>
class Grid {
 public:
  Grid(const Vec3& size, const Vec3& ghost)
      : size_(size),
        ghost_(ghost),
        stride_y_(size[0] + 2 * ghost[0]),
        stride_z_(stride_y_ * (size[1] + 2 * ghost[1])),
        data_(static_cast<std::size_t>(stride_z_ * (size[2] + 2 * ghost[2]))) {}

  const Vec3& size() const { return size_; }
  const Vec3& ghost() const { return ghost_; }

  // Posição no vetor. As coordenadas vão de 0 a size-1 nas células reais; -1 e size são ghosts.
  std::ptrdiff_t index(int x, int y, int z) const {
    return (x + ghost_[0]) + (y + ghost_[1]) * stride_y_ + (z + ghost_[2]) * stride_z_;
  }
  // Deslocamento, no vetor, até a célula que está a (dx, dy, dz) de distância.
  std::ptrdiff_t offset(const Vec3& d) const { return d[0] + d[1] * stride_y_ + d[2] * stride_z_; }

  T& operator()(int x, int y, int z) { return data_[static_cast<std::size_t>(index(x, y, z))]; }
  const T& operator()(int x, int y, int z) const {
    return data_[static_cast<std::size_t>(index(x, y, z))];
  }
  T* data() { return data_.data(); }
  const T* data() const { return data_.data(); }

 private:
  Vec3 size_, ghost_;
  std::ptrdiff_t stride_y_, stride_z_;
  std::vector<T> data_;
};

}  // namespace cellsim
