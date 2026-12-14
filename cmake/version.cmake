# Executado a cada build: grava o commit atual em um cabeçalho, para que meta.json registre qual
# código gerou cada resultado. "-dirty" indica mudanças ainda não salvas em commit.
execute_process(COMMAND git describe --always --dirty
  WORKING_DIRECTORY ${SOURCE_DIR} OUTPUT_VARIABLE version
  OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT version)
  set(version "desconhecida")
endif()
# configure_file só reescreve o arquivo se o conteúdo mudar, o que evita recompilar à toa.
configure_file(${SOURCE_DIR}/cmake/version.hpp.in ${OUTPUT} @ONLY)
