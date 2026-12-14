// Jogo da Vida de Conway. Não é uma doença: é a origem deste projeto e serve para provar que o
// motor não depende do HIV, com padrões cujo comportamento é conhecido.
#pragma once

#include <array>

#include "core/disease.hpp"
#include "core/params.hpp"

namespace cellsim {

struct GameOfLife {
  double p_alive;  // fração inicial de células vivas

  static constexpr int channels = 1;
  static constexpr std::array<Group, 2> groups{{
      {"dead", "Morta", "#10151c", "dead"},
      {"alive", "Viva", "#00dc50", "alive"},
  }};

  static GameOfLife from_json(const nlohmann::json& params) {
    ParamReader p(params, "params");
    GameOfLife d{};
    d.p_alive = p.probability("p_alive");
    p.finish();
    return d;
  }

  State init(CellRng& rng) const { return rng.chance(p_alive) ? 1 : 0; }
  int channel(State s) const { return s == 1 ? 0 : -1; }
  State next(State s, const Counts<channels>& neighbors, CellRng&) const {
    return (neighbors[0] == 3 || (s == 1 && neighbors[0] == 2)) ? 1 : 0;
  }
  int group(State s) const { return s == 1 ? 1 : 0; }
};

// Verifica o contrato aqui, onde o erro é fácil de entender, e não dentro do registro.
static_assert(Disease<GameOfLife>);

}  // namespace cellsim
