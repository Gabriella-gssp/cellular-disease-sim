# Roda os programas sequencial e paralelo com a mesma configuração e exige arquivos idênticos.
set(serial ${WORK_DIR}/serial_${PROCESSES})
set(parallel ${WORK_DIR}/mpi_${PROCESSES})
execute_process(COMMAND ${SERIAL} ${CONFIG} --out ${serial} --quiet COMMAND_ERROR_IS_FATAL ANY)
separate_arguments(MPI_COMMAND)
execute_process(COMMAND ${MPI_COMMAND} ${PARALLEL} ${CONFIG} --out ${parallel} --quiet COMMAND_ERROR_IS_FATAL ANY)
foreach(file series.csv frames.bin)
  execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${serial}/${file} ${parallel}/${file}
                  COMMAND_ERROR_IS_FATAL ANY)
endforeach()
