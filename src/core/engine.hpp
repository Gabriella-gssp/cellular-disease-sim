// Motor do autômato celular. Não conhece nenhuma doença nem sabe se há um ou vários processos.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/disease.hpp"
#include "core/domain.hpp"
#include "core/grid.hpp"
#include "core/neighborhood.hpp"

namespace cellsim {

// A doença (D) e a comunicação (Comm) são parâmetros de template, e não classes com funções
// virtuais. O compilador gera um motor por combinação e embute D::next dentro do laço; uma
// função virtual custaria uma chamada indireta por célula, em bilhões de células.
template <Disease D, class Comm>
class Engine {
 public:
  static constexpr int kChannels = D::channels;
  static constexpr std::size_t kGroups = D::groups.size();

  // Inteiro que carrega todos os canais, com 8 bits para cada um. Com até 2 canais, 16 bits
  // bastam, e uma instrução vetorial soma o dobro de células. conditional_t escolhe o tipo na
  // compilação, conforme a doença.
  using Packed = std::conditional_t<(kChannels <= 2), std::uint16_t, std::uint32_t>;

  Engine(D disease, Comm comm, Neighborhood neighborhood, std::uint64_t seed)
      : disease_(std::move(disease)),
        comm_(std::move(comm)),
        domain_(comm_.domain()),
        neighborhood_(std::move(neighborhood)),
        seed_(seed),
        current_(domain_.local, neighborhood_.ghost),
        next_(domain_.local, neighborhood_.ghost),
        sums_(static_cast<std::size_t>(domain_.local[0])),
        weights_(static_cast<std::size_t>(domain_.local[0] + 2 * neighborhood_.ghost[0])) {
    // Agrupa as vizinhas por linha da grade: 3 linhas em 2D e 9 em 3D, na vizinhança de Moore.
    for (const Vec3& d : neighborhood_.offsets) {
      const std::ptrdiff_t row = current_.offset({0, d[1], d[2]});
      auto found = std::find_if(rows_.begin(), rows_.end(), [&](const RowOffsets& r) { return r.row == row; });
      if (found == rows_.end()) found = rows_.insert(rows_.end(), RowOffsets{row, {}});
      found->dx.push_back(d[0]);
    }
    // Canal e grupo dependem só do estado; são calculados uma vez para os 256 possíveis.
    for (int s = 0; s < 256; ++s) {
      const int channel = disease_.channel(static_cast<State>(s));
      weight_[s] = static_cast<Packed>(channel < 0 ? 0u : 1u << (8 * channel));
      group_[s] = disease_.group(static_cast<State>(s));
    }
    // O passo 0 do gerador fica reservado para o estado inicial.
    for_each_cell([&](int x, int y, int z) {
      CellRng rng(seed_, cell_id(x, y, z), 0);
      current_(x, y, z) = disease_.init(rng);
    });
  }

  void step() {
    comm_.exchange(current_);
    ++step_;
    const int nx = domain_.local[0];
    for (int z = 0; z < domain_.local[2]; ++z)
      for (int y = 0; y < domain_.local[1]; ++y) {
        const State* row = current_.data() + current_.index(0, y, z);
        State* out = next_.data() + next_.index(0, y, z);
        count_row(row, nx);
        for (int x = 0; x < nx; ++x) {
          CellRng rng(seed_, cell_id(x, y, z), step_);
          out[x] = disease_.next(row[x], unpack(sums_[static_cast<std::size_t>(x)]), rng);
        }
      }
    // Buffer duplo: todas as células leram a geração antiga, e só agora as grades trocam de
    // papel. O swap troca ponteiros internos, sem copiar células.
    std::swap(current_, next_);
  }

  // Total de células em cada grupo, na grade inteira.
  std::array<std::int64_t, kGroups> count_groups() const {
    // Quatro contadores alternados por estado. Com um só, células seguidas no mesmo estado
    // atualizariam a mesma posição de memória, e cada soma teria de esperar a anterior.
    std::array<std::array<std::int64_t, 256>, 4> by_state{};
    for (int z = 0; z < domain_.local[2]; ++z)
      for (int y = 0; y < domain_.local[1]; ++y) {
        const State* row = current_.data() + current_.index(0, y, z);
        for (int x = 0; x < domain_.local[0]; ++x) ++by_state[static_cast<std::size_t>(x) % 4][row[x]];
      }
    std::array<std::int64_t, kGroups> total{};
    for (std::size_t s = 0; s < 256; ++s)
      for (const auto& part : by_state)
        if (part[s] > 0) total[static_cast<std::size_t>(group_[s])] += part[s];
    comm_.sum(total);
    return total;
  }

  // Grupo de cada célula de uma região da grade inteira, com x variando mais rápido. O resultado
  // completo existe só no processo principal; todos precisam chamar a função.
  std::vector<std::uint8_t> gather_groups(const Vec3& origin, const Vec3& size) const {
    const Box box = intersect(domain_, origin, size);
    std::vector<std::uint8_t> piece;
    piece.reserve(static_cast<std::size_t>(volume(box.size())));
    const Vec3 o = domain_.origin;
    for (int z = box.lo[2]; z < box.hi[2]; ++z)
      for (int y = box.lo[1]; y < box.hi[1]; ++y)
        for (int x = box.lo[0]; x < box.hi[0]; ++x)
          piece.push_back(static_cast<std::uint8_t>(group_[current_(x - o[0], y - o[1], z - o[2])]));
    return comm_.gather(origin, size, std::move(piece));
  }

  std::uint32_t step_count() const { return step_; }
  const D& disease() const { return disease_; }
  const Domain& domain() const { return domain_; }
  const Comm& comm() const { return comm_; }
  const Grid<State>& state() const { return current_; }
  Grid<State>& state() { return current_; }

 private:
  std::uint64_t cell_id(int x, int y, int z) const {
    return static_cast<std::uint64_t>(domain_.global_index(x, y, z));
  }

  // Soma os vizinhos de uma linha inteira. Os canais viajam juntos em um Packed: uma única soma
  // atualiza todos. Cabe com folga nos 8 bits de cada um, pois há no máximo 26 vizinhos.
  //
  // Para cada linha vizinha, primeiro traduz os estados em pesos (consulta à tabela) e depois soma
  // os pesos deslocados. Assim cada linha passa pela tabela uma vez só, e não uma vez por vizinha,
  // e o laço de somas, sem consultas, é convertido pelo compilador em instruções vetoriais (SIMD).
  void count_row(const State* row, int nx) {
    std::fill(sums_.begin(), sums_.end(), Packed{0});
    Packed* sums = sums_.data();
    const int ghost = neighborhood_.ghost[0];
    for (const RowOffsets& r : rows_) {
      const State* states = row + r.row;
      Packed* weights = weights_.data() + ghost;  // weights[-ghost] é o primeiro elemento
      for (int x = -ghost; x < nx + ghost; ++x) weights[x] = weight_[states[x]];
      for (const int dx : r.dx) {
        const Packed* shifted = weights + dx;
        for (int x = 0; x < nx; ++x) sums[x] = static_cast<Packed>(sums[x] + shifted[x]);
      }
    }
  }

  // Vizinhas que ficam em uma mesma linha da grade.
  struct RowOffsets {
    std::ptrdiff_t row;   // deslocamento até a linha
    std::vector<int> dx;  // posições dentro dela
  };

  static Counts<kChannels> unpack(Packed packed) {
    Counts<kChannels> counts;
    for (int c = 0; c < kChannels; ++c)
      counts[static_cast<std::size_t>(c)] = static_cast<int>((packed >> (8 * c)) & 0xFFu);
    return counts;
  }

  template <class F>
  void for_each_cell(F&& f) const {
    for (int z = 0; z < domain_.local[2]; ++z)
      for (int y = 0; y < domain_.local[1]; ++y)
        for (int x = 0; x < domain_.local[0]; ++x) f(x, y, z);
  }

  // A ordem importa: os membros são construídos na sequência em que aparecem aqui.
  D disease_;
  Comm comm_;
  Domain domain_;
  Neighborhood neighborhood_;
  std::uint64_t seed_;
  Grid<State> current_, next_;
  std::vector<Packed> sums_, weights_;
  std::vector<RowOffsets> rows_;
  std::array<Packed, 256> weight_{};
  std::array<int, 256> group_{};
  std::uint32_t step_ = 0;
};

}  // namespace cellsim
