// Liga o nome usado no arquivo de configuração ao código da doença.
#pragma once

#include <map>
#include <string>

#include "app/run.hpp"

namespace cellsim {

// Ponteiro para uma função que executa a simulação de uma doença específica.
using Runner = void (*)(const RunConfig&, const RunOptions&);

const std::map<std::string, Runner>& disease_registry();

}  // namespace cellsim
