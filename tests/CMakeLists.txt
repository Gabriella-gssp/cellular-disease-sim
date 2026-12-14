add_executable(unit_tests
  main.cpp
  test_toolchain.cpp)
target_link_libraries(unit_tests PRIVATE
  cellsim_warnings doctest::doctest nlohmann_json::nlohmann_json)
add_test(NAME unit_tests COMMAND unit_tests)
