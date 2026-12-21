import { LineChart, legend } from "./chart.js";
import { loadJson } from "./data.js";
import { decimal, element, percent, table } from "./format.js";
import { Player } from "./player.js";
import { PlaneRenderer, VolumeRenderer } from "./renderers.js";

const YEAR = 52;
const byId = (id) => document.getElementById(id);
const fractionAxis = { domain: [0, 1], ticks: [0, 0.25, 0.5, 0.75, 1].map((v) => [v, `${v * 100}%`]), format: percent };
const range = (first, last, every = 1) =>
  Array.from({ length: Math.floor((last - first) / every) + 1 }, (_, i) => first + i * every);

function fail(section, error) {
  console.error(error);
  section.append(element("p", { class: "error", role: "alert" }, `Não foi possível carregar esta parte: ${error.message}`));
}

// Só baixa os dados de uma seção quando ela se aproxima da tela.
function whenNear(section, start) {
  const observer = new IntersectionObserver((entries) => {
    if (!entries.some((e) => e.isIntersecting)) return;
    observer.disconnect();
    start().catch((error) => fail(section, error));
  }, { rootMargin: "400px" });
  observer.observe(section);
}

async function simulation(section, name, { startStep, tickYears, viewsFor }) {
  const folder = `data/${name}`;
  const meta = await loadJson(`${folder}/meta.json`);
  const find = (role) => section.querySelector(`[data-role="${role}"]`);
  const weeks = range(0, meta.curves[0].values.length - 1);
  let player;
  const chart = new LineChart(find("chart"), {
    label: "Fração de células saudáveis, infectadas e mortas ao longo do tempo",
    x: { domain: [0, weeks.at(-1)], ticks: range(0, weeks.at(-1), tickYears * YEAR).map((w) => [w, `${w / YEAR}`]),
      title: "Anos", format: (w) => `Semana ${w}` },
    y: fractionAxis,
    series: meta.curves.map((c) => ({ label: c.label, color: c.color, x: weeks, y: c.values })),
    threshold: { value: 0.3, label: "limiar da AIDS: 30%" },
    onSelect: (week) => { player.pause(); player.seek(week); },
  });

  const values = meta.curves.map((c) => element("b", {}));
  find("numbers").append(...meta.curves.map((c, i) =>
    element("li", {}, element("i", { class: "line", style: `--color:${c.color}` }), `${c.label} `, values[i])));
  find("legend").append(legend(meta.groups.map((g) => ({ ...g, kind: "square" }))));

  player = new Player(section, folder, meta, viewsFor(find, meta.groups.map((g) => g.color)), {
    startStep,
    onStep: (step) => {
      chart.setCursor(step);
      meta.curves.forEach((c, i) => { values[i].textContent = percent(c.values[step]); });
    },
  });
  return { player, find, meta };
}

whenNear(byId("tecido-2d"), async () => {
  const { player } = await simulation(byId("tecido-2d"), "web_hiv_2d", {
    startStep: 60, tickYears: 2,
    viewsFor: (find, colors) => [{ name: "grid", create: (size) => new PlaneRenderer(find("grid"), size, colors) }],
  });
  await player.select("grid");
});

whenNear(byId("tecido-3d"), async () => {
  const section = byId("tecido-3d");
  let volume;
  const { player, find, meta } = await simulation(section, "web_hiv_3d", {
    startStep: 60, tickYears: 1,
    viewsFor: (find, colors) => [
      { name: "slice", create: (size) => new PlaneRenderer(find("slice"), size, colors) },
      { name: "volume", create: (size) => (volume = new VolumeRenderer(find("volume"), size, colors)) },
    ],
  });
  const choose = async (name) => {
    for (const view of ["slice", "volume"]) {
      find(view).hidden = view !== name;
      find(`${view}-note`).hidden = view !== name;
    }
    find("volume-options").hidden = name !== "volume";
    await player.select(name);
  };
  for (const input of section.querySelectorAll('input[name="vista"]')) {
    input.addEventListener("change", () => choose(input.value));
  }
  meta.groups.forEach((group, i) => {
    const box = element("input", { type: "checkbox" });
    box.checked = i !== 0;  // igual ao padrão de VolumeRenderer
    box.addEventListener("change", () => { if (volume) { volume.shown[i] = box.checked; volume.refresh(); } });
    find("states").append(element("label", {}, box, ` ${group.label}`));
  });
  find("cut").addEventListener("input", (event) => {
    if (volume) { volume.cut = event.target.value / 100; volume.refresh(); }
  });
  await choose(section.querySelector('input[name="vista"]:checked').value);
});

whenNear(byId("validacao"), async () => {
  const [data, meta] = await Promise.all([loadJson("data/validation.json"), loadJson("data/web_hiv_2d/meta.json")]);
  for (const [key, years] of [["2d", 14], ["3d", 6]]) {
    const { curves, article, summary } = data[key];
    const root = byId(`validacao-${key}`);
    const panel = (first, last, x) => {
      const weeks = range(first, last);
      const cut = (list) => list.slice(first, last + 1);
      const series = meta.curves.map((c) => {
        const { mean, std } = curves[c.name];
        return { label: c.label, color: c.color, x: weeks, y: cut(mean),
          low: cut(mean).map((m, i) => Math.max(0, m - std[first + i])),
          high: cut(mean).map((m, i) => Math.min(1, m + std[first + i])) };
      });
      for (const c of meta.curves) {
        const points = (article[c.name] ?? []).filter(([w]) => w >= first && w <= last);
        if (points.length) series.push({ label: c.label, color: c.color, points: true,
          x: points.map((p) => p[0]), y: points.map((p) => p[1]) });
      }
      const box = element("div");
      root.append(box);
      new LineChart(box, { label: `Média de ${summary.samples} simulações em ${key.toUpperCase()} e pontos do artigo`,
        x: { domain: [first, last], format: (w) => `Semana ${w}`, ...x }, y: fractionAxis, series,
        threshold: { value: data.threshold, label: "limiar da AIDS: 30%" } });
    };
    const last = Math.min(years * YEAR, curves.healthy.mean.length - 1);
    panel(0, 12, { ticks: range(0, 12, 2).map((w) => [w, `${w}`]), title: "Semanas, fase aguda" });
    panel(YEAR / 2, last, { title: "Anos",
      ticks: range(YEAR, last, (key === "2d" ? 2 : 1) * YEAR).map((w) => [w, `${w / YEAR}`]) });

    const rows = [];
    for (const c of meta.curves) for (const [week, value] of article[c.name] ?? []) {
      const ours = curves[c.name].mean[week];
      if (ours !== undefined) rows.push([`${c.label}, semana ${week}`, percent(value), percent(ours)]);
    }
    byId(`tabela-${key}`).append(table(`${key.toUpperCase()}, ${summary.samples} simulações`,
      ["Ponto", "Artigo", "Este projeto"], rows));
  }
  byId("legenda-validacao").append(legend([
    ...meta.curves,
    { label: "Artigo de 2008", color: "#666", kind: "ring" },
  ]));
});

whenNear(byId("desempenho"), async () => {
  const data = await loadJson("data/benchmarks.json");
  const styles = { measured: "#6a4bc4", ceiling: "#555b66", ideal: "#b4b8c0" };
  const times = (v) => `${decimal(v)}x`;
  for (const dims of ["2d", "3d"]) {
    const measured = data.strong[dims];
    const ceiling = data.ceiling[dims];
    const at = measured.map((_, i) => i);
    const ideal = measured.map((m) => m.processes).filter((n) => n <= 8);
    new LineChart(byId(`speedup-${dims}`), {
      label: `Speedup em ${dims.toUpperCase()} com 1 a 16 processos`,
      x: { domain: [-0.2, at.length - 0.8], ticks: at.map((i) => [i, `${measured[i].processes}`]), title: "Processos",
        format: (i) => `${measured[i].processes} ${measured[i].processes === 1 ? "processo" : "processos"}` },
      y: { domain: [0, 8.4], ticks: [0, 2, 4, 6, 8].map((v) => [v, `${v}x`]), format: times },
      series: [
        { label: "Ideal", color: styles.ideal, x: ideal.map((_, i) => i), y: ideal },
        { label: "Teto da máquina", color: styles.ceiling, dashed: true, x: at, y: ceiling.map((c) => c.speedup) },
        { label: "Medido", color: styles.measured, markers: true, x: at, y: measured.map((m) => m.speedup),
          low: measured.map((m) => m.min), high: measured.map((m) => m.max) },
      ],
    });
  }
  byId("legenda-desempenho").append(legend([
    { label: "Medido", color: styles.measured },
    { label: "Teto da máquina", color: styles.ceiling, kind: "dashed" },
    { label: "Ideal", color: styles.ideal },
  ]));
  byId("tabela-desempenho").append(table("Speedup sobre a versão sequencial",
    ["Processos", "2D", "Teto 2D", "3D", "Teto 3D"],
    data.strong["2d"].map((row, i) => [`${row.processes}`, times(row.speedup), times(data.ceiling["2d"][i].speedup),
      times(data.strong["3d"][i].speedup), times(data.ceiling["3d"][i].speedup)])));
});
