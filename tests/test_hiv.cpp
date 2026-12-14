// Cada regra do artigo verificada isoladamente, sem o motor.
#include <doctest/doctest.h>

#include <cmath>

#include "diseases/hiv.hpp"

using namespace cellsim;

namespace {
Hiv article() { return Hiv{4, 4, 0.05, 0.99, 1e-5}; }
State next(const Hiv& hiv, State s, int a1, int a2) {
  CellRng rng(1, 1, 1);
  return hiv.next(s, {a1, a2}, rng);
}
}  // namespace

TEST_CASE("regra 1: contágio por uma A1 ou por pelo menos R vizinhas A2") {
  const Hiv hiv = article();
  CHECK(next(hiv, Hiv::kHealthy, 0, 0) == Hiv::kHealthy);
  CHECK(next(hiv, Hiv::kHealthy, 1, 0) == Hiv::kNewA1);
  CHECK(next(hiv, Hiv::kHealthy, 8, 0) == Hiv::kNewA1);
  CHECK(next(hiv, Hiv::kHealthy, 0, 3) == Hiv::kHealthy);  // R - 1
  CHECK(next(hiv, Hiv::kHealthy, 0, 4) == Hiv::kNewA1);    // R
}

TEST_CASE("regras 2 e 3: tau passos como A1, um como A2 e depois morta") {
  for (int tau : {1, 4, 9}) {
    const Hiv hiv{tau, 4, 0.05, 0.99, 1e-5};
    State s = Hiv::kNewA1;
    int steps_as_a1 = 0;
    while (hiv.group(s) == 1) {
      CHECK(hiv.channel(s) == 0);
      s = next(hiv, s, 8, 8);  // a vizinhança não deve influenciar
      ++steps_as_a1;
    }
    CHECK(steps_as_a1 == tau);
    CHECK(s == hiv.a2());
    CHECK(hiv.channel(s) == 1);
    CHECK(hiv.group(s) == 2);
    s = next(hiv, s, 0, 0);
    CHECK(s == hiv.dead());
    CHECK(hiv.channel(s) == -1);
    CHECK(hiv.group(s) == 3);
  }
}

TEST_CASE("regra 4: frequências de reposição") {
  // Probabilidades grandes para que os três resultados apareçam muitas vezes.
  const Hiv hiv{4, 4, 0.05, 0.6, 0.3};
  const int n = 200000;
  int healthy = 0, infected = 0, dead = 0;
  for (int i = 0; i < n; ++i) {
    CellRng rng(11, static_cast<std::uint64_t>(i), 1);
    const State s = hiv.next(hiv.dead(), {8, 8}, rng);
    if (s == Hiv::kHealthy) ++healthy;
    else if (s == Hiv::kNewA1) ++infected;
    else if (s == hiv.dead()) ++dead;
  }
  const auto close = [n](int count, double p) {
    return std::abs(count - n * p) < 5 * std::sqrt(n * p * (1 - p));
  };
  CHECK(healthy + infected + dead == n);
  CHECK(close(healthy, 0.6 * 0.7));
  CHECK(close(infected, 0.6 * 0.3));
  CHECK(close(dead, 0.4));
}

TEST_CASE("parâmetros inválidos são recusados") {
  const auto parse = [](const char* text) { return Hiv::from_json(nlohmann::json::parse(text)); };
  CHECK(parse(R"({"tau":4,"r":4,"p_hiv":0.05,"p_repl":0.99,"p_infec":1e-5})").p_infec == 1e-5);
  CHECK_THROWS(parse(R"({"tau":4,"r":4,"p_hiv":0.05,"p_repl":0.99})"));                     // falta um
  CHECK_THROWS(parse(R"({"tau":4,"r":4,"p_hiv":1.5,"p_repl":0.99,"p_infec":0})"));         // > 1
  CHECK_THROWS(parse(R"({"tau":4.5,"r":4,"p_hiv":0.5,"p_repl":0.99,"p_infec":0})"));       // não inteiro
  CHECK_THROWS(parse(R"({"tau":4,"r":4,"p_hiv":0.5,"p_repl":0.99,"p_infec":0,"pinfec":1})"));  // a mais
}
