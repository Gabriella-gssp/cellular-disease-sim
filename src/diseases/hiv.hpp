// Infecção por HIV em tecido linfoide, conforme Zorzenon dos Santos & Coutinho
// (arXiv:cond-mat/0008081; PRL 87, 168102, 2001) e Figueirêdo et al. (arXiv:0807.2411).
// Um passo equivale a uma semana.
#pragma once

#include <array>

#include "core/disease.hpp"
#include "core/params.hpp"

namespace cellsim {

struct Hiv {
  int tau;         // semanas até a resposta imune específica
  int r;           // mínimo de vizinhas A2 para contaminar
  double p_hiv;    // fração inicial de A1
  double p_repl;   // reposição de uma célula morta
  double p_infec;  // chance de a célula reposta já chegar infectada

  static constexpr int channels = 2;  // 0: vizinhas A1; 1: vizinhas A2
  static constexpr std::array<Group, 4> groups{{
      {"healthy", "Saudável", "#257de0", "healthy"},
      {"infected_a1", "Infectada A1", "#e8601c", "infected"},
      {"infected_a2", "Infectada A2", "#f2b705", "infected"},
      {"dead", "Morta", "#3d4450", "dead"},
  }};

  static Hiv from_json(const nlohmann::json& params) {
    ParamReader p(params, "params");
    Hiv d{};
    d.tau = p.number<int>("tau", 1, 250);
    d.r = p.number<int>("r", 1, 26);
    d.p_hiv = p.probability("p_hiv");
    d.p_repl = p.probability("p_repl");
    d.p_infec = p.probability("p_infec");
    p.finish();
    return d;
  }

  // A idade de uma célula A1 faz parte do estado: 0 saudável | 1..tau A1 | tau+1 A2 | tau+2 morta.
  // Com isso, envelhecer é somar 1, e não é preciso uma segunda grade para guardar idades.
  static constexpr State kHealthy = 0;
  static constexpr State kNewA1 = 1;
  State a2() const { return static_cast<State>(tau + 1); }
  State dead() const { return static_cast<State>(tau + 2); }

  State init(CellRng& rng) const { return rng.chance(p_hiv) ? kNewA1 : kHealthy; }

  int channel(State s) const {
    if (s >= kNewA1 && s <= tau) return 0;
    if (s == a2()) return 1;
    return -1;
  }

  State next(State s, const Counts<channels>& neighbors, CellRng& rng) const {
    if (s == kHealthy)  // regra 1: contágio
      return (neighbors[0] >= 1 || neighbors[1] >= r) ? kNewA1 : kHealthy;
    if (s < dead())  // regras 2 e 3: A1 envelhece, vira A2 e morre
      return static_cast<State>(s + 1);
    if (!rng.chance(p_repl)) return dead();  // regra 4a: reposição
    return rng.chance(p_infec) ? kNewA1 : kHealthy;  // regra 4b: a nova célula pode vir infectada
  }

  int group(State s) const {
    if (s == kHealthy) return 0;
    if (s <= tau) return 1;
    return s == a2() ? 2 : 3;
  }
};

// Verifica o contrato aqui, onde o erro é fácil de entender, e não dentro do registro.
static_assert(Disease<Hiv>);

}  // namespace cellsim
