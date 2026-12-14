// Motor do autômato celular. Não conhece nenhuma doença nem sabe se há um ou vários processos.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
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

  Engine(D disease, const Domain& domain, Neighborhood neighborhood, std::uint64_t seed, Comm comm)
      : disease_(std::move(disease)),
        domain_(domain),
        neighborhood_(std::move(neighborhood)),
        seed_(seed),
        comm_(std::move(comm)),
        current_(domain.local, neighborhood_.ghost),
        next_(domain.local, neighborhood_.ghost),
        sums_(static_cast<std::size_t>(domain.local[0])) {
    for (const Vec3& d : neighborhood_.offsets) offsets_.push_back(current_.offset(d));
    // Canal e grupo dependem só do estado; são calculados uma vez para os 256 possíveis.
    for (int s = 0; s < 256; ++s) {
      const int channel = disease_.channel(static_cast<State>(s));
      weight_[s] = channel < 0 ? 0u : 1u << (8 * channel);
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
    std::array<std::int64_t, 256> by_state{};
    for (int z = 0; z < domain_.local[2]; ++z)
      for (int y = 0; y < domain_.local[1]; ++y) {
        const State* row = current_.data() + current_.index(0, y, z);
        for (int x = 0; x < domain_.local[0]; ++x) ++by_state[row[x]];
      }
    std::array<std::int64_t, kGroups> total{};
    for (std::size_t s = 0; s < 256; ++s)
      if (by_state[s] > 0) total[static_cast<std::size_t>(group_[s])] += by_state[s];
    comm_.sum(total);
    return total;
  }

  std::uint32_t step_count() const { return step_; }
  const D& disease() const { return disease_; }
  const Domain& domain() const { return domain_; }
  const Grid<State>& state() const { return current_; }
  Grid<State>& state() { return current_; }

 private:
  std::uint64_t cell_id(int x, int y, int z) const {
    return static_cast<std::uint64_t>(domain_.global_index(x, y, z));
  }

  // Soma os vizinhos de uma linha inteira. Os até 4 canais viajam juntos em um uint32, com 8 bits
  // cada: uma única soma atualiza todos. Cabe com folga, pois há no máximo 26 vizinhos.
  void count_row(const State* row, int nx) {
    std::fill(sums_.begin(), sums_.end(), 0u);
    std::uint32_t* sums = sums_.data();
    for (const std::ptrdiff_t offset : offsets_) {
      const State* neighbor = row + offset;
      for (int x = 0; x < nx; ++x) sums[x] += weight_[neighbor[x]];
    }
  }

  static Counts<kChannels> unpack(std::uint32_t packed) {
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
  Domain domain_;
  Neighborhood neighborhood_;
  std::uint64_t seed_;
  Comm comm_;
  Grid<State> current_, next_;
  std::vector<std::uint32_t> sums_;
  std::vector<std::ptrdiff_t> offsets_;
  std::array<std::uint32_t, 256> weight_{};
  std::array<int, 256> group_{};
  std::uint32_t step_ = 0;
};

}  // namespace cellsim
