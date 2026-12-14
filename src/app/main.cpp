#include <charconv>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>

#include "app/backend.hpp"
#include "diseases/registry.hpp"

namespace {

constexpr const char* kUsage =
    "Uso: cellsim <config.json> [opções]\n"
    "     mpirun -np N cellsim_mpi <config.json> [opções]\n"
    "  --seed N      troca a seed da configuração\n"
    "  --out PASTA   pasta de saída (padrão: results/<nome>)\n"
    "  --no-frames   grava só as séries temporais\n"
    "  --quiet       não mostra o resumo\n";

std::uint64_t parse_seed(std::string_view text) {
  std::uint64_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size())
    throw std::invalid_argument("--seed: esperado um inteiro não negativo");
  return value;
}

int run(int argc, char** argv) {
  std::string config_path;
  std::string seed;
  cellsim::RunOptions options;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    const auto value = [&]() -> std::string {
      if (i + 1 >= argc) throw std::invalid_argument(arg + ": falta o valor");
      return argv[++i];
    };
    if (arg == "--seed") seed = value();
    else if (arg == "--out") options.out_dir = value();
    else if (arg == "--no-frames") options.frames = false;
    else if (arg == "--quiet") options.quiet = true;
    else if (arg == "--help") { if (cellsim::AppSession::is_root()) std::cout << kUsage; return 0; }
    else if (config_path.empty() && !arg.starts_with("--")) config_path = arg;
    else throw std::invalid_argument("argumento desconhecido: " + arg);
  }
  if (config_path.empty()) {
    if (cellsim::AppSession::is_root()) std::cerr << kUsage;
    return 2;
  }

  cellsim::RunConfig config = cellsim::parse_config(cellsim::load_json(config_path));
  if (!seed.empty()) config.seed = parse_seed(seed);
  if (options.out_dir.empty()) options.out_dir = std::filesystem::path("results") / config.name;

  const auto& registry = cellsim::disease_registry();
  const auto found = registry.find(config.disease);
  if (found == registry.end()) {
    std::string names;
    for (const auto& entry : registry) names += " " + entry.first;
    throw std::invalid_argument("doença desconhecida: " + config.disease + ". Disponíveis:" + names);
  }
  found->second(config, options);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const cellsim::AppSession session(argc, argv);
  try {
    return run(argc, argv);
  } catch (const std::exception& e) {
    std::cerr << "Erro: " << e.what() << '\n' << std::flush;
    cellsim::AppSession::abort(1);
    return 1;
  }
}
