import { LineChart, legend } from "./chart.js";
import { loadJson } from "./data.js";
import { decimal, element, percent, table } from "./format.js";
import { ACUTE_WEEKS, Player } from "./player.js";
import { CellRenderer, PlaneRenderer, VolumeRenderer } from "./renderers.js";

const YEAR = 52;
const AIDS_THRESHOLD = 0.3;
// Nas imagens, as duas etapas da infecção têm a mesma cor, e as saudáveis viram um fundo claro.
const IMAGE_COLORS = { healthy: "#d5e4f5", infected: "#e8601c", dead: "#3d4450" };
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

// Na vista aproximada há espaço para distinguir as duas etapas da infecção.
const CELL_COLORS = { healthy: "#d5e4f5", infected_a1: "#e8601c", infected_a2: "#f2b705", dead: "#3d4450" };

// Rótulos sobre a imagem 2D. As ondas avançam uma célula por semana, então a borda de cima de cada
// uma sai da semana: `edge - semana`, medido nos dados. Somem quando as duas se encontram.
// Valem só para a seed e a região usadas aqui.
const LABELS = { from: 16, to: 92, side: 250, items: [
  { text: "fonte", edge: 107, style: "left:24%;transform:translate(-50%,-100%)" },
  { text: "onda única", edge: 191, style: "right:0;transform:translateY(-100%)" },
] };

function waveLabels(container) {
  const nodes = LABELS.items.map((item) => element("span", { style: item.style }, item.text));
  container.append(...nodes);
  return (step) => {
    container.hidden = step < LABELS.from || step > LABELS.to;
    nodes.forEach((node, i) => { node.style.top = `${(100 * (LABELS.items[i].edge - step - 2)) / LABELS.side}%`; });
  };
}

// As três fases, com a semana em que cada uma começa nesta simulação.
function phasesOf(healthy, texts) {
  const onset = healthy.findIndex((value, week) => week > 2 * ACUTE_WEEKS && value < AIDS_THRESHOLD);
  return [0, ACUTE_WEEKS + 1, onset].map((start, i) => ({ start, ...texts[i] }));
}

async function simulation(section, name, { tickYears, viewsFor, texts, onStep }) {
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
    threshold: { value: AIDS_THRESHOLD, label: "limiar da AIDS: 30%" },
    onSelect: (week) => { player.pause(); player.seek(week); },
  });

  const values = meta.curves.map((c) => element("b", {}));
  find("numbers").append(...meta.curves.map((c, i) =>
    element("li", {}, element("i", { class: "line", style: `--color:${c.color}` }), `${c.label} `, values[i])));
  find("legend").append(legend(meta.curves.map((c) => ({ label: c.label, color: IMAGE_COLORS[c.name], kind: "square" }))));

  const phases = phasesOf(meta.curves.find((c) => c.name === "healthy").values, texts);
  const buttons = phases.map((phase, i) => {
    const button = element("button", { type: "button" }, `${i + 1}. ${phase.title}`);
    button.addEventListener("click", () => { player.pause(); player.seek(phase.show ?? phase.start); });
    return button;
  });
  find("phases").append(...buttons);

  player = new Player(section, folder, meta, viewsFor(find, meta.groups.map((g) => IMAGE_COLORS[g.curve]),
    meta.groups.map((g) => CELL_COLORS[g.name])), {
    startStep: 0,
    onStep: (step) => {
      chart.setCursor(step);
      onStep?.(step);
      const current = phases.findLastIndex((phase) => step >= phase.start);
      buttons.forEach((button, i) => button.setAttribute("aria-pressed", i === current));
      // Só troca o texto ao mudar de fase, para não repetir a leitura em leitores de tela.
      if (find("caption").textContent !== phases[current].text) find("caption").textContent = phases[current].text;
      meta.curves.forEach((c, i) => { values[i].textContent = percent(c.values[step]); });
    },
  });
  return { player, find, meta };
}

// Liga os botões de vista: mostra só os elementos com data-view igual à escolhida.
async function viewSwitch(section, player) {
  const inputs = [...section.querySelectorAll(".views input")];
  const choose = (name) => {
    for (const node of section.querySelectorAll("[data-view]")) node.hidden = node.dataset.view !== name;
    return player.select(name);
  };
  for (const input of inputs) input.addEventListener("change", () => choose(input.value));
  await choose(inputs.find((input) => input.checked).value);
}

whenNear(byId("tecido-2d"), async () => {
  const moveLabels = waveLabels(byId("tecido-2d").querySelector('[data-role="labels"]'));
  const { player, find, meta } = await simulation(byId("tecido-2d"), "web_hiv_2d", {
    tickYears: 2,
    onStep: moveLabels,
    texts: [
      { title: "Infecção aguda", text: "Os pontos laranja são as primeiras infectadas, 5% do tecido. Em 4 semanas o vírus toma quase tudo. As células morrem, são repostas por novas, e o tecido se recupera." },
      { title: "Latência", show: 60, text: "O tecido parece saudável, mas a infecção continua. O quadrado com anéis é uma fonte: um grupo de células no centro se reinfecta sem parar e solta uma nova onda a cada 7 semanas. Na vista Tecido, o contorno sozinho é uma onda única: ela passa, e o tecido atrás se recupera." },
      { title: "AIDS", text: "As fontes tomaram o tecido, e menos de 30% das células estão saudáveis. As listras são ondas seguidas: cada célula adoece, morre, é reposta e adoece de novo. Aqui isso ocorre aos 4,5 anos; na média das simulações, por volta dos 7." },
    ],
    // Região em volta de uma fonte
    viewsFor: (find, colors, cellColors) => [{ name: "grid",
      create: (size) => new PlaneRenderer(find("grid"), size, colors, { x: 60, y: 0, side: 250 }) },
    // Centro da mesma fonte
    { name: "cells", data: "grid",
      create: (size) => new CellRenderer(find("cells"), size, cellColors, { x: 100, y: 80, side: 40 }) }],
  });
  find("cells-legend").append(legend(meta.groups.map((g) => ({ label: g.label, color: CELL_COLORS[g.name], kind: "square" }))));
  await viewSwitch(byId("tecido-2d"), player);
});

whenNear(byId("tecido-3d"), async () => {
  const section = byId("tecido-3d");
  let volume;
  const { player, find } = await simulation(section, "web_hiv_3d", {
    tickYears: 1,
    texts: [
      { title: "Infecção aguda", text: "Começa com só 0,5% das células infectadas. Em 5 semanas o vírus toma quase todo o cubo, e depois o tecido se recupera." },
      { title: "Latência", show: 60, text: "Cada onda é a superfície de um cubo que cresce, como uma caixa oca. No corte, ela aparece como um contorno laranja, e o tecido por onde passou já se recuperou. Um bloco cheio é uma onda que acabou de chegar ao corte." },
      { title: "AIDS", text: "As ondas se cruzam por todo lado, e menos de 30% das células estão saudáveis. Isso leva cerca de 2 anos, contra 7 em média no 2D." },
    ],
    viewsFor: (find, colors) => [
      { name: "slice", create: (size) => new PlaneRenderer(find("slice"), size, colors, { x: 25, y: 25, side: 250 }) },
      { name: "volume", create: (size) => (volume = new VolumeRenderer(find("volume"), size, colors)) },
    ],
  });
  find("hide-healthy").addEventListener("change", (event) => {
    if (volume) { volume.shown[0] = !event.target.checked; volume.refresh(); }
  });
  find("cut").addEventListener("input", (event) => {
    if (volume) { volume.cut = event.target.value / 100; volume.refresh(); }
  });
  await viewSwitch(section, player);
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
