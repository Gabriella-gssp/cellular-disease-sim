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

struct RunConfig {
  std::string name, disease, neighborhood, step_unit;
  nlohmann::json params;
  int dims = 0;
  Vec3 size{1, 1, 1};
  int steps = 0;
  std::uint64_t seed = 0;
  Vec3 frame_origin{0, 0, 0}, frame_size{1, 1, 1};  // recorte salvo nos quadros
  std::vector<int> frame_steps;                     // passos em que se salva um quadro, em ordem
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

inline RunConfig parse_config(const nlohmann::json& j) {
  detail::only_keys(j, {"name", "disease", "params", "grid", "steps", "step_unit", "seed", "frames"},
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

  c.frame_size = c.size;
  if (j.contains("frames")) {
    const nlohmann::json& f = j.at("frames");
    detail::only_keys(f, {"origin", "size", "schedule"}, "frames");
    if (f.contains("origin")) c.frame_origin = detail::read_vec(f.at("origin"), c.dims, 0, "frames.origin");
    if (f.contains("size")) c.frame_size = detail::read_vec(f.at("size"), c.dims, 1, "frames.size");
    for (std::size_t a = 0; a < 3; ++a)
      if (c.frame_origin[a] < 0 || c.frame_size[a] < 1 || c.frame_size[a] > c.size[a] - c.frame_origin[a])
        throw std::invalid_argument("frames: o recorte sai da grade");
    // Cada trecho vale de "from" a "to", inclusive: permite mais quadros na fase aguda.
    for (const auto& part : f.at("schedule")) {
      detail::only_keys(part, {"from", "to", "every"}, "frames.schedule");
      const int from = part.at("from").get<int>(), every = part.at("every").get<int>();
      const int to = std::min(part.at("to").get<int>(), c.steps);
      if (from < 0 || every < 1) throw std::invalid_argument("frames.schedule: intervalo inválido");
      for (int s = from; s <= to; s += every) c.frame_steps.push_back(s);
    }
    std::sort(c.frame_steps.begin(), c.frame_steps.end());
    c.frame_steps.erase(std::unique(c.frame_steps.begin(), c.frame_steps.end()), c.frame_steps.end());
  }
  return c;
}

inline nlohmann::json load_json(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("não foi possível abrir " + path.string());
  return nlohmann::json::parse(in);
}

}  // namespace cellsim
