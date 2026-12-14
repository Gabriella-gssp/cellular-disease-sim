#include "diseases/registry.hpp"

#include "diseases/game_of_life.hpp"
#include "diseases/hiv.hpp"

namespace cellsim {

// Para adicionar uma doença: inclua o cabeçalho acima e acrescente uma linha aqui.
// O nome no JSON só é conhecido na execução, mas cada motor é gerado na compilação. Esta tabela
// faz a ponte: "run_disease<Hiv>" obriga o compilador a gerar o motor do HIV.
const std::map<std::string, Runner>& disease_registry() {
  static const std::map<std::string, Runner> registry{
      {"game_of_life", &run_disease<GameOfLife>},
      {"hiv", &run_disease<Hiv>},
  };
  return registry;
}

}  // namespace cellsim
