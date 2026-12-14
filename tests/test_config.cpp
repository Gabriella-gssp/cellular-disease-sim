#include <doctest/doctest.h>

#include "core/config.hpp"
#include "core/output.hpp"

using namespace cellsim;
using nlohmann::json;

namespace {
json valid() {
  return json::parse(R"({
    "name": "t", "disease": "hiv", "params": {}, "seed": 3, "steps": 100,
    "grid": {"size": [20, 10], "neighborhood": "moore"},
    "views": [{"name": "crop", "origin": [5, 0], "size": [10, 10], "reduce": 2,
               "schedule": [{"from": 0, "to": 4, "every": 1}, {"from": 4, "to": 1000, "every": 40}]},
              {"name": "all", "schedule": []}]
  })");
}
}  // namespace

TEST_CASE("configuração 2D é lida com z = 1") {
  const RunConfig c = parse_config(valid());
  CHECK(c.dims == 2);
  CHECK(c.size == Vec3{20, 10, 1});
  REQUIRE(c.views.size() == 2);
  CHECK(c.views[0].origin == Vec3{5, 0, 0});
  CHECK(c.views[0].size == Vec3{10, 10, 1});
  CHECK(c.views[0].reduce == 2);
  CHECK(c.views[1].size == c.size);  // sem recorte, a vista é a grade toda
}

TEST_CASE("configuração 3D aceita uma fatia como vista") {
  json j = valid();
  j["grid"]["size"] = {20, 10, 30};
  j["views"] = json::parse(R"([{"name": "slice", "origin": [0, 0, 15], "size": [20, 10, 1], "schedule": []}])");
  const RunConfig c = parse_config(j);
  CHECK(c.size == Vec3{20, 10, 30});
  CHECK(c.views[0].size == Vec3{20, 10, 1});
}

TEST_CASE("trechos de quadros são unidos, sem repetição e limitados ao fim da simulação") {
  CHECK(parse_config(valid()).views[0].steps == std::vector<int>{0, 1, 2, 3, 4, 44, 84});
}

TEST_CASE("sem a seção views, nada é salvo além das séries") {
  json j = valid();
  j.erase("views");
  CHECK(parse_config(j).views.empty());
}

TEST_CASE("configurações inválidas são recusadas") {
  const auto broken = [](const char* pointer, const json& value) {
    json j = valid();
    j[json::json_pointer(pointer)] = value;
    return j;
  };
  CHECK_THROWS(parse_config(broken("/stepz", 1)));
  CHECK_THROWS(parse_config(broken("/steps", -1)));
  CHECK_THROWS(parse_config(broken("/grid/size", json::array({10}))));
  CHECK_THROWS(parse_config(broken("/grid/size", json::array({10, 0}))));
  CHECK_THROWS(parse_config(broken("/views/0/origin", json::array({15, 0}))));
  CHECK_THROWS(parse_config(broken("/views/0/schedule/0/every", 0)));
  CHECK_THROWS(parse_config(broken("/views/0/reduce", 3)));           // 10 não é múltiplo de 3
  CHECK_THROWS(parse_config(broken("/views/0/name", "../fora")));     // sairia da pasta
  CHECK_THROWS(parse_config(broken("/views/1/name", "crop")));        // repetido
}

TEST_CASE("redução usa o grupo mais frequente de cada bloco") {
  // 4x2 células, blocos de 2x2: o primeiro tem três 1; o segundo empata entre 0 e 2.
  const std::vector<std::uint8_t> cells{1, 1, 2, 0,  //
                                        3, 1, 0, 2};
  CHECK(reduce_by_majority(cells, {4, 2, 1}, 2, 2, 4) == std::vector<std::uint8_t>{1, 0});
  CHECK(reduce_by_majority(cells, {4, 2, 1}, 2, 1, 4) == cells);

  // Em 3D o bloco também ocupa z. Só o último bloco tem maioria de 5.
  std::vector<std::uint8_t> cube(64, 0);
  for (int z = 2; z < 4; ++z)
    for (int y = 2; y < 4; ++y)
      for (int x = 2; x < 4; ++x) cube[static_cast<std::size_t>(x + 4 * (y + 4 * z))] = 5;
  CHECK(reduce_by_majority(cube, {4, 4, 4}, 3, 2, 6) == std::vector<std::uint8_t>{0, 0, 0, 0, 0, 0, 0, 5});
}
