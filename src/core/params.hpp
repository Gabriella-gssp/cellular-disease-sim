// Leitura de parâmetros com validação. Um nome digitado errado no JSON vira erro, em vez de ser
// ignorado e produzir em silêncio uma simulação diferente da pretendida.
#pragma once

#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace cellsim {

class ParamReader {
 public:
  ParamReader(const nlohmann::json& values, std::string context)
      : values_(values), context_(std::move(context)) {
    if (!values_.is_object()) throw std::invalid_argument(context_ + ": esperado um objeto JSON");
  }

  template <class T>
  T number(const std::string& name, T min, T max) {
    known_.insert(name);
    if (!values_.contains(name)) fail(name, "parâmetro ausente");
    const nlohmann::json& v = values_.at(name);
    // "if constexpr" é resolvido na compilação: só o ramo do tipo T é gerado.
    if constexpr (std::is_integral_v<T>) {
      if (!v.is_number_integer()) fail(name, "esperado um número inteiro");
    } else {
      if (!v.is_number()) fail(name, "esperado um número");
    }
    // Compara em double antes de converter, para um inteiro enorme não dar a volta.
    const double as_double = v.get<double>();
    if (!(as_double >= static_cast<double>(min) && as_double <= static_cast<double>(max)))
      fail(name, "fora do intervalo [" + std::to_string(min) + ", " + std::to_string(max) + "]");
    return v.get<T>();
  }

  double probability(const std::string& name) { return number<double>(name, 0.0, 1.0); }

  // Chamar no fim: recusa qualquer nome que não tenha sido lido.
  void finish() const {
    for (const auto& item : values_.items())
      if (!known_.contains(item.key())) fail(item.key(), "nome desconhecido");
  }

 private:
  [[noreturn]] void fail(const std::string& name, const std::string& reason) const {
    throw std::invalid_argument(context_ + "." + name + ": " + reason);
  }

  const nlohmann::json& values_;
  std::string context_;
  std::set<std::string> known_;
};

}  // namespace cellsim
