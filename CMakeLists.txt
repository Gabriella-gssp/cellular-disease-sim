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

enable_testing()
add_subdirectory(tests)
