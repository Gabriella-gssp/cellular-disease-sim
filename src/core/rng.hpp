// Números aleatórios reprodutíveis: Philox4x32-10 (Salmon et al., SC'11).
//
// Um gerador comum guarda um estado que avança a cada sorteio, então o resultado depende da
// ordem em que as células são visitadas. O Philox funciona como uma função: recebe um contador
// e uma chave e devolve 128 bits embaralhados. Usamos
//     chave    = seed da simulação
//     contador = (índice global da célula, passo, bloco de sorteios)
// e assim o sorteio de uma célula é sempre o mesmo, não importa qual processo a calcula.
#pragma once

#include <array>
#include <cstdint>

namespace cellsim {

using PhiloxCounter = std::array<std::uint32_t, 4>;
using PhiloxKey = std::array<std::uint32_t, 2>;

// "constexpr" permite avaliar a função também durante a compilação.
constexpr PhiloxCounter philox4x32_10(PhiloxCounter ctr, PhiloxKey key) {
  // Constantes definidas pelos autores do algoritmo.
  constexpr std::uint64_t kMul0 = 0xD2511F53, kMul1 = 0xCD9E8D57;
  constexpr std::uint32_t kWeyl0 = 0x9E3779B9, kWeyl1 = 0xBB67AE85;
  for (int round = 0; round < 10; ++round) {
    // Produto de 32x32 bits guardado em 64: a metade alta e a baixa são usadas em separado.
    const std::uint64_t p0 = kMul0 * ctr[0];
    const std::uint64_t p1 = kMul1 * ctr[2];
    ctr = {static_cast<std::uint32_t>(p1 >> 32) ^ ctr[1] ^ key[0], static_cast<std::uint32_t>(p1),
           static_cast<std::uint32_t>(p0 >> 32) ^ ctr[3] ^ key[1], static_cast<std::uint32_t>(p0)};
    key[0] += kWeyl0;
    key[1] += kWeyl1;
  }
  return ctr;
}

// Sequência de sorteios de UMA célula em UM passo. É barata de criar: nada é calculado até o
// primeiro sorteio, e a maioria das células não sorteia nada.
class CellRng {
 public:
  CellRng(std::uint64_t seed, std::uint64_t cell, std::uint32_t step)
      : key_{static_cast<std::uint32_t>(seed), static_cast<std::uint32_t>(seed >> 32)},
        ctr_{static_cast<std::uint32_t>(cell), static_cast<std::uint32_t>(cell >> 32), step, 0} {}

  // Número uniforme em [0, 1) com 53 bits. A conversão é feita à mão porque
  // std::uniform_real_distribution pode dar resultados diferentes em cada compilador.
  double uniform() {
    if (next_ == 4) {
      block_ = philox4x32_10(ctr_, key_);
      ++ctr_[3];
      next_ = 0;
    }
    const std::uint64_t hi = block_[next_], lo = block_[next_ + 1];
    next_ += 2;
    return static_cast<double>(((hi << 32) | lo) >> 11) * 0x1.0p-53;
  }

  bool chance(double probability) { return uniform() < probability; }

 private:
  PhiloxKey key_;
  PhiloxCounter ctr_;
  PhiloxCounter block_{};
  unsigned next_ = 4;  // 4 = bloco esgotado, calcular outro
};

}  // namespace cellsim
