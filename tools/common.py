"""Leitura das saídas do simulador e estilo comum dos gráficos."""

import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")  # gera arquivos sem abrir janela
import matplotlib.pyplot as plt
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
INK, MUTED, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"


def load_meta(run: Path) -> dict:
    return json.loads((run / "meta.json").read_text(encoding="utf-8"))


def curves_of(meta: dict) -> list[dict]:
    """Une os grupos que compartilham a mesma curva (ex.: infectadas A1 e A2)."""
    curves: dict[str, dict] = {}
    for column, group in enumerate(meta["groups"], start=1):
        curve = curves.setdefault(group["curve"], {"name": group["curve"], "color": group["color"],
                                                   "label": group["label"], "columns": []})
        curve["columns"].append(column)
        if len(curve["columns"]) > 1:
            # "Infectada A1" + "Infectada A2" -> "Infectada"
            curve["label"] = " ".join(a for a, b in zip(curve["label"].split(), group["label"].split()) if a == b)
    return list(curves.values())


def load_fractions(run: Path, meta: dict) -> tuple[np.ndarray, dict[str, np.ndarray]]:
    """Passos e fração da grade em cada curva."""
    table = np.loadtxt(run / "series.csv", delimiter=",", skiprows=1, ndmin=2)
    cells = np.prod(meta["grid"]["size"])
    return table[:, 0], {c["name"]: table[:, c["columns"]].sum(axis=1) / cells for c in curves_of(meta)}


def style_axes(ax) -> None:
    ax.grid(axis="y", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for side in ("top", "right", "left"):
        ax.spines[side].set_visible(False)
    ax.spines["bottom"].set_color(AXIS)
    ax.tick_params(colors=MUTED, length=0, labelsize=9)
    ax.xaxis.label.set_color(MUTED)
    ax.yaxis.label.set_color(MUTED)
