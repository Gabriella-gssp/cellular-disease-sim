"""Imagem com alguns quadros de uma execução 2D, lado a lado.

Uso: python tools/plot_frames.py results/hiv_2d --steps 5 18 25 200 --crop 0 0 200 200
"""

import argparse
from pathlib import Path

import numpy as np
from common import INK, MUTED, load_meta, plt
from matplotlib.colors import ListedColormap
from matplotlib.patches import Patch


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("run", type=Path)
    parser.add_argument("--steps", type=int, nargs="+", required=True)
    parser.add_argument("--crop", type=int, nargs=4, metavar=("X", "Y", "LARGURA", "ALTURA"))
    args = parser.parse_args()

    meta = load_meta(args.run)
    frames = meta["frames"]
    missing = [s for s in args.steps if s not in frames["steps"]]
    if missing or len(frames["size"]) != 2:
        parser.error(f"quadros não salvos: {missing}" if missing else "só há suporte a 2D")
    width, height = frames["size"]
    data = np.memmap(args.run / frames["file"], dtype=np.uint8, mode="r").reshape(-1, height, width)
    x, y, w, h = args.crop or (0, 0, width, height)

    groups = meta["groups"]
    cmap = ListedColormap([g["color"] for g in groups])
    fig, axes = plt.subplots(1, len(args.steps), figsize=(3.2 * len(args.steps), 3.9), squeeze=False)
    for ax, step in zip(axes[0], args.steps):
        image = data[frames["steps"].index(step), y:y + h, x:x + w]
        ax.imshow(image, cmap=cmap, vmin=-0.5, vmax=len(groups) - 0.5, interpolation="nearest")
        ax.set_title(f"{meta['step_unit'].capitalize()} {step}", color=INK, fontsize=10, loc="left")
        ax.set_axis_off()
    fig.legend(handles=[Patch(color=g["color"], label=g["label"]) for g in groups], loc="lower left",
               bbox_to_anchor=(0.12, 0.1), ncols=len(groups), frameon=False, labelcolor=MUTED, fontsize=9)
    fig.savefig(args.run / "frames.png", dpi=130, bbox_inches="tight")
    print(args.run / "frames.png")


if __name__ == "__main__":
    main()
