// Executa uma simulação completa de uma doença: monta o motor, avança os passos e grava a saída.
#pragma once

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <numeric>
#include <optional>
#include <vector>

#include "app/backend.hpp"
#include "core/config.hpp"
#include "core/engine.hpp"
#include "core/output.hpp"
#include "version.hpp"

namespace cellsim {

struct RunOptions {
  std::filesystem::path out_dir;
  bool frames = true;
  bool quiet = false;
  std::optional<Vec3> process_grid;  // vazio: escolha automática
};

template <Disease D>
void run_disease(const RunConfig& config, const RunOptions& options) {
  Neighborhood neighborhood = make_neighborhood(config.neighborhood, config.dims);
  AppComm comm = make_comm(config.size, neighborhood.ghost, options.process_grid);
  const bool root = comm.is_root();
  Engine<D, AppComm> engine(D::from_json(config.params), std::move(comm), std::move(neighborhood), config.seed);

  std::vector<View> views;
  if (options.frames) views = config.views;
  // Só o processo principal grava arquivos. std::optional é uma variável que pode estar vazia.
  std::optional<RunWriter> writer;
  if (root) writer.emplace(options.out_dir, D::groups, views);

  // Somar as contagens e reunir as vistas são operações coletivas: todos os processos participam,
  // mesmo os que não gravam nada.
  const auto record = [&] {
    const auto counts = engine.count_groups();
    if (root) writer->add_counts(engine.step_count(), counts);
    for (std::size_t i = 0; i < views.size(); ++i) {
      const View& v = views[i];
      if (!std::binary_search(v.steps.begin(), v.steps.end(), static_cast<int>(engine.step_count()))) continue;
      const std::vector<std::uint8_t> cells = engine.gather_groups(v.origin, v.size);
      if (root) writer->add_frame(i, reduce_by_majority(cells, v.size, config.dims, v.reduce, D::groups.size()));
    }
  };

  const auto start = std::chrono::steady_clock::now();
  record();
  for (int s = 0; s < config.steps; ++s) {
    engine.step();
    record();
  }
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

  // Comunicação de cada processo. Inclui a espera: um processo que termina antes fica parado na
  // troca de bordas até os vizinhos chegarem.
  const CommTimes times = engine.comm().times();
  const std::vector<double> halo = engine.comm().collect(times.halo);
  const std::vector<double> reduce = engine.comm().collect(times.reduce);
  if (!root) return;
  const auto mean = [](const std::vector<double>& v) {
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
  };

  // Em 2D o eixo z é um detalhe interno; nos arquivos aparecem só as dimensões do usuário.
  const auto visible = [&](const Vec3& v) { return std::vector<int>(v.begin(), v.begin() + config.dims); };
  nlohmann::json meta{{"name", config.name},
                      {"disease", config.disease},
                      {"params", config.params},
                      {"grid", {{"dims", config.dims}, {"size", visible(config.size)}, {"neighborhood", config.neighborhood}}},
                      {"steps", config.steps},
                      {"step_unit", config.step_unit},
                      {"seed", config.seed},
                      {"groups", describe_groups(D::groups)},
                      {"processes", engine.comm().processes()},
                      {"process_grid", visible(engine.comm().process_grid())},
                      {"elapsed_seconds", seconds},
                      {"communication_seconds",
                       {{"halo_mean", mean(halo)},
                        {"halo_max", *std::max_element(halo.begin(), halo.end())},
                        {"reduce_mean", mean(reduce)}}},
                      {"version", kVersion}};
  meta["views"] = nlohmann::json::array();
  for (const View& v : views) {
    std::vector<int> size = visible(v.size);
    for (int& n : size) n /= v.reduce;
    // "size" é o tamanho de um quadro no arquivo, já reduzido.
    meta["views"].push_back({{"name", v.name}, {"file", v.name + ".bin"}, {"origin", visible(v.origin)},
                             {"size", size}, {"reduce", v.reduce}, {"steps", v.steps}});
  }
  writer->finish(meta);

  if (!options.quiet) {
    const double rate = static_cast<double>(volume(config.size)) * config.steps / seconds / 1e6;
    std::cout << config.name << ": " << config.steps << " passos em " << seconds << " s ("
              << rate << " milhões de células/s, " << engine.comm().processes() << " processo(s)) -> " << options.out_dir.string() << '\n';
  }
}

}  // namespace cellsim
