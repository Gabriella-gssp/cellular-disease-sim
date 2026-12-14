#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "core/comm_serial.hpp"
#include "core/domain.hpp"
#include "core/neighborhood.hpp"

using namespace cellsim;

namespace {
int wrap(int i, int n) { return ((i % n) + n) % n; }

// Preenche cada célula com um valor único e confere todos os ghosts, inclusive os cantos.
void check_periodic(const Vec3& n, const Vec3& g) {
  const Domain domain = Domain::whole(n);
  Grid<int> grid(n, g);
  for (int z = 0; z < n[2]; ++z)
    for (int y = 0; y < n[1]; ++y)
      for (int x = 0; x < n[0]; ++x) grid(x, y, z) = 1 + static_cast<int>(domain.global_index(x, y, z));
  SerialComm(n).exchange(grid);
  bool ok = true;
  for (int z = -g[2]; z < n[2] + g[2]; ++z)
    for (int y = -g[1]; y < n[1] + g[1]; ++y)
      for (int x = -g[0]; x < n[0] + g[0]; ++x)
        ok = ok && grid(x, y, z) ==
                       1 + domain.global_index(wrap(x, n[0]), wrap(y, n[1]), wrap(z, n[2]));
  CHECK(ok);
}
}  // namespace

TEST_CASE("bordas periódicas corretas em faces, arestas e cantos") {
  check_periodic({5, 4, 1}, {1, 1, 0});
  check_periodic({5, 4, 3}, {1, 1, 1});
  check_periodic({1, 7, 2}, {1, 1, 1});
  check_periodic({6, 5, 4}, {2, 2, 2});
}

TEST_CASE("divisão de um eixo cobre tudo, sem sobreposição e com diferença máxima de 1") {
  for (int n : {1, 7, 100, 701})
    for (int parts = 1; parts <= std::min(n, 9); ++parts) {
      int next = 0, smallest = n, largest = 0;
      for (int i = 0; i < parts; ++i) {
        const Range r = split_axis(n, parts, i);
        CHECK(r.start == next);
        next += r.size;
        smallest = std::min(smallest, r.size);
        largest = std::max(largest, r.size);
      }
      CHECK(next == n);
      CHECK(largest - smallest <= 1);
    }
}

TEST_CASE("malha de processos acompanha o formato da grade") {
  const Vec3 flat{1, 1, 0}, full{1, 1, 1};
  CHECK(choose_process_grid({700, 700, 1}, flat, 1) == Vec3{1, 1, 1});
  CHECK(choose_process_grid({700, 700, 1}, flat, 2) == Vec3{1, 2, 1});  // no empate, corta y
  // Faixas 1x4 e blocos 2x2 trocam as mesmas 1400 células; as faixas usam menos mensagens.
  CHECK(choose_process_grid({700, 700, 1}, flat, 4) == Vec3{1, 4, 1});
  CHECK(choose_process_grid({700, 700, 1}, flat, 8) == Vec3{2, 4, 1});
  CHECK(choose_process_grid({700, 700, 1}, flat, 16) == Vec3{4, 4, 1});
  CHECK(choose_process_grid({8000, 100, 1}, flat, 4) == Vec3{4, 1, 1});  // grade comprida em x
  CHECK(choose_process_grid({300, 300, 300}, full, 2) == Vec3{1, 1, 2});
  CHECK(choose_process_grid({300, 300, 300}, full, 8) == Vec3{1, 2, 4});  // empata com 2x2x2
  CHECK(choose_process_grid({300, 300, 300}, full, 27) == Vec3{3, 3, 3});
  CHECK_THROWS(choose_process_grid({2, 2, 1}, flat, 7));
}

TEST_CASE("índice global não estoura em grades maiores que 2^32 células") {
  const Domain d = Domain::whole({2000, 2000, 2000});
  CHECK(d.global_index(1999, 1999, 1999) == 7999999999LL);
}

TEST_CASE("vizinhanças têm o tamanho certo, sem repetição e sem a própria célula") {
  const auto check = [](const char* name, int dims, std::size_t expected) {
    const Neighborhood n = make_neighborhood(name, dims);
    CHECK(n.offsets.size() == expected);
    const std::set<Vec3> unique(n.offsets.begin(), n.offsets.end());
    CHECK(unique.size() == expected);
    CHECK_FALSE(unique.contains(Vec3{0, 0, 0}));
    CHECK(n.ghost[2] == (dims == 3 ? 1 : 0));
  };
  check("moore", 2, 8);
  check("moore", 3, 26);
  check("triangular", 2, 6);
  check("von_neumann", 2, 4);
  check("von_neumann", 3, 6);
  CHECK_THROWS(make_neighborhood("hexagonal", 2));
  CHECK_THROWS(make_neighborhood("moore", 4));
  CHECK_THROWS(make_neighborhood("triangular", 3));
}

TEST_CASE("vizinhas triangulares ficam todas à mesma distância") {
  // Posição real da célula (x, y): cada linha desloca meia célula e sobe raiz(3)/2.
  for (const Vec3& d : make_neighborhood("triangular", 2).offsets) {
    const double x = d[0] + 0.5 * d[1], y = d[1] * std::sqrt(3.0) / 2;
    CHECK(std::hypot(x, y) == doctest::Approx(1.0));
  }
}
