"""Prepara os dados da página: compacta os quadros e reúne séries, validação e benchmarks.

Uso: python tools/export_web.py

Lê results/web_hiv_2d, results/web_hiv_3d, os ensembles de validação e bench/results/summary.csv.
Grava em web/data/, que é versionada.

Formato dos quadros: 2 bits por célula (4 células por byte, a primeira nos bits menos
significativos), em blocos de quadros consecutivos comprimidos com gzip. A página começa a tocar
assim que o primeiro bloco chega.
"""

import csv
import gzip
import json
import shutil
from pathlib import Path

import numpy as np
from common import ROOT, curves_of, load_fractions, load_meta
from validate_hiv import AIDS_THRESHOLD, read_reference

DATA = ROOT / "web" / "data"
RUNS = ("web_hiv_2d", "web_hiv_3d")
ENSEMBLES = {"2d": ("hiv_2d_900_ensemble", "square"), "3d": ("hiv_3d_figura_ensemble", "cubic")}
CHUNK_CELLS = 8_000_000  # células por bloco: 2 MB depois de descomprimir


def pack(cells: np.ndarray) -> bytes:
    """4 células por byte. Exige estados de 0 a 3 e total múltiplo de 4."""
    if cells.max() > 3 or cells.size % 4:
        raise ValueError("os quadros não cabem em 2 bits por célula")
    quads = cells.reshape(-1, 4)
    return (quads[:, 0] | quads[:, 1] << 2 | quads[:, 2] << 4 | quads[:, 3] << 6).astype(np.uint8).tobytes()


def write_json(path: Path, content: dict) -> None:
    path.write_text(json.dumps(content, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")


def rounded(values: np.ndarray) -> list[float]:
    return [round(float(v), 4) for v in values]


def export_view(run: Path, out: Path, view: dict) -> dict:
    cells = int(np.prod(view["size"]))
    frames = np.memmap(run / view["file"], dtype=np.uint8, mode="r").reshape(-1, cells)
    if len(frames) != len(view["steps"]):
        raise ValueError(f"{run / view['file']}: número de quadros diferente do meta.json")
    per_chunk = max(1, CHUNK_CELLS // cells)
    chunks = []
    for first in range(0, len(frames), per_chunk):
        name = f"{view['name']}_{len(chunks):02d}.bin"
        # mtime=0: exportar de novo os mesmos dados gera arquivos idênticos
        (out / name).write_bytes(gzip.compress(pack(np.asarray(frames[first:first + per_chunk])), 9, mtime=0))
        chunks.append(name)
    return {"size": view["size"], "origin": view["origin"], "reduce": view["reduce"], "steps": view["steps"],
            "frames_per_chunk": per_chunk, "chunks": chunks}


def export_run(name: str) -> None:
    run, out = ROOT / "results" / name, DATA / name
    meta = load_meta(run)
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    steps, fractions = load_fractions(run, meta)
    if not np.array_equal(steps, np.arange(len(steps))):
        raise ValueError(f"{run}: a página espera uma linha por passo")
    content = {key: meta[key] for key in ("disease", "params", "grid", "seed", "version", "step_unit", "groups")}
    content["curves"] = [{"name": c["name"], "label": c["label"], "color": c["color"],
                          "values": rounded(fractions[c["name"]])} for c in curves_of(meta)]
    content["views"] = {view["name"]: export_view(run, out, view) for view in meta["views"]}
    write_json(out / "meta.json", content)
    size = sum(f.stat().st_size for f in out.iterdir())
    print(f"{out.relative_to(ROOT)}: {size / 1e6:.1f} MB, código {meta['version']}")


def export_validation() -> None:
    content: dict = {"threshold": AIDS_THRESHOLD}
    for key, (name, lattice) in ENSEMBLES.items():
        folder = ROOT / "results" / name
        with open(folder / "mean.csv", encoding="utf-8") as f:
            rows = list(csv.DictReader(f))
        column = lambda field: rounded(np.array([float(r[field]) for r in rows]))
        content[key] = {
            "summary": json.loads((folder / "validation.json").read_text(encoding="utf-8")),
            "curves": {c: {"mean": column(f"{c}_mean"), "std": column(f"{c}_std")}
                       for c in ("healthy", "infected", "dead")},
            "article": {c: sorted(points.items()) for c, points in read_reference(lattice).items()},
        }
    write_json(DATA / "validation.json", content)


def export_benchmarks() -> None:
    with open(ROOT / "bench" / "results" / "summary.csv", encoding="utf-8") as f:
        rows = [r for r in csv.DictReader(f) if r["experiment"] in ("strong", "ceiling")]
    machine = json.loads((ROOT / "bench" / "results" / "machine.json").read_text(encoding="utf-8"))
    content: dict = {"cpu": machine["cpu"], "rounds": machine["rounds"]}
    for row in rows:
        content.setdefault(row["experiment"], {}).setdefault(f"{row['dims']}d", []).append(
            {"processes": int(row["processes"]), "speedup": float(row["speedup"]),
             "min": float(row["speedup_min"]), "max": float(row["speedup_max"])})
    write_json(DATA / "benchmarks.json", content)


def main() -> None:
    for name in RUNS:
        export_run(name)
    export_validation()
    export_benchmarks()


if __name__ == "__main__":
    main()
