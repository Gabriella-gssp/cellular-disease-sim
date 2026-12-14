#include <doctest/doctest.h>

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
  SerialComm{}.exchange(grid);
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
  check("von_neumann", 2, 4);
  check("von_neumann", 3, 6);
  CHECK_THROWS(make_neighborhood("hexagonal", 2));
  CHECK_THROWS(make_neighborhood("moore", 4));
}
