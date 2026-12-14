"""Gera os gráficos e o resumo dos benchmarks.

Uso: python bench/plot_benchmarks.py

Lê bench/results/benchmarks.csv; grava summary.csv ao lado e docs/img/desempenho.png.
"""

import csv
import sys
from collections import defaultdict
from pathlib import Path
from statistics import median

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from common import AXIS, INK, MUTED, plt, style_axes  # noqa: E402

RESULTS = ROOT / "bench" / "results"
COLORS = {2: "#257de0", 3: "#e8601c"}
PROCESSES = (1, 2, 4, 8, 16)


def load() -> dict:
    """medições[(experimento, dimensão, processos, malha)][rodada] = linha do CSV"""
    data: dict = defaultdict(dict)
    with open(RESULTS / "benchmarks.csv", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            shape = row["process_grid"] if row["experiment"] == "shape" else ""
            data[row["experiment"], int(row["dims"]), int(row["processes"]), shape][int(row["round"])] = row
    return data


def speedups(data: dict, experiment: str, dims: int, processes: int, shape: str = "") -> list[float]:
    """Velocidade em relação ao sequencial da MESMA rodada, o que cancela variações da máquina."""
    if experiment == "ceiling":
        base = data["ceiling", dims, 1, ""]
    else:
        base = data["strong" if experiment == "shape" else experiment, dims, 0, ""]
    runs = data[experiment, dims, processes, shape]
    rate = lambda row: float(row["mcells_per_second"])
    return [rate(runs[r]) / rate(base[r]) for r in sorted(runs)]


def share(data: dict, dims: int, processes: int, field: str) -> float:
    """Parcela mediana do tempo, em %, no experimento strong."""
    return median(100 * float(r[field]) / float(r["seconds"]) for r in data["strong", dims, processes, ""].values())


def write_summary(data: dict) -> None:
    with open(RESULTS / "summary.csv", "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["experiment", "dims", "processes", "process_grid", "mcells_per_second", "speedup",
                         "speedup_min", "speedup_max", "efficiency"])
        for (experiment, dims, processes, shape), runs in sorted(data.items()):
            if processes == 0:
                continue
            s = speedups(data, experiment, dims, processes, shape)
            rate = median(float(r["mcells_per_second"]) for r in runs.values())
            writer.writerow([experiment, dims, processes, shape, f"{rate:.0f}", f"{median(s):.2f}", f"{min(s):.2f}",
                             f"{max(s):.2f}", f"{median(s) / processes:.2f}"])


def plot(data: dict) -> None:
    fig, axes = plt.subplots(1, 3, figsize=(12.5, 4.6), layout="constrained")
    panels = (("strong", False, "Strong scaling: speedup", "Vezes o sequencial"),
              ("strong", True, "Strong scaling: eficiência", "Speedup ÷ processos"),
              ("weak", True, "Weak scaling: eficiência", "Speedup ÷ processos"))
    positions = range(len(PROCESSES))
    for ax, (experiment, efficiency, title, ylabel) in zip(axes, panels):
        scale = [1 / n if efficiency else 1 for n in PROCESSES]
        ax.axvspan(3.5, 4.4, color="#f4f4f4", linewidth=0, zorder=0)
        ax.plot(positions, [n * k for n, k in zip(PROCESSES, scale)], color=AXIS, linewidth=1.5, label="Ideal")
        for dims, color in COLORS.items():
            samples = [speedups(data, experiment, dims, n) for n in PROCESSES]
            ceiling = [median(speedups(data, "ceiling", dims, n)) * k for n, k in zip(PROCESSES, scale)]
            ax.fill_between(positions, [min(s) * k for s, k in zip(samples, scale)],
                            [max(s) * k for s, k in zip(samples, scale)], color=color, alpha=0.12, linewidth=0)
            ax.plot(positions, ceiling, color=color, linewidth=1.5, linestyle=(0, (5, 3)), alpha=0.75,
                    label=f"Teto da máquina, {dims}D")
            ax.plot(positions, [median(s) * k for s, k in zip(samples, scale)], "o-", color=color, linewidth=2,
                    markersize=7, markeredgecolor="white", markeredgewidth=1.5, label=f"Medido, {dims}D")
        style_axes(ax)
        ax.set_title(title, loc="left", color=INK, fontsize=10.5)
        ax.set(xlabel="Processos", ylabel=ylabel, xlim=(-0.3, 4.4), ylim=(0, 1.1 if efficiency else 9))
        digits = 1 if efficiency else 0
        ax.yaxis.set_major_formatter(lambda value, _, digits=digits: f"{value:.{digits}f}".replace(".", ","))
        ax.set_xticks(list(positions), [str(n) for n in PROCESSES])
    axes[0].text(4.35, 0.15, "mais\nprocessos\nque núcleos", color=MUTED, fontsize=8, ha="right", va="bottom")
    handles, labels = axes[0].get_legend_handles_labels()
    order = [labels.index(x) for x in ("Medido, 2D", "Medido, 3D", "Teto da máquina, 2D", "Teto da máquina, 3D", "Ideal")]
    fig.legend([handles[i] for i in order], [labels[i] for i in order], loc="outside lower left", ncols=5,
               frameon=False, labelcolor=MUTED, fontsize=9)
    fig.savefig(ROOT / "docs" / "img" / "desempenho.png", dpi=150)


def main() -> None:
    data = load()
    write_summary(data)
    plot(data)
    print("| Processos | Speedup 2D | Speedup 3D | Teto 2D | Teto 3D | Espera 2D | Espera 3D | Bordas 2D | Bordas 3D |")
    print("|---|---|---|---|---|---|---|---|---|")
    number = lambda value, digits: f"{value:.{digits}f}".replace(".", ",")
    for n in PROCESSES:
        cells = [f"{number(median(speedups(data, e, d, n)), 1)}x" for e in ("strong", "ceiling") for d in (2, 3)]
        cells += [f"{number(share(data, d, n, f), digits)}%"
                  for f, digits in (("wait_seconds", 0), ("halo_seconds", 1)) for d in (2, 3)]
        print(f"| {n} | " + " | ".join(cells) + " |")


if __name__ == "__main__":
    main()
