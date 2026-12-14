add_executable(unit_tests
  main.cpp
  test_rng.cpp
  test_grid.cpp
  test_hiv.cpp
  test_engine.cpp
  test_config.cpp)
target_link_libraries(unit_tests PRIVATE cellsim_core doctest::doctest)
add_test(NAME unit_tests COMMAND unit_tests)
