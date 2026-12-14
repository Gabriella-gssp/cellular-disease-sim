"""Imagem com alguns quadros de uma execução, lado a lado: grade 2D ou fatia de uma grade 3D.

Uso: python tools/plot_frames.py results/hiv_2d --steps 5 18 25 200 --crop 0 0 200 200
     python tools/plot_frames.py results/hiv_3d_figura --view slice --steps 5 26 52 104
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
    parser.add_argument("--view", help="nome da vista; o padrão é a primeira")
    parser.add_argument("--crop", type=int, nargs=4, metavar=("X", "Y", "LARGURA", "ALTURA"))
    args = parser.parse_args()

    meta = load_meta(args.run)
    views = {view["name"]: view for view in meta["views"]}
    frames = views.get(args.view or next(iter(views), None))
    if frames is None:
        parser.error(f"vista não encontrada; disponíveis: {', '.join(views) or 'nenhuma'}")
    missing = [s for s in args.steps if s not in frames["steps"]]
    if missing:
        parser.error(f"quadros não salvos: {missing}")
    if len(frames["size"]) == 3 and frames["size"][2] != 1:
        parser.error("a vista é um volume; escolha uma fatia")
    width, height = frames["size"][:2]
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
    fig.savefig(args.run / f"{frames['name']}.png", dpi=130, bbox_inches="tight")
    print(args.run / f"{frames['name']}.png")


if __name__ == "__main__":
    main()
