// Executa uma simulação completa de uma doença: monta o motor, avança os passos e grava a saída.
#pragma once

#include <chrono>
#include <filesystem>
#include <iostream>
#include <vector>

#include "core/comm_serial.hpp"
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
  Engine<D, SerialComm> engine(D::from_json(config.params), Domain::whole(config.size),
                               make_neighborhood(config.neighborhood, config.dims), config.seed,
                               SerialComm{});
  const bool frames = options.frames && !config.frame_steps.empty();
  RunWriter writer(options.out_dir, D::groups, frames);

  std::size_t next_frame = 0;
  const auto record = [&] {
    const auto counts = engine.count_groups();
    writer.add_counts(engine.step_count(), counts);
    if (!frames || next_frame == config.frame_steps.size() ||
        config.frame_steps[next_frame] != static_cast<int>(engine.step_count()))
      return;
    ++next_frame;
    const Vec3 o = config.frame_origin, n = config.frame_size;
    std::vector<std::uint8_t> cells;
    cells.reserve(static_cast<std::size_t>(volume(n)));
    for (int z = o[2]; z < o[2] + n[2]; ++z)
      for (int y = o[1]; y < o[1] + n[1]; ++y)
        for (int x = o[0]; x < o[0] + n[0]; ++x)
          cells.push_back(static_cast<std::uint8_t>(engine.disease().group(engine.state()(x, y, z))));
    writer.add_frame(cells);
  };

  const auto start = std::chrono::steady_clock::now();
  record();
  for (int s = 0; s < config.steps; ++s) {
    engine.step();
    record();
  }
  const double seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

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
                      {"processes", 1},
                      {"elapsed_seconds", seconds},
                      {"version", kVersion}};
  if (frames)
    meta["frames"] = {{"file", "frames.bin"},
                      {"origin", visible(config.frame_origin)},
                      {"size", visible(config.frame_size)},
                      {"steps", config.frame_steps}};
  writer.finish(meta);

  if (!options.quiet) {
    const double rate = static_cast<double>(volume(config.size)) * config.steps / seconds / 1e6;
    std::cout << config.name << ": " << config.steps << " passos em " << seconds << " s ("
              << rate << " milhões de células/s) -> " << options.out_dir.string() << '\n';
  }
}

}  // namespace cellsim
