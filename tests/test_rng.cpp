#include <doctest/doctest.h>

#include <cmath>

#include "core/rng.hpp"

using namespace cellsim;

TEST_CASE("Philox4x32-10 reproduz os vetores oficiais do Random123") {
  // Fonte: tests/kat_vectors em github.com/DEShawResearch/random123
  CHECK(philox4x32_10({0, 0, 0, 0}, {0, 0}) ==
        PhiloxCounter{0x6627e8d5, 0xe169c58d, 0xbc57ac4c, 0x9b00dbd8});
  CHECK(philox4x32_10({0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff}, {0xffffffff, 0xffffffff}) ==
        PhiloxCounter{0x408f276d, 0x41c83b0e, 0xa20bc7c6, 0x6d5451fd});
  CHECK(philox4x32_10({0x243f6a88, 0x85a308d3, 0x13198a2e, 0x03707344}, {0xa4093822, 0x299f31d0}) ==
        PhiloxCounter{0xd16cfe09, 0x94fdcceb, 0x5001e420, 0x24126ea1});
}

TEST_CASE("sorteio depende só de seed, célula, passo e ordem dentro da célula") {
  CellRng a(7, 123, 5), b(7, 123, 5);
  for (int i = 0; i < 10; ++i) CHECK(a.uniform() == b.uniform());

  const double base = CellRng(7, 123, 5).uniform();
  CHECK(CellRng(8, 123, 5).uniform() != base);
  CHECK(CellRng(7, 124, 5).uniform() != base);
  CHECK(CellRng(7, 123, 6).uniform() != base);
  // Índices acima de 32 bits também precisam ser distinguidos.
  CHECK(CellRng(7, 123 + (1ull << 32), 5).uniform() != base);
}

TEST_CASE("uniform fica em [0,1) com média e variância esperadas") {
  const int n = 200000;
  double sum = 0, sum2 = 0;
  for (int i = 0; i < n; ++i) {
    const double u = CellRng(1, static_cast<std::uint64_t>(i), 3).uniform();
    REQUIRE((u >= 0.0 && u < 1.0));
    sum += u;
    sum2 += u * u;
  }
  const double mean = sum / n;
  CHECK(std::abs(mean - 0.5) < 5 * std::sqrt(1.0 / 12 / n));
  CHECK(sum2 / n - mean * mean == doctest::Approx(1.0 / 12).epsilon(0.02));
}
