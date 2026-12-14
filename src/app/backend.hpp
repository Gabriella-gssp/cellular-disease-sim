// Escolhe entre a versão sequencial e a MPI. O mesmo código gera dois programas: cellsim e
// cellsim_mpi, este compilado com CELLSIM_USE_MPI definido.
#pragma once

#ifdef CELLSIM_USE_MPI
#include "core/comm_mpi.hpp"
#else
#include "core/comm_serial.hpp"
#endif

namespace cellsim {

#ifdef CELLSIM_USE_MPI

using AppComm = MpiComm;

// Liga o MPI ao ser criado e o desliga ao ser destruído.
class AppSession {
 public:
  AppSession(int& argc, char**& argv) { MPI_Init(&argc, &argv); }
  ~AppSession() { MPI_Finalize(); }
  AppSession(const AppSession&) = delete;
  AppSession& operator=(const AppSession&) = delete;

  static bool is_root() {
    int rank = 0;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    return rank == 0;
  }
  // Encerra todos os processos. Se um só saísse, os outros esperariam por ele para sempre.
  static void abort(int code) { MPI_Abort(MPI_COMM_WORLD, code); }
};

#else

using AppComm = SerialComm;

class AppSession {
 public:
  AppSession(int&, char**&) {}
  static bool is_root() { return true; }
  static void abort(int) {}
};

#endif

}  // namespace cellsim
