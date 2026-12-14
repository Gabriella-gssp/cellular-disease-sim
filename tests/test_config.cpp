#include <doctest/doctest.h>

#include "core/config.hpp"

using namespace cellsim;
using nlohmann::json;

namespace {
json valid() {
  return json::parse(R"({
    "name": "t", "disease": "hiv", "params": {}, "seed": 3, "steps": 100,
    "grid": {"size": [20, 10], "neighborhood": "moore"},
    "frames": {"origin": [5, 0], "size": [10, 10],
               "schedule": [{"from": 0, "to": 4, "every": 1}, {"from": 4, "to": 1000, "every": 40}]}
  })");
}
}  // namespace

TEST_CASE("configuração 2D é lida com z = 1") {
  const RunConfig c = parse_config(valid());
  CHECK(c.dims == 2);
  CHECK(c.size == Vec3{20, 10, 1});
  CHECK(c.frame_origin == Vec3{5, 0, 0});
  CHECK(c.frame_size == Vec3{10, 10, 1});
}

TEST_CASE("trechos de quadros são unidos, sem repetição e limitados ao fim da simulação") {
  CHECK(parse_config(valid()).frame_steps == std::vector<int>{0, 1, 2, 3, 4, 44, 84});
}

TEST_CASE("sem a seção frames, nenhum quadro é salvo") {
  json j = valid();
  j.erase("frames");
  CHECK(parse_config(j).frame_steps.empty());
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
  CHECK_THROWS(parse_config(broken("/frames/origin", json::array({15, 0}))));
  CHECK_THROWS(parse_config(broken("/frames/schedule/0/every", 0)));
}
