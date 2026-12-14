add_executable(unit_tests
  main.cpp
  test_rng.cpp
  test_grid.cpp
  test_hiv.cpp
  test_engine.cpp
  test_config.cpp)
target_link_libraries(unit_tests PRIVATE cellsim_core doctest::doctest)
add_test(NAME unit_tests COMMAND unit_tests)

if(TARGET cellsim_mpi)
  add_executable(mpi_tests test_mpi.cpp)
  target_link_libraries(mpi_tests PRIVATE cellsim_core cellsim_mpi_flags doctest::doctest)

  # O OpenMPI se recusa a criar mais processos do que núcleos, a não ser com --oversubscribe.
  # Outras implementações não conhecem essa opção; ajuste aqui se for o caso.
  set(CELLSIM_MPIRUN_FLAGS "--oversubscribe" CACHE STRING "Opções do mpirun nos testes")
  foreach(processes 1 2 3 4 6 8)
    set(launch ${MPIEXEC_EXECUTABLE} ${CELLSIM_MPIRUN_FLAGS} ${MPIEXEC_NUMPROC_FLAG} ${processes})
    add_test(NAME mpi_tests_${processes} COMMAND ${launch} $<TARGET_FILE:mpi_tests>)
    list(JOIN launch " " launch_text)
    add_test(NAME mpi_files_${processes} COMMAND ${CMAKE_COMMAND}
      -DSERIAL=$<TARGET_FILE:cellsim> -DPARALLEL=$<TARGET_FILE:cellsim_mpi>
      -DMPI_COMMAND=${launch_text} -DPROCESSES=${processes}
      -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/configs/hiv_2d_small.json -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/compare_runs.cmake)
    set_tests_properties(mpi_tests_${processes} mpi_files_${processes} PROPERTIES
      PROCESSORS ${processes} TIMEOUT 120)
  endforeach()
endif()
