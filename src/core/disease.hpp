// O contrato entre o motor e uma doença. Guia completo em docs/adicionar-doenca.md.
#pragma once

#include <array>
#include <concepts>
#include <cstdint>

#include "core/rng.hpp"

namespace cellsim {

// Estado interno de uma célula. Um byte comporta 256 estados.
using State = std::uint8_t;

// Quantas vizinhas há em cada canal de contagem.
template <int Channels>
using Counts = std::array<int, Channels>;

// Como os estados internos aparecem nas séries, nos quadros e nos gráficos.
struct Group {
  const char* name;   // identificador nos arquivos
  const char* label;  // texto para pessoas
  const char* color;  // cor em #rrggbb
  const char* curve;  // grupos com a mesma curva são somados nos gráficos
};

// Um "concept" lista o que um tipo precisa oferecer. Se uma doença esquecer uma função, o
// compilador aponta qual requisito falhou, em vez de emitir um erro obscuro dentro do motor.
template <class D>
concept Disease = requires(const D d, State s, const Counts<D::channels>& n, CellRng& rng) {
  requires D::channels >= 1 && D::channels <= 4;
  requires D::groups.size() >= 1;
  { d.init(rng) } -> std::same_as<State>;        // estado inicial
  { d.channel(s) } -> std::same_as<int>;         // canal em que s é contado, ou -1
  { d.next(s, n, rng) } -> std::same_as<State>;  // regra de transição
  { d.group(s) } -> std::same_as<int>;           // posição de s em D::groups
};

}  // namespace cellsim
