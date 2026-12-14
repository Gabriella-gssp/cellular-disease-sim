"""Mede strong e weak scaling em 2D e 3D.

Uso: python bench/run_benchmarks.py --rounds 7

Experimentos, todos com o modelo de HIV:
  strong   grade fixa de 16,8 milhões de células (4096² e 256³), dividida entre mais processos
  weak     2,1 milhões de células por processo; a grade cresce junto com os processos
  ceiling  cópias independentes do programa sequencial, sem comunicação: o teto da máquina
  shape    formas de dividir a grade entre 8 processos

A velocidade do processador muda com a temperatura e a fonte de energia. Por isso cada rodada mede
todos os casos, em ordem sorteada, e o speedup é calculado dentro da rodada. O script não começa na
bateria e descarta a rodada em que o notebook sair da tomada.

Grava bench/results/benchmarks.csv (uma linha por medição) e machine.json.
"""

import argparse
import csv
import json
import platform
import random
import subprocess
import tempfile
import time
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESULTS = ROOT / "bench" / "results"
PROCESSES = (1, 2, 4, 8, 16)
STRONG = {2: (4096, 4096), 3: (256, 256, 256)}
# Para cada número de processos, uma grade com 2^21 células por processo, o mais quadrada possível.
WEAK = {
    2: {1: (2048, 1024), 2: (2048, 2048), 4: (4096, 2048), 8: (4096, 4096), 16: (8192, 4096)},
    3: {1: (128, 128, 128), 2: (128, 128, 256), 4: (128, 256, 256), 8: (256, 256, 256), 16: (256, 256, 512)},
}
SHAPES = {2: ("1x8x1", "2x4x1", "4x2x1", "8x1x1"), 3: ("1x1x8", "1x2x4", "2x2x2", "8x1x1")}
PARAMS = {
    2: {"tau": 4, "r": 4, "p_hiv": 0.05, "p_repl": 0.99, "p_infec": 1e-5},
    3: {"tau": 4, "r": 13, "p_hiv": 0.005, "p_repl": 0.99, "p_infec": 1e-6},
}
FIELDS = ["round", "experiment", "dims", "processes", "grid", "process_grid", "steps", "seconds",
          "mcells_per_second", "halo_seconds", "wait_seconds"]


def on_mains() -> bool:
    """True se houver energia da tomada, ou se a máquina não tiver bateria."""
    supplies = list(Path("/sys/class/power_supply").glob("*/online"))
    return not supplies or any(p.read_text().strip() == "1" for p in supplies)


def mpi_command(processes: int) -> list[str]:
    # Até 8, um processo por núcleo; com 16, mais processos que núcleos (hyper-threading). Dentro do
    # WSL2 isso vale só para os núcleos virtuais: quem escolhe o núcleo físico é o Windows.
    binding = ["--map-by", "core", "--bind-to", "core"] if processes <= 8 else ["--use-hwthread-cpus",
                                                                               "--bind-to", "hwthread"]
    return ["mpirun", *binding, "-np", str(processes), str(ROOT / "build" / "cellsim_mpi")]


class Bench:
    def __init__(self, tmp: Path, steps: int):
        self.tmp, self.steps = tmp, steps

    def config(self, size: tuple) -> Path:
        path = self.tmp / f"{'x'.join(map(str, size))}.json"
        if path.exists():  # regravar atrapalharia as cópias simultâneas que já estão lendo
            return path
        path.write_text(json.dumps({
            "name": "bench", "disease": "hiv", "params": PARAMS[len(size)], "steps": self.steps, "seed": 1,
            "grid": {"size": size, "neighborhood": "moore"}}))
        return path

    def start(self, command: list[str], size: tuple, tag: str, extra: tuple = ()) -> tuple:
        out = self.tmp / tag
        process = subprocess.Popen([*command, self.config(size), "--no-frames", "--quiet", "--out", out, *extra])
        return process, out

    @staticmethod
    def finish(started: tuple) -> dict:
        process, out = started
        if process.wait() != 0:
            raise RuntimeError(f"a simulação falhou: {process.args}")
        return json.loads((out / "meta.json").read_text())

    def measure(self, case: dict) -> dict:
        size, n = case["size"], case["processes"]
        row = {"experiment": case["experiment"], "dims": len(size), "processes": n, "steps": self.steps,
               "grid": "x".join(map(str, size)), "process_grid": "", "halo_seconds": 0.0, "wait_seconds": 0.0}
        cells = self.steps
        for s in size:
            cells *= s
        serial = [str(ROOT / "build" / "cellsim")]
        if case["experiment"] == "ceiling":
            metas = [self.finish(r) for r in [self.start(serial, size, f"copy{i}") for i in range(n)]]
            # As cópias não terminam juntas; somar as velocidades estima o total da máquina.
            row["seconds"] = sum(m["elapsed_seconds"] for m in metas) / n
            row["mcells_per_second"] = sum(cells / m["elapsed_seconds"] for m in metas) / 1e6
            return row
        if n == 0:  # programa sequencial, sem MPI
            meta = self.finish(self.start(serial, size, "serial"))
        else:
            extra = ("--process-grid", case["shape"]) if "shape" in case else ()
            meta = self.finish(self.start(mpi_command(n), size, "mpi", extra))
            row["halo_seconds"] = sum(meta["communication_seconds"]["halo"]) / n
            row["wait_seconds"] = sum(meta["communication_seconds"]["reduce"]) / n
            row["process_grid"] = "x".join(map(str, meta["process_grid"]))
        row["seconds"] = meta["elapsed_seconds"]
        row["mcells_per_second"] = cells / meta["elapsed_seconds"] / 1e6
        return row


def all_cases() -> list[dict]:
    cases = []
    for dims in (2, 3):
        # processes = 0 marca o programa sequencial, baseline de todos os speedups.
        cases += [{"experiment": "strong", "size": STRONG[dims], "processes": n} for n in (0, *PROCESSES)]
        cases += [{"experiment": "weak", "size": WEAK[dims][max(n, 1)], "processes": n} for n in (0, *PROCESSES)]
        cases += [{"experiment": "ceiling", "size": WEAK[dims][1], "processes": n} for n in PROCESSES]
        cases += [{"experiment": "shape", "size": STRONG[dims], "processes": 8, "shape": s} for s in SHAPES[dims]]
    return cases


def describe_machine(rounds: int) -> dict:
    cpu = next((line.split(":", 1)[1].strip() for line in Path("/proc/cpuinfo").read_text().splitlines()
                if line.startswith("model name")), "desconhecido")
    first_line = lambda *cmd: subprocess.run(cmd, capture_output=True, text=True).stdout.splitlines()[0]
    return {"date": date.today().isoformat(), "cpu": cpu, "system": platform.platform(),
            "compiler": first_line("g++", "--version"), "mpi": first_line("mpirun", "--version"),
            "commit": first_line("git", "-C", str(ROOT), "describe", "--always", "--dirty"), "rounds": rounds}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--rounds", type=int, default=7)
    parser.add_argument("--steps", type=int, default=100)
    parser.add_argument("--pause", type=float, default=2, help="segundos de descanso entre medições")
    parser.add_argument("--out", type=Path, default=RESULTS)
    args = parser.parse_args()
    if not on_mains():
        parser.error("o notebook está na bateria; ligue na tomada para medir")

    rows, done, attempts = [], 0, 0
    with tempfile.TemporaryDirectory() as tmp:
        bench = Bench(Path(tmp), args.steps)
        bench.measure({"experiment": "strong", "size": STRONG[2], "processes": 8})  # aquecimento, descartado
        while done < args.rounds:
            attempts += 1
            if attempts > 2 * args.rounds:
                raise SystemExit("muitas rodadas descartadas; verifique a fonte de energia")
            cases = all_cases()
            random.Random(attempts).shuffle(cases)
            current, valid = [], True
            for case in cases:
                time.sleep(args.pause)
                current.append({"round": done + 1, **bench.measure(case)})
                if not on_mains():
                    valid = False
                    break
            if not valid:
                print("rodada descartada: o notebook saiu da tomada", flush=True)
                time.sleep(60)
                continue
            rows += current
            done += 1
            print(f"rodada {done}/{args.rounds} às {time.strftime('%H:%M:%S')}", flush=True)

    args.out.mkdir(parents=True, exist_ok=True)
    with open(args.out / "benchmarks.csv", "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, FIELDS)
        writer.writeheader()
        for row in rows:
            writer.writerow({k: f"{v:.6g}" if isinstance(v, float) else v for k, v in row.items()})
    (args.out / "machine.json").write_text(
        json.dumps(describe_machine(args.rounds), indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{len(rows)} medições em {args.out}")


if __name__ == "__main__":
    main()
