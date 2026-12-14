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

add_executable(cellsim src/app/main.cpp src/diseases/registry.cpp)
target_include_directories(cellsim PRIVATE ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(cellsim PRIVATE cellsim_core)
add_dependencies(cellsim cellsim_version)

enable_testing()
add_subdirectory(tests)
