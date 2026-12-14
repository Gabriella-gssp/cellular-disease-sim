// Arquivos de uma execução:
//   series.csv  contagem de células por grupo, uma linha por passo
//   frames.bin  quadros em sequência, 1 byte por célula (posição do grupo), x variando mais rápido
//   meta.json   tudo o que é preciso para interpretar os outros dois
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/disease.hpp"

namespace cellsim {

class RunWriter {
 public:
  RunWriter(std::filesystem::path dir, std::span<const Group> groups, bool with_frames)
      : dir_(std::move(dir)) {
    std::filesystem::create_directories(dir_);
    series_.open(dir_ / "series.csv");
    series_ << "step";
    for (const Group& g : groups) series_ << ',' << g.name;
    series_ << '\n';
    if (with_frames) {
      frames_.open(dir_ / "frames.bin", std::ios::binary);
    } else {
      std::filesystem::remove(dir_ / "frames.bin");  // sobra de uma execução anterior
    }
    check();
  }

  void add_counts(std::uint32_t step, std::span<const std::int64_t> counts) {
    series_ << step;
    for (const std::int64_t c : counts) series_ << ',' << c;
    series_ << '\n';
  }

  void add_frame(const std::vector<std::uint8_t>& cells) {
    // O arquivo recebe bytes crus; o cast só diz ao compilador para vê-los como char.
    frames_.write(reinterpret_cast<const char*>(cells.data()), static_cast<std::streamsize>(cells.size()));
  }

  // Fecha os arquivos e confere se tudo foi gravado (disco cheio, por exemplo).
  void finish(const nlohmann::json& meta) {
    series_.flush();
    frames_.flush();
    check();
    std::ofstream out(dir_ / "meta.json");
    out << meta.dump(2) << '\n';
    out.flush();
    if (!out) throw std::runtime_error("falha ao gravar meta.json em " + dir_.string());
  }

 private:
  void check() const {
    if (!series_ || !frames_) throw std::runtime_error("falha ao gravar em " + dir_.string());
  }

  std::filesystem::path dir_;
  std::ofstream series_, frames_;
};

inline nlohmann::json describe_groups(std::span<const Group> groups) {
  nlohmann::json list = nlohmann::json::array();
  for (const Group& g : groups)
    list.push_back({{"name", g.name}, {"label", g.label}, {"color", g.color}, {"curve", g.curve}});
  return list;
}

}  // namespace cellsim
