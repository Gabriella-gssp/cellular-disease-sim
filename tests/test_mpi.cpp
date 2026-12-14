// Testes da versão paralela. Todos os processos rodam este programa ao mesmo tempo, e cada um
// confere o próprio bloco. Se um falhar, o mpirun termina com erro.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
#include <mpi.h>

#include "core/comm_mpi.hpp"
#include "core/comm_serial.hpp"
#include "core/engine.hpp"
#include "diseases/game_of_life.hpp"
#include "diseases/hiv.hpp"

using namespace cellsim;

namespace {

int wrap(int i, int n) { return ((i % n) + n) % n; }

// Cada célula recebe o próprio índice global. Depois da troca, todo ghost, inclusive nos cantos,
// deve ter o índice da célula que representa.
template <class T>
void check_exchange(const Vec3& global, const Vec3& ghost) {
  MpiComm comm(global, ghost);
  CAPTURE(comm.rank());
  const Domain d = comm.domain();
  Grid<T> grid(d.local, ghost);
  for (int z = 0; z < d.local[2]; ++z)
    for (int y = 0; y < d.local[1]; ++y)
      for (int x = 0; x < d.local[0]; ++x) grid(x, y, z) = static_cast<T>(d.global_index(x, y, z));
  comm.exchange(grid);
  const Domain whole = Domain::whole(global);
  bool ok = true;
  for (int z = -ghost[2]; z < d.local[2] + ghost[2]; ++z)
    for (int y = -ghost[1]; y < d.local[1] + ghost[1]; ++y)
      for (int x = -ghost[0]; x < d.local[0] + ghost[0]; ++x)
        ok = ok && grid(x, y, z) == static_cast<T>(whole.global_index(wrap(d.origin[0] + x, global[0]),
                                                                      wrap(d.origin[1] + y, global[1]),
                                                                      wrap(d.origin[2] + z, global[2])));
  CHECK(ok);
}

// Roda as duas versões lado a lado e compara o bloco local a cada passo. Comparar sempre, e não
// só no fim, mostra em que passo uma divergência começou.
template <class D>
void check_same_as_serial(const D& disease, const Vec3& size, const char* neighborhood, int dims, int steps) {
  CAPTURE(size[0]);
  CAPTURE(neighborhood);
  const Neighborhood nb = make_neighborhood(neighborhood, dims);
  Engine<D, SerialComm> serial(disease, SerialComm(size), nb, 77);
  Engine<D, MpiComm> parallel(disease, MpiComm(size, nb.ghost), nb, 77);
  const Domain d = parallel.domain();
  for (int s = 0; s <= steps; ++s) {
    bool same = true;
    for (int z = 0; z < d.local[2]; ++z)
      for (int y = 0; y < d.local[1]; ++y)
        for (int x = 0; x < d.local[0]; ++x)
          same = same && parallel.state()(x, y, z) ==
                             serial.state()(d.origin[0] + x, d.origin[1] + y, d.origin[2] + z);
    CAPTURE(s);
    CHECK(same);
    CHECK(parallel.count_groups() == serial.count_groups());
    serial.step();
    parallel.step();
  }
  // Recorte que cruza blocos, reunido no processo principal.
  const Vec3 origin{size[0] / 4, size[1] / 4, 0}, part{size[0] / 2, size[1] / 2, size[2]};
  const auto gathered = parallel.gather_groups(origin, part);
  if (parallel.comm().is_root()) {
    CHECK(gathered == serial.gather_groups(origin, part));
  } else {
    CHECK(gathered.empty());
  }
}

}  // namespace

TEST_CASE("blocos cobrem a grade inteira") {
  const Vec3 global{97, 53, 1};
  const MpiComm comm(global, {1, 1, 0});
  std::array<std::int64_t, 1> cells{volume(comm.domain().local)};
  comm.sum(cells);
  CHECK(cells[0] == volume(global));
}

TEST_CASE("troca de bordas em 2D e 3D, com faces, arestas e cantos") {
  check_exchange<int>({97, 53, 1}, {1, 1, 0});
  check_exchange<int>({17, 19, 23}, {1, 1, 1});
  check_exchange<int>({24, 24, 24}, {2, 2, 2});
  check_exchange<float>({17, 19, 23}, {1, 1, 1});   // tipo dos futuros campos contínuos
  check_exchange<std::uint8_t>({64, 4, 1}, {1, 1, 0});
}

TEST_CASE("HIV em 2D: paralelo idêntico ao sequencial") {
  const Hiv hiv{4, 4, 0.02, 0.8, 0.005};
  check_same_as_serial(hiv, {96, 96, 1}, "moore", 2, 60);
  check_same_as_serial(hiv, {97, 53, 1}, "moore", 2, 60);  // não divide exatamente
  check_same_as_serial(hiv, {97, 53, 1}, "von_neumann", 2, 60);
  check_same_as_serial(hiv, {200, 11, 1}, "moore", 2, 60);  // força cortes em x
}

TEST_CASE("Game of Life: paralelo idêntico ao sequencial") {
  check_same_as_serial(GameOfLife{0.3}, {61, 47, 1}, "moore", 2, 80);
}

TEST_CASE("grade pequena demais para os processos é recusada em todos eles") {
  int processes = 0;
  MPI_Comm_size(MPI_COMM_WORLD, &processes);
  if (processes > 1) CHECK_THROWS(MpiComm({1, 1, 1}, {1, 1, 0}));
}

int main(int argc, char** argv) {
  MPI_Init(&argc, &argv);
  doctest::Context context(argc, argv);
  const int result = context.run();
  MPI_Finalize();
  return result;
}
