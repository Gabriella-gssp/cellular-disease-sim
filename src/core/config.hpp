// Leitura do arquivo de configuração de uma simulação. A seção "params" é repassada à doença.
#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "core/grid.hpp"
#include "core/params.hpp"

namespace cellsim {

// Parte da grade gravada em um arquivo próprio: a grade toda, um recorte, uma fatia de um volume.
struct View {
  std::string name;
  Vec3 origin{0, 0, 0}, size{1, 1, 1};  // região, em coordenadas da grade inteira
  int reduce = 1;                       // lado do bloco de células resumido em um só valor
  std::vector<int> steps;               // passos em que é gravada, em ordem
};

struct RunConfig {
  std::string name, disease, neighborhood, step_unit;
  nlohmann::json params;
  int dims = 0;
  Vec3 size{1, 1, 1};
  int steps = 0;
  std::uint64_t seed = 0;
  std::vector<View> views;
};

namespace detail {

inline Vec3 read_vec(const nlohmann::json& values, int dims, int missing, const std::string& name) {
  if (!values.is_array() || static_cast<int>(values.size()) != dims)
    throw std::invalid_argument(name + ": esperados " + std::to_string(dims) + " números");
  Vec3 v{missing, missing, missing};
  for (int i = 0; i < dims; ++i) v[static_cast<std::size_t>(i)] = values[static_cast<std::size_t>(i)].get<int>();
  return v;
}

inline void only_keys(const nlohmann::json& object, const std::vector<std::string>& allowed,
                      const std::string& context) {
  for (const auto& item : object.items())
    if (std::find(allowed.begin(), allowed.end(), item.key()) == allowed.end())
      throw std::invalid_argument(context + "." + item.key() + ": nome desconhecido");
}

}  // namespace detail

inline View read_view(const nlohmann::json& j, const RunConfig& c) {
  detail::only_keys(j, {"name", "origin", "size", "reduce", "schedule"}, "views");
  View v;
  v.name = j.at("name").get<std::string>();
  // O nome vira nome de arquivo, então só aceita caracteres sem significado especial em caminhos.
  if (v.name.empty() || v.name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
    throw std::invalid_argument("views.name: use letras minúsculas sem acento, números e _");
  const std::string context = "views." + v.name;
  v.size = c.size;
  if (j.contains("origin")) v.origin = detail::read_vec(j.at("origin"), c.dims, 0, context + ".origin");
  if (j.contains("size")) v.size = detail::read_vec(j.at("size"), c.dims, 1, context + ".size");
  v.reduce = j.value("reduce", 1);
  if (v.reduce < 1) throw std::invalid_argument(context + ".reduce: deve ser ao menos 1");
  for (std::size_t a = 0; a < 3; ++a) {
    if (v.origin[a] < 0 || v.size[a] < 1 || v.size[a] > c.size[a] - v.origin[a])
      throw std::invalid_argument(context + ": a região sai da grade");
    if (static_cast<int>(a) < c.dims && v.size[a] % v.reduce != 0)
      throw std::invalid_argument(context + ": o tamanho deve ser múltiplo de reduce");
  }
  // Cada trecho vale de "from" a "to", inclusive: permite mais quadros na fase aguda.
  for (const auto& part : j.at("schedule")) {
    detail::only_keys(part, {"from", "to", "every"}, context + ".schedule");
    const int from = part.at("from").get<int>(), every = part.at("every").get<int>();
    const int to = std::min(part.at("to").get<int>(), c.steps);
    if (from < 0 || every < 1) throw std::invalid_argument(context + ".schedule: intervalo inválido");
    for (int s = from; s <= to; s += every) v.steps.push_back(s);
  }
  std::sort(v.steps.begin(), v.steps.end());
  v.steps.erase(std::unique(v.steps.begin(), v.steps.end()), v.steps.end());
  return v;
}

inline RunConfig parse_config(const nlohmann::json& j) {
  detail::only_keys(j, {"name", "disease", "params", "grid", "steps", "step_unit", "seed", "views"},
                    "config");
  RunConfig c;
  c.name = j.at("name").get<std::string>();
  c.disease = j.at("disease").get<std::string>();
  c.params = j.at("params");
  c.step_unit = j.value("step_unit", "passo");
  c.steps = j.at("steps").get<int>();
  c.seed = j.at("seed").get<std::uint64_t>();
  if (c.steps < 0) throw std::invalid_argument("config.steps: não pode ser negativo");

  const nlohmann::json& grid = j.at("grid");
  detail::only_keys(grid, {"size", "neighborhood"}, "grid");
  c.dims = static_cast<int>(grid.at("size").size());
  if (c.dims != 2 && c.dims != 3) throw std::invalid_argument("grid.size: use 2 ou 3 dimensões");
  c.size = detail::read_vec(grid.at("size"), c.dims, 1, "grid.size");
  if (*std::min_element(c.size.begin(), c.size.end()) < 1)
    throw std::invalid_argument("grid.size: os tamanhos devem ser positivos");
  c.neighborhood = grid.at("neighborhood").get<std::string>();

  if (j.contains("views"))
    for (const auto& item : j.at("views")) {
      c.views.push_back(read_view(item, c));
      for (std::size_t other = 0; other + 1 < c.views.size(); ++other)
        if (c.views[other].name == c.views.back().name)
          throw std::invalid_argument("views: nome repetido: " + c.views.back().name);
    }
  return c;
}

inline nlohmann::json load_json(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("não foi possível abrir " + path.string());
  return nlohmann::json::parse(in);
}

}  // namespace cellsim
