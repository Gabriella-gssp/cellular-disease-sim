// Arquivos de uma execução:
//   series.csv  contagem de células por grupo, uma linha por passo
//   <vista>.bin quadros em sequência, 1 byte por célula (posição do grupo), x variando mais rápido
//   meta.json   tudo o que é preciso para interpretar os outros
#pragma once

#include <algorithm>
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

// Resume cada bloco de k células por lado no grupo mais frequente; no empate, o de menor posição.
// Pegar só uma célula por bloco seria mais simples, mas as ondas do HIV se repetem a cada 7
// células, e uma amostragem regular criaria padrões que não existem na simulação.
inline std::vector<std::uint8_t> reduce_by_majority(const std::vector<std::uint8_t>& cells, const Vec3& size,
                                                    int dims, int k, std::size_t groups) {
  if (k == 1) return cells;
  const Vec3 block{k, k, dims == 3 ? k : 1};
  const Vec3 out{size[0] / block[0], size[1] / block[1], size[2] / block[2]};
  std::vector<std::uint8_t> result;
  result.reserve(static_cast<std::size_t>(volume(out)));
  std::vector<int> votes(groups);
  for (int z = 0; z < out[2]; ++z)
    for (int y = 0; y < out[1]; ++y)
      for (int x = 0; x < out[0]; ++x) {
        std::fill(votes.begin(), votes.end(), 0);
        for (int dz = 0; dz < block[2]; ++dz)
          for (int dy = 0; dy < block[1]; ++dy) {
            const std::size_t row = static_cast<std::size_t>(size[0]) *
                                    (static_cast<std::size_t>(y * block[1] + dy) +
                                     static_cast<std::size_t>(size[1]) * static_cast<std::size_t>(z * block[2] + dz));
            for (int dx = 0; dx < block[0]; ++dx) ++votes[cells[row + static_cast<std::size_t>(x * block[0] + dx)]];
          }
        // max_element devolve o primeiro máximo, o que resolve o empate.
        result.push_back(static_cast<std::uint8_t>(std::max_element(votes.begin(), votes.end()) - votes.begin()));
      }
  return result;
}

class RunWriter {
 public:
  RunWriter(std::filesystem::path dir, std::span<const Group> groups, std::span<const View> views)
      : dir_(std::move(dir)) {
    std::filesystem::create_directories(dir_);
    series_.open(dir_ / "series.csv");
    series_ << "step";
    for (const Group& g : groups) series_ << ',' << g.name;
    series_ << '\n';
    for (const View& v : views) frames_.emplace_back(dir_ / (v.name + ".bin"), std::ios::binary);
    check();
  }

  void add_counts(std::uint32_t step, std::span<const std::int64_t> counts) {
    series_ << step;
    for (const std::int64_t c : counts) series_ << ',' << c;
    series_ << '\n';
  }

  void add_frame(std::size_t view, const std::vector<std::uint8_t>& cells) {
    // O arquivo recebe bytes crus; o cast só diz ao compilador para vê-los como char.
    frames_[view].write(reinterpret_cast<const char*>(cells.data()), static_cast<std::streamsize>(cells.size()));
  }

  // Fecha os arquivos e confere se tudo foi gravado (disco cheio, por exemplo).
  void finish(const nlohmann::json& meta) {
    series_.flush();
    for (std::ofstream& f : frames_) f.flush();
    check();
    std::ofstream out(dir_ / "meta.json");
    out << meta.dump(2) << '\n';
    out.flush();
    if (!out) throw std::runtime_error("falha ao gravar meta.json em " + dir_.string());
  }

 private:
  void check() const {
    const bool ok = series_ && std::all_of(frames_.begin(), frames_.end(), [](const std::ofstream& f) { return f.good(); });
    if (!ok) throw std::runtime_error("falha ao gravar em " + dir_.string());
  }

  std::filesystem::path dir_;
  std::ofstream series_;
  std::vector<std::ofstream> frames_;  // um arquivo por vista
};

inline nlohmann::json describe_groups(std::span<const Group> groups) {
  nlohmann::json list = nlohmann::json::array();
  for (const Group& g : groups)
    list.push_back({{"name", g.name}, {"label", g.label}, {"color", g.color}, {"curve", g.curve}});
  return list;
}

}  // namespace cellsim
