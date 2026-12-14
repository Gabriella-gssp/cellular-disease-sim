// Confirma que o ambiente está pronto: C++20, doctest e leitura de JSON.
#include <doctest/doctest.h>

#include <concepts>
#include <nlohmann/json.hpp>

TEST_CASE("compilador aceita concepts do C++20") {
  static_assert(std::integral<int>);
  static_assert(!std::integral<double>);
  CHECK(__cplusplus >= 202002L);
}

TEST_CASE("JSON preserva probabilidades pequenas") {
  const auto config = nlohmann::json::parse(R"({"p_infec": 1e-6, "tau": 4})");
  CHECK(config.at("p_infec").get<double>() == 1e-6);
  CHECK(config.at("tau").get<int>() == 4);
}
