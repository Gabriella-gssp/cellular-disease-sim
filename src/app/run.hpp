// Executa uma simulação completa de uma doença: monta o motor, avança os passos e grava a saída.
#pragma once

#include <chrono>
#include <filesystem>
#include <iostream>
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
};

template <Disease D>
void run_disease(const RunConfig& config, const RunOptions& options) {
  Neighborhood neighborhood = make_neighborhood(config.neighborhood, config.dims);
  AppComm comm(config.size, neighborhood.ghost);
  const bool root = comm.is_root();
  Engine<D, AppComm> engine(D::from_json(config.params), std::move(comm), std::move(neighborhood), config.seed);

  // Só o processo principal grava arquivos. std::optional é uma variável que pode estar vazia.
  const bool frames = options.frames && !config.frame_steps.empty();
  std::optional<RunWriter> writer;
  if (root) writer.emplace(options.out_dir, D::groups, frames);

  // Somar as contagens e reunir o quadro são operações coletivas: todos os processos participam,
  // mesmo os que não gravam nada.
  std::size_t next_frame = 0;
  const auto record = [&] {
    const auto counts = engine.count_groups();
    if (root) writer->add_counts(engine.step_count(), counts);
    if (!frames || next_frame == config.frame_steps.size() ||
        config.frame_steps[next_frame] != static_cast<int>(engine.step_count()))
      return;
    ++next_frame;
    const std::vector<std::uint8_t> cells = engine.gather_groups(config.frame_origin, config.frame_size);
    if (root) writer->add_frame(cells);
  };

  const auto start = std::chrono::steady_clock::now();
  record();
  for (int s = 0; s < config.steps; ++s) {
    engine.step();
    record();
  }
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

  if (!root) return;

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
                      {"version", kVersion}};
  if (frames)
    meta["frames"] = {{"file", "frames.bin"},
                      {"origin", visible(config.frame_origin)},
                      {"size", visible(config.frame_size)},
                      {"steps", config.frame_steps}};
  writer->finish(meta);

  if (!options.quiet) {
    const double rate = static_cast<double>(volume(config.size)) * config.steps / seconds / 1e6;
    std::cout << config.name << ": " << config.steps << " passos em " << seconds << " s ("
              << rate << " milhões de células/s, " << engine.comm().processes() << " processo(s)) -> " << options.out_dir.string() << '\n';
  }
}

}  // namespace cellsim
