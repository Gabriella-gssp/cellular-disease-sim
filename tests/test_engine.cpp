#include <doctest/doctest.h>

#include <cmath>
#include <cstdlib>
#include <vector>

#include "core/comm_serial.hpp"
#include "core/engine.hpp"
#include "diseases/game_of_life.hpp"
#include "diseases/hiv.hpp"

using namespace cellsim;

namespace {

int wrap(int i, int n) { return ((i % n) + n) % n; }

template <class D>
Engine<D, SerialComm> make_engine(const D& disease, const Vec3& size, const char* neighborhood, int dims,
                                  std::uint64_t seed) {
  return {disease, SerialComm(size), make_neighborhood(neighborhood, dims), seed};
}

template <class D>
std::vector<State> cells_of(const Engine<D, SerialComm>& engine) {
  const Vec3 n = engine.domain().local;
  std::vector<State> cells;
  for (int z = 0; z < n[2]; ++z)
    for (int y = 0; y < n[1]; ++y)
      for (int x = 0; x < n[0]; ++x) cells.push_back(engine.state()(x, y, z));
  return cells;
}

// Oráculo: a forma mais direta de simular, sem ghosts, sem contagem por linha e sem pesos.
// É lento e fácil de conferir a olho. Se o motor concordar com ele, as otimizações estão certas.
template <class D>
std::vector<State> oracle(const D& d, const Vec3& n, const char* neighborhood, int dims,
                          std::uint64_t seed, int steps) {
  const std::string kind = neighborhood;
  // Escrita de forma independente da lista de deslocamentos do motor.
  const auto is_neighbor = [&](int dx, int dy, int dz) {
    const int distance = std::abs(dx) + std::abs(dy) + std::abs(dz);
    if (distance == 0 || (dims == 2 && dz != 0)) return false;
    if (kind == "von_neumann") return distance == 1;
    if (kind == "triangular") return distance == 1 || dx + dy == 0;
    return true;
  };
  const auto at = [&](int x, int y, int z) {
    return static_cast<std::size_t>(wrap(x, n[0]) + n[0] * (wrap(y, n[1]) + n[1] * wrap(z, n[2])));
  };
  std::vector<State> now(static_cast<std::size_t>(volume(n))), after(now.size());
  for (std::size_t i = 0; i < now.size(); ++i) {
    CellRng rng(seed, i, 0);
    now[i] = d.init(rng);
  }
  for (int t = 1; t <= steps; ++t) {
    for (int z = 0; z < n[2]; ++z)
      for (int y = 0; y < n[1]; ++y)
        for (int x = 0; x < n[0]; ++x) {
          Counts<D::channels> counts{};
          for (int dz = -1; dz <= 1; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
              for (int dx = -1; dx <= 1; ++dx) {
                if (!is_neighbor(dx, dy, dz)) continue;
                const int c = d.channel(now[at(x + dx, y + dy, z + dz)]);
                if (c >= 0) ++counts[static_cast<std::size_t>(c)];
              }
          CellRng rng(seed, at(x, y, z), static_cast<std::uint32_t>(t));
          after[at(x, y, z)] = d.next(now[at(x, y, z)], counts, rng);
        }
    now.swap(after);
  }
  return now;
}

template <class D>
void check_against_oracle(const D& d, const Vec3& size, const char* neighborhood, int dims, int steps) {
  CAPTURE(neighborhood);
  CAPTURE(dims);
  auto engine = make_engine(d, size, neighborhood, dims, 99);
  for (int s = 0; s < steps; ++s) engine.step();
  CHECK(cells_of(engine) == oracle(d, size, neighborhood, dims, 99, steps));
}

}  // namespace

TEST_CASE("motor concorda com o oráculo em 2D e 3D") {
  // p_repl e p_infec altos exercitam as regras aleatórias em todos os passos.
  const Hiv hiv{4, 4, 0.02, 0.7, 0.01};
  check_against_oracle(hiv, {37, 23, 1}, "moore", 2, 40);
  check_against_oracle(hiv, {37, 23, 1}, "von_neumann", 2, 40);
  check_against_oracle(Hiv{4, 3, 0.02, 0.7, 0.01}, {37, 23, 1}, "triangular", 2, 40);
  check_against_oracle(Hiv{4, 13, 0.005, 0.7, 0.01}, {13, 11, 9}, "moore", 3, 30);
  check_against_oracle(Hiv{4, 3, 0.005, 0.7, 0.01}, {13, 11, 9}, "von_neumann", 3, 30);
  check_against_oracle(GameOfLife{0.3}, {31, 29, 1}, "moore", 2, 50);
}

TEST_CASE("mesma seed repete a simulação; outra seed muda") {
  const Hiv hiv{4, 4, 0.05, 0.99, 1e-3};
  auto a = make_engine(hiv, {50, 50, 1}, "moore", 2, 5);
  auto b = make_engine(hiv, {50, 50, 1}, "moore", 2, 5);
  auto c = make_engine(hiv, {50, 50, 1}, "moore", 2, 6);
  for (int s = 0; s < 30; ++s) { a.step(); b.step(); c.step(); }
  CHECK(cells_of(a) == cells_of(b));
  CHECK(cells_of(a) != cells_of(c));
}

TEST_CASE("onda inicial do HIV avança exatamente uma célula por semana") {
  // Até a semana tau+1, uma célula está saudável se, e só se, não havia A1 a até t células dela.
  const int n = 60, tau = 4;
  auto engine = make_engine(Hiv{tau, 4, 0.004, 0.99, 1e-5}, {n, n, 1}, "moore", 2, 3);
  const std::vector<State> start = cells_of(engine);
  for (int t = 1; t <= tau + 1; ++t) {
    engine.step();
    bool ok = true;
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x) {
        bool reached = false;
        for (int dy = -t; dy <= t; ++dy)
          for (int dx = -t; dx <= t; ++dx)
            reached = reached || start[static_cast<std::size_t>(wrap(x + dx, n) + n * wrap(y + dy, n))] != 0;
        ok = ok && (engine.state()(x, y, 0) == Hiv::kHealthy) == !reached;
      }
    CHECK(ok);
  }
}

TEST_CASE("fração saudável inicial segue (1 - p_hiv)^((2t+1)^D)") {
  // A tolerância é de 4 desvios-padrão entre simulações, medidos com 60 seeds no pior passo
  // (0,0026 em 2D e 0,0054 em 3D). A média dessas 60 seeds não mostrou viés.
  const auto check = [](const Vec3& size, int dims, int r, double p_hiv, double tolerance) {
    auto engine = make_engine(Hiv{4, r, p_hiv, 0.99, 1e-5}, size, "moore", dims, 1);
    for (int t = 0; t <= 3; ++t) {
      const double healthy = static_cast<double>(engine.count_groups()[0]) / static_cast<double>(volume(size));
      CHECK(std::abs(healthy - std::pow(1 - p_hiv, std::pow(2 * t + 1, dims))) < tolerance);
      engine.step();
    }
  };
  check({700, 700, 1}, 2, 4, 0.05, 4 * 0.0026);
  check({100, 100, 100}, 3, 13, 0.005, 4 * 0.0054);
}

TEST_CASE("contagem por grupo soma a grade inteira") {
  auto engine = make_engine(Hiv{4, 4, 0.05, 0.9, 0.01}, {40, 30, 1}, "moore", 2, 1);
  for (int s = 0; s < 25; ++s) {
    std::int64_t total = 0;
    for (const std::int64_t c : engine.count_groups()) total += c;
    CHECK(total == 1200);
    engine.step();
  }
}

TEST_CASE("Game of Life: blinker oscila e glider atravessa a borda periódica") {
  const auto place = [](auto& engine, std::initializer_list<std::array<int, 2>> cells) {
    for (const auto& c : cells) engine.state()(c[0], c[1], 0) = 1;
  };
  auto blinker = make_engine(GameOfLife{0.0}, {7, 7, 1}, "moore", 2, 1);
  place(blinker, {{2, 3}, {3, 3}, {4, 3}});
  const auto horizontal = cells_of(blinker);
  blinker.step();
  CHECK(blinker.state()(3, 2, 0) == 1);
  CHECK(blinker.state()(3, 4, 0) == 1);
  CHECK(blinker.state()(2, 3, 0) == 0);
  blinker.step();
  CHECK(cells_of(blinker) == horizontal);

  // O glider anda 1 célula na diagonal a cada 4 gerações: em 4*n volta à posição inicial.
  const int n = 8;
  auto glider = make_engine(GameOfLife{0.0}, {n, n, 1}, "moore", 2, 1);
  place(glider, {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}});
  const auto start = cells_of(glider);
  for (int s = 0; s < 4; ++s) glider.step();
  CHECK(cells_of(glider) != start);
  for (int s = 4; s < 4 * n; ++s) glider.step();
  CHECK(cells_of(glider) == start);
}
