"""Compara um ensemble do HIV com os dados publicados em Figueirêdo et al. (2008).

Uso: python tools/validate_hiv.py results/hiv_2d_ensemble --lattice square

Grava na pasta do ensemble: samples.csv (latência por amostra), validation.json e validation.png.
"""

import argparse
import csv
import json
from pathlib import Path

import numpy as np
from common import AXIS, INK, MUTED, ROOT, curves_of, load_fractions, load_meta, plt, style_axes

AIDS_THRESHOLD = 0.30
WEEKS_PER_YEAR = 52


def aids_onset(healthy: np.ndarray, primary_end: int) -> int | None:
    """Primeira semana, depois da infecção primária, com saudáveis abaixo de 30%.

    Na infecção primária as saudáveis também caem abaixo de 30%. Por isso a busca só começa quando
    elas já se recuperaram. Uma amostra pode nunca cruzar o limiar; nesse caso devolve None.
    """
    recovered = primary_end + np.argmax(healthy[primary_end:] >= AIDS_THRESHOLD)
    below = np.flatnonzero(healthy[recovered:] < AIDS_THRESHOLD)
    return int(recovered + below[0]) if below.size else None


def read_reference(lattice: str) -> dict[str, dict[int, float]]:
    lines = (ROOT / "tools" / "reference" / "figueiredo2008.csv").read_text(encoding="utf-8").splitlines()
    reference: dict[str, dict[int, float]] = {}
    for row in csv.DictReader(line for line in lines if not line.startswith("#")):
        if row["lattice"] == lattice:
            reference.setdefault(row["curve"], {})[int(row["week"])] = float(row["fraction"])
    return reference


def plot(out: Path, meta: dict, mean: dict, std: dict, reference: dict, samples: int) -> None:
    """Dois painéis, como no artigo: semanas na fase aguda e anos depois dela."""
    fig, (left, right) = plt.subplots(1, 2, figsize=(10, 4.8), sharey=True, width_ratios=[1, 1.6],
                                      layout="constrained")
    weeks = np.arange(len(mean["healthy"]))
    for ax, scale, first, last in ((left, 1, 0, 12), (right, WEEKS_PER_YEAR, 26, weeks[-1])):
        shown = slice(first, last + 1)
        for curve in curves_of(meta):
            name, color = curve["name"], curve["color"]
            x, m, s = weeks[shown] / scale, mean[name][shown], std[name][shown]
            ax.fill_between(x, np.clip(m - s, 0, 1), np.clip(m + s, 0, 1), color=color, alpha=0.12, linewidth=0)
            ax.plot(x, m, color=color, linewidth=2, label=curve["label"])
            points = [(w / scale, f) for w, f in reference.get(name, {}).items() if first <= w <= last]
            if points:
                ax.plot(*zip(*points), "o", markersize=6, markerfacecolor="white", markeredgecolor=color,
                        markeredgewidth=1.4, clip_on=False, zorder=3)
        ax.axhline(AIDS_THRESHOLD, color=MUTED, linewidth=1.2, linestyle=(0, (6, 4)), zorder=1)
        style_axes(ax)
    left.set(xlabel="Semanas", ylabel="Fração das células", ylim=(-0.02, 1.02), xlim=(0, 12))
    right.set(xlabel="Anos", xlim=(0.5, weeks[-1] / WEEKS_PER_YEAR))
    right.text(right.get_xlim()[1], AIDS_THRESHOLD + 0.015, "limiar da AIDS: 30%", color=MUTED, fontsize=8.5,
               ha="right")
    handles, labels = left.get_legend_handles_labels()
    handles.append(plt.Line2D([], [], marker="o", linestyle="", markerfacecolor="white", markeredgecolor=AXIS,
                              markeredgewidth=1.4, markersize=6))
    labels.append("Figueirêdo et al. (2008)")
    size = "×".join(str(n) for n in meta["grid"]["size"])
    fig.suptitle(f"HIV, grade {size}: média e desvio-padrão de {samples} simulações", x=0.01, ha="left",
                 color=INK, fontsize=11.5)
    fig.legend(handles, labels, loc="outside lower left", ncols=4, frameon=False, labelcolor=MUTED, fontsize=9)
    fig.savefig(out / "validation.png", dpi=150)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ensemble", type=Path)
    parser.add_argument("--lattice", choices=("square", "triangular", "cubic"), required=True)
    args = parser.parse_args()

    runs = sorted((args.ensemble / "runs").iterdir(), key=lambda p: int(p.name))
    meta = load_meta(runs[0])
    tau = meta["params"]["tau"]
    primary_end = 2 * (tau + 1)
    data = [load_fractions(run, meta)[1] for run in runs]
    curves = {name: np.array([d[name] for d in data]) for name in data[0]}
    mean = {name: values.mean(axis=0) for name, values in curves.items()}
    std = {name: values.std(axis=0, ddof=1) for name, values in curves.items()}

    onsets = [aids_onset(healthy, primary_end) for healthy in curves["healthy"]]
    with open(args.ensemble / "samples.csv", "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(["seed", "aids_onset_week", "latency_weeks"])
        for run, onset in zip(runs, onsets):
            writer.writerow([run.name, onset if onset is not None else "",
                             onset - primary_end if onset is not None else ""])
    crossed = np.array([o for o in onsets if o is not None])

    # Diferença para o artigo, em erros-padrão da nossa média. O artigo também tem erro amostral,
    # menor que o nosso (1000 amostras), que não entra na conta.
    reference = read_reference(args.lattice)
    print(f"{'semana':>7} {'curva':<9} {'artigo':>7} {'nosso':>7} {'dif.':>7} {'erro-padrão':>12}")
    differences = []
    for name, points in reference.items():
        for week, value in points.items():
            if week >= len(mean[name]):
                continue
            difference = mean[name][week] - value
            differences.append(abs(difference))
            error = std[name][week] / np.sqrt(len(runs))
            print(f"{week:>7} {name:<9} {value:7.3f} {mean[name][week]:7.3f} {difference:+7.3f} {error:12.4f}")

    final = {name: float(m[-1]) for name, m in mean.items()}
    summary = {
        "samples": len(runs),
        "grid": meta["grid"]["size"],
        "infected_peak": {"week": int(np.argmax(mean["infected"][:primary_end + 1])),
                          "fraction": float(mean["infected"][:primary_end + 1].max())},
        "healthy_at_primary_end": float(mean["healthy"][primary_end]),
        "aids_onset_week": {"mean": float(crossed.mean()), "std": float(crossed.std(ddof=1)),
                            "standard_error": float(crossed.std(ddof=1) / np.sqrt(crossed.size))},
        "latency_weeks_mean": float(crossed.mean() - primary_end),
        "samples_without_onset": len(runs) - int(crossed.size),
        "mean_curve_onset_week": aids_onset(mean["healthy"], primary_end),
        "final_fractions": final,
        "theory_final_fractions": {"healthy": 1 / (tau + 3), "infected": (tau + 1) / (tau + 3),
                                   "dead": 1 / (tau + 3)},
        "max_abs_difference_to_article": float(max(differences)),
        "mean_abs_difference_to_article": float(np.mean(differences)),
    }
    (args.ensemble / "validation.json").write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n",
                                                   encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    plot(args.ensemble, meta, mean, std, reference, len(runs))


if __name__ == "__main__":
    main()
