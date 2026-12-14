"""Roda a mesma configuração com várias seeds e calcula média e desvio-padrão das curvas.

Uso: python tools/ensemble.py configs/hiv_2d.json --samples 200

Grava em results/<nome>_ensemble/:
  runs/<seed>/  séries de cada amostra
  mean.csv      média e desvio-padrão entre amostras, por passo e curva
"""

import argparse
import json
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from common import ROOT, load_fractions, load_meta


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("config", type=Path)
    parser.add_argument("--samples", type=int, default=100)
    parser.add_argument("--first-seed", type=int, default=1)
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    parser.add_argument("--out", type=Path)
    parser.add_argument("--binary", type=Path, default=ROOT / "build" / "cellsim")
    args = parser.parse_args()

    name = json.loads(args.config.read_text(encoding="utf-8"))["name"]
    out = args.out or ROOT / "results" / f"{name}_ensemble"
    if (out / "runs").exists():
        parser.error(f"{out} já tem amostras; apague a pasta ou use --out")

    # Cada amostra é um processo independente; as threads só esperam por eles.
    def simulate(seed: int) -> Path:
        run = out / "runs" / str(seed)
        subprocess.run([args.binary, args.config, "--seed", str(seed), "--out", run, "--no-frames", "--quiet"],
                       check=True)
        return run

    seeds = range(args.first_seed, args.first_seed + args.samples)
    with ThreadPoolExecutor(args.jobs) as pool:
        runs = list(pool.map(simulate, seeds))

    meta = load_meta(runs[0])
    loaded = [load_fractions(run, meta) for run in runs]
    steps, names = loaded[0][0], list(loaded[0][1])
    columns = [steps]
    for curve in names:
        samples = np.array([fractions[curve] for _, fractions in loaded])
        columns += [samples.mean(axis=0), samples.std(axis=0, ddof=1 if len(runs) > 1 else 0)]
    header = "step," + ",".join(f"{c}_mean,{c}_std" for c in names)
    np.savetxt(out / "mean.csv", np.column_stack(columns), delimiter=",", header=header, comments="", fmt="%.8g")
    print(f"{len(runs)} amostras em {out}")


if __name__ == "__main__":
    main()
