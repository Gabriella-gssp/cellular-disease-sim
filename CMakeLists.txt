cmake_minimum_required(VERSION 3.24)
project(cellsim LANGUAGES CXX)

# C++20 por causa dos "concepts", usados para definir o que uma doença precisa oferecer.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Sem tipo de build definido, o CMake compila sem otimização, o que invalidaria qualquer medição.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

# Alvo só com opções: quem faz link com ele herda os avisos.
# -ffast-math fica de fora de propósito, pois quebraria a reprodutibilidade.
add_library(cellsim_warnings INTERFACE)
target_compile_options(cellsim_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow)

# Bibliotecas de terceiros, baixadas na configuração e presas a uma versão exata.
include(FetchContent)
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
  SYSTEM)
FetchContent_Declare(doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG 1da23a3e8119ec5cce4f9388e91b065e20bf06f5 # v2.4.12
  SYSTEM)
set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json doctest)

# O núcleo é só de cabeçalhos: templates precisam estar visíveis onde são usados.
add_library(cellsim_core INTERFACE)
target_include_directories(cellsim_core INTERFACE src)
target_link_libraries(cellsim_core INTERFACE cellsim_warnings nlohmann_json::nlohmann_json)

add_custom_target(cellsim_version
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
          -DOUTPUT=${PROJECT_BINARY_DIR}/generated/version.hpp
          -P ${PROJECT_SOURCE_DIR}/cmake/version.cmake
  BYPRODUCTS ${PROJECT_BINARY_DIR}/generated/version.hpp)

function(add_cellsim_app name)
  add_executable(${name} src/app/main.cpp src/diseases/registry.cpp)
  target_include_directories(${name} PRIVATE ${PROJECT_BINARY_DIR}/generated)
  target_link_libraries(${name} PRIVATE cellsim_core)
  add_dependencies(${name} cellsim_version)
endfunction()

add_cellsim_app(cellsim)

# A versão paralela é opcional: sem MPI instalado, o resto do projeto continua compilando.
find_package(MPI COMPONENTS CXX)
if(MPI_CXX_FOUND)
  # Usamos a interface C do MPI; a antiga interface C++ foi removida do padrão e só gera avisos.
  add_library(cellsim_mpi_flags INTERFACE)
  target_link_libraries(cellsim_mpi_flags INTERFACE MPI::MPI_CXX)
  target_compile_definitions(cellsim_mpi_flags INTERFACE CELLSIM_USE_MPI OMPI_SKIP_MPICXX MPICH_SKIP_MPICXX)
  add_cellsim_app(cellsim_mpi)
  target_link_libraries(cellsim_mpi PRIVATE cellsim_mpi_flags)
else()
  message(WARNING "MPI não encontrado: cellsim_mpi e seus testes não serão compilados")
endif()

enable_testing()
add_subdirectory(tests)
