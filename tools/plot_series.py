"""Gráfico das séries temporais de uma execução.

Uso: python tools/plot_series.py results/hiv_2d
"""

import argparse
from pathlib import Path

from common import INK, MUTED, curves_of, load_fractions, load_meta, plt, style_axes


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("run", type=Path)
    run = parser.parse_args().run
    meta = load_meta(run)
    steps, fractions = load_fractions(run, meta)

    fig, ax = plt.subplots(figsize=(8, 4.5))
    for curve in curves_of(meta):
        ax.plot(steps, fractions[curve["name"]], color=curve["color"], linewidth=2, label=curve["label"])
    style_axes(ax)
    ax.set(xlabel=meta["step_unit"].capitalize(), ylabel="Fração das células", ylim=(-0.02, 1.02),
           xlim=(steps[0], steps[-1]))
    size = "×".join(str(n) for n in meta["grid"]["size"])
    ax.set_title(f"{meta['name']}, grade {size}, seed {meta['seed']}", loc="left", color=INK, fontsize=11, pad=28)
    ax.legend(loc="lower left", bbox_to_anchor=(0, 1), ncols=4, frameon=False, labelcolor=MUTED, fontsize=9)
    fig.savefig(run / "series.png", dpi=150, bbox_inches="tight")
    print(run / "series.png")


if __name__ == "__main__":
    main()
