// Comunicação entre processos com MPI. Cada processo guarda um bloco da grade e só recebe dos
// vizinhos a moldura de ghosts; a grade inteira nunca circula, ao contrário do Game of Life.
#pragma once

#include <mpi.h>

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "core/comm_serial.hpp"
#include "core/domain.hpp"
#include "core/grid.hpp"

namespace cellsim {

// O MPI é uma biblioteca em C e precisa que o tipo dos dados seja informado à parte.
template <class T>
MPI_Datatype mpi_type() {
  if constexpr (std::is_same_v<T, std::uint8_t>) return MPI_UINT8_T;
  else if constexpr (std::is_same_v<T, int>) return MPI_INT;
  else if constexpr (std::is_same_v<T, float>) return MPI_FLOAT;
  else if constexpr (std::is_same_v<T, double>) return MPI_DOUBLE;
  // O teste depende de T para só falhar quando alguém usa um tipo não previsto.
  else static_assert(sizeof(T) == 0, "acrescente este tipo em mpi_type()");
}

class MpiComm {
 public:
  // Divide a grade e organiza os processos em uma malha periódica, como a própria grade.
  MpiComm(const Vec3& global, const Vec3& ghost) : MpiComm(global, ghost, choose_process_grid(global, ghost, world_size())) {}

  // Variante com a malha de processos definida por quem chama.
  MpiComm(const Vec3& global, const Vec3& ghost, const Vec3& process_grid) : grid_of_processes_(process_grid) {
    if (volume(process_grid) != world_size() || !process_grid_fits(global, ghost, process_grid))
      throw std::invalid_argument("malha de processos incompatível com a grade ou com o número de processos");

    // O MPI numera os eixos do mais lento para o mais rápido: z, y, x.
    const int dims[3] = {grid_of_processes_[2], grid_of_processes_[1], grid_of_processes_[0]};
    const int periodic[3] = {1, 1, 1};
    MPI_Comm cart = MPI_COMM_NULL;
    MPI_Cart_create(MPI_COMM_WORLD, 3, dims, periodic, /*reorder=*/0, &cart);
    cart_ = std::shared_ptr<MPI_Comm>(new MPI_Comm(cart), [](MPI_Comm* c) {
      MPI_Comm_free(c);
      delete c;
    });
    MPI_Comm_rank(cart, &rank_);
    MPI_Comm_size(cart, &processes_);
    domain_ = domain_of(global, rank_);
    for (int axis = 0; axis < 3; ++axis)
      MPI_Cart_shift(cart, 2 - axis, 1, &neighbors_[static_cast<std::size_t>(axis)][0],
                     &neighbors_[static_cast<std::size_t>(axis)][1]);
  }

  const Domain& domain() const { return domain_; }
  Vec3 process_grid() const { return grid_of_processes_; }
  int processes() const { return processes_; }
  int rank() const { return rank_; }
  bool is_root() const { return rank_ == 0; }

  // Troca de bordas, um eixo por vez. Os cantos chegam em etapas: o valor que veio do vizinho
  // em x segue junto na troca em y, e assim por diante.
  template <class T>
  void exchange(Grid<T>& grid) {
    const double start = MPI_Wtime();
    for (std::size_t axis = 0; axis < 3; ++axis) {
      if (grid.ghost()[axis] == 0) continue;
      if (grid_of_processes_[axis] == 1) {
        wrap_axis(grid, axis);  // eixo não dividido: o vizinho é o próprio bloco
        continue;
      }
      const std::array<MPI_Datatype, 4>& slab = slabs_for(grid)[axis];
      const int before = neighbors_[axis][0], after = neighbors_[axis][1];
      // As quatro operações são iniciadas sem esperar, e só então aguardadas. Com envio e
      // recebimento bloqueantes, todos poderiam ficar esperando uns pelos outros.
      // As etiquetas separam os dois sentidos: com dois processos no eixo, o vizinho de
      // antes e o de depois são o mesmo.
      constexpr int kToAfter = 0, kToBefore = 1;
      std::array<MPI_Request, 4> requests;
      MPI_Irecv(grid.data(), 1, slab[kGhostBefore], before, kToAfter, *cart_, &requests[0]);
      MPI_Irecv(grid.data(), 1, slab[kGhostAfter], after, kToBefore, *cart_, &requests[1]);
      MPI_Isend(grid.data(), 1, slab[kEdgeAfter], after, kToAfter, *cart_, &requests[2]);
      MPI_Isend(grid.data(), 1, slab[kEdgeBefore], before, kToBefore, *cart_, &requests[3]);
      MPI_Waitall(4, requests.data(), MPI_STATUSES_IGNORE);
    }
    times_.halo += MPI_Wtime() - start;
  }

  // Soma os valores de todos os processos; todos recebem o total.
  void sum(std::span<std::int64_t> values) const {
    const double start = MPI_Wtime();
    MPI_Allreduce(MPI_IN_PLACE, values.data(), static_cast<int>(values.size()), MPI_INT64_T, MPI_SUM, *cart_);
    times_.reduce += MPI_Wtime() - start;
  }

  CommTimes times() const { return times_; }

  // Um valor de cada processo, reunidos no principal. Nos demais, devolve vazio.
  std::vector<double> collect(double value) const {
    std::vector<double> all(is_root() ? static_cast<std::size_t>(processes_) : 0);
    MPI_Gather(&value, 1, MPI_DOUBLE, all.data(), 1, MPI_DOUBLE, 0, *cart_);
    return all;
  }

  // Reúne no processo principal os pedaços de uma região da grade. Nos demais, devolve vazio.
  std::vector<std::uint8_t> gather(const Vec3& origin, const Vec3& size, std::vector<std::uint8_t> piece) const {
    if (volume(size) > std::numeric_limits<int>::max())
      throw std::runtime_error("região grande demais para reunir em um processo");
    if (!is_root()) {
      if (!piece.empty())
        MPI_Send(piece.data(), static_cast<int>(piece.size()), MPI_UINT8_T, 0, kGatherTag, *cart_);
      return {};
    }
    std::vector<std::uint8_t> whole(static_cast<std::size_t>(volume(size)));
    for (int source = 0; source < processes_; ++source) {
      const Box box = intersect(domain_of(domain_.global, source), origin, size);
      const std::int64_t count = volume(box.size());
      if (count == 0) continue;
      if (source != 0) {
        piece.resize(static_cast<std::size_t>(count));
        MPI_Recv(piece.data(), static_cast<int>(count), MPI_UINT8_T, source, kGatherTag, *cart_,
                 MPI_STATUS_IGNORE);
      }
      auto from = piece.begin();
      const int width = box.size()[0];
      for (int z = box.lo[2]; z < box.hi[2]; ++z)
        for (int y = box.lo[1]; y < box.hi[1]; ++y) {
          const std::int64_t to = (box.lo[0] - origin[0]) +
                                  static_cast<std::int64_t>(size[0]) *
                                      ((y - origin[1]) + static_cast<std::int64_t>(size[1]) * (z - origin[2]));
          std::copy(from, from + width, whole.begin() + to);
          from += width;
        }
    }
    return whole;
  }

 private:
  static int world_size() {
    int processes = 0;
    MPI_Comm_size(MPI_COMM_WORLD, &processes);
    return processes;
  }

  static constexpr int kGatherTag = 2;
  // Posição de cada região na lista de um eixo.
  enum Slab : std::size_t { kGhostBefore, kEdgeBefore, kEdgeAfter, kGhostAfter };

  Domain domain_of(const Vec3& global, int rank) const {
    int c[3];
    MPI_Cart_coords(*cart_, rank, 3, c);
    return block_of(global, grid_of_processes_, {c[2], c[1], c[0]});
  }

  // Um "subarray" descreve ao MPI um bloco dentro de uma grade maior. Com ele, o MPI lê e grava
  // direto na grade, sem que seja preciso juntar as células em um buffer.
  // Criar esses tipos custa caro, então ficam guardados por formato de grade e tipo de célula.
  struct SlabSet {
    Vec3 size, ghost;
    MPI_Datatype cell;
    std::array<std::array<MPI_Datatype, 4>, 3> types;

    SlabSet(const Vec3& n, const Vec3& g, MPI_Datatype cell_type) : size(n), ghost(g), cell(cell_type) {
      const int total[3] = {n[2] + 2 * g[2], n[1] + 2 * g[1], n[0] + 2 * g[0]};
      for (std::size_t axis = 0; axis < 3; ++axis) {
        types[axis].fill(MPI_DATATYPE_NULL);
        if (g[axis] == 0) continue;
        const int starts_at[4] = {-g[axis], 0, n[axis] - g[axis], n[axis]};
        for (std::size_t s = 0; s < 4; ++s) {
          const Box box = halo_slab(n, g, axis, starts_at[s]);
          const Vec3 extent = box.size();
          const int part[3] = {extent[2], extent[1], extent[0]};
          const int start[3] = {box.lo[2] + g[2], box.lo[1] + g[1], box.lo[0] + g[0]};
          MPI_Type_create_subarray(3, total, part, start, MPI_ORDER_C, cell, &types[axis][s]);
          MPI_Type_commit(&types[axis][s]);
        }
      }
    }
    // O destrutor devolve os tipos ao MPI automaticamente quando o objeto deixa de existir (RAII).
    // Copiar o objeto levaria a devolvê-los duas vezes, então a cópia é proibida com "= delete".
    ~SlabSet() {
      for (auto& axis : types)
        for (MPI_Datatype& type : axis)
          if (type != MPI_DATATYPE_NULL) MPI_Type_free(&type);
    }
    SlabSet(const SlabSet&) = delete;
    SlabSet& operator=(const SlabSet&) = delete;
  };

  template <class T>
  const std::array<std::array<MPI_Datatype, 4>, 3>& slabs_for(const Grid<T>& grid) {
    const MPI_Datatype cell = mpi_type<T>();
    for (const auto& set : slabs_)
      if (set->cell == cell && set->size == grid.size() && set->ghost == grid.ghost()) return set->types;
    slabs_.push_back(std::make_shared<SlabSet>(grid.size(), grid.ghost(), cell));
    return slabs_.back()->types;
  }

  // shared_ptr conta quantos donos existem e libera o recurso quando o último some.
  std::shared_ptr<MPI_Comm> cart_;
  std::vector<std::shared_ptr<SlabSet>> slabs_;
  Vec3 grid_of_processes_{1, 1, 1};
  Domain domain_{};
  int rank_ = 0, processes_ = 1;
  // "mutable" permite acumular o tempo em funções const: medir não altera a simulação.
  mutable CommTimes times_;
  std::array<std::array<int, 2>, 3> neighbors_{};  // por eixo: {anterior, seguinte}
};

}  // namespace cellsim
