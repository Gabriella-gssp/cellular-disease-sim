// Gráfico de linhas em SVG, com cursor, dica de valores e navegação por teclado.
import { element } from "./format.js";

const NS = "http://www.w3.org/2000/svg";
const MARGIN = { top: 12, right: 14, bottom: 40, left: 46 };

function svg(tag, attributes, text) {
  const node = document.createElementNS(NS, tag);
  for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);
  if (text !== undefined) node.textContent = text;
  return node;
}

// options:
//   label      descrição para leitores de tela
//   x          { domain, ticks: [[valor, texto]], title, format }
//   y          { domain, ticks: [[valor, texto]], format }
//   series     [{ label, color, x, y, low, high, dashed, markers, points }]
//              low/high: faixa; points: pontos vazados, sem linha
//   threshold  { value, label }
//   onSelect   chamada com o x escolhido por clique ou teclado
export class LineChart {
  constructor(container, options) {
    this.options = options;
    this.container = container;
    container.classList.add("chart");
    this.tooltip = element("div", { class: "tooltip", hidden: "" });
    this.container.append(this.tooltip);
    this.lines = options.series.filter((s) => !s.points);
    this.xs = [...new Set(this.lines.flatMap((s) => s.x))].sort((a, b) => a - b);
    this.lookup = this.lines.map((s) => new Map(s.x.map((x, i) => [x, i])));
    this.cursorValue = null;
    new ResizeObserver(() => this.render()).observe(container);
  }

  render() {
    const width = this.container.clientWidth;
    if (!width || width === this.width) return;
    this.width = width;
    const height = this.options.height ?? 260;
    const { x, y, series, threshold } = this.options;
    const right = width - MARGIN.right;
    const bottom = height - MARGIN.bottom;
    this.px = (v) => MARGIN.left + ((v - x.domain[0]) / (x.domain[1] - x.domain[0])) * (right - MARGIN.left);
    this.py = (v) => bottom - ((v - y.domain[0]) / (y.domain[1] - y.domain[0])) * (bottom - MARGIN.top);

    const root = svg("svg", { width, height, viewBox: `0 0 ${width} ${height}`, tabindex: 0, role: "img",
      "aria-label": this.options.label });
    for (const [value, text] of y.ticks) {
      root.append(svg("line", { class: "grid", x1: MARGIN.left, x2: right, y1: this.py(value), y2: this.py(value) }));
      root.append(svg("text", { x: MARGIN.left - 8, y: this.py(value) + 4, "text-anchor": "end" }, text));
    }
    for (const [value, text] of x.ticks) {
      root.append(svg("text", { x: this.px(value), y: bottom + 18, "text-anchor": "middle" }, text));
    }
    root.append(svg("text", { x: (MARGIN.left + right) / 2, y: height - 4, "text-anchor": "middle" }, x.title));

    if (threshold) {
      const at = this.py(threshold.value);
      root.append(svg("line", { class: "threshold", x1: MARGIN.left, x2: right, y1: at, y2: at }));
      root.append(svg("text", { class: "halo", x: right, y: at - 6, "text-anchor": "end" }, threshold.label));
    }
    for (const s of series) if (s.low) {
      const top = s.x.map((v, i) => `${this.px(v)},${this.py(s.high[i])}`);
      const base = s.x.map((v, i) => `${this.px(v)},${this.py(s.low[i])}`).reverse();
      root.append(svg("polygon", { points: [...top, ...base].join(" "), fill: s.color, opacity: 0.13 }));
    }
    for (const s of series) if (!s.points) {
      const points = s.x.map((v, i) => `${this.px(v)},${this.py(s.y[i])}`).join(" ");
      root.append(svg("polyline", { class: "series", points, stroke: s.color,
        ...(s.dashed ? { "stroke-dasharray": "6 4" } : {}) }));
    }
    for (const s of series) if (s.points || s.markers) {
      s.x.forEach((v, i) => root.append(svg("circle", { cx: this.px(v), cy: this.py(s.y[i]), r: 4, "stroke-width": 2,
        ...(s.points ? { fill: "#fff", stroke: s.color } : { fill: s.color, stroke: "#fff" }) })));
    }
    this.cursor = svg("line", { class: "cursor", y1: MARGIN.top, y2: bottom, visibility: "hidden" });
    this.hover = svg("line", { class: "hover", y1: MARGIN.top, y2: bottom, visibility: "hidden" });
    root.append(this.cursor, this.hover);

    root.addEventListener("pointermove", (event) => this.showAt(this.nearest(event)));
    root.addEventListener("pointerleave", () => this.hide());
    root.addEventListener("blur", () => this.hide());
    root.addEventListener("click", (event) => this.options.onSelect?.(this.nearest(event)));
    root.addEventListener("keydown", (event) => this.onKey(event));
    this.root?.remove();
    this.root = root;
    this.container.prepend(root);
    this.setCursor(this.cursorValue);
  }

  nearest(event) {
    const at = event.clientX - this.root.getBoundingClientRect().left;
    return this.xs.reduce((best, v) => (Math.abs(this.px(v) - at) < Math.abs(this.px(best) - at) ? v : best));
  }

  onKey(event) {
    const direction = { ArrowLeft: -1, ArrowRight: 1 }[event.key];
    if (direction) {
      const last = this.xs.length - 1;
      const index = this.shown === undefined ? 0 : this.xs.indexOf(this.shown) + direction;
      this.showAt(this.xs[Math.min(last, Math.max(0, index))]);
      event.preventDefault();
    } else if (event.key === "Enter" && this.shown !== undefined) {
      this.options.onSelect?.(this.shown);
    }
  }

  showAt(value) {
    this.shown = value;
    const at = this.px(value);
    this.hover.setAttribute("x1", at);
    this.hover.setAttribute("x2", at);
    this.hover.setAttribute("visibility", "visible");
    const rows = [];
    this.lines.forEach((s, k) => {
      const i = this.lookup[k].get(value);
      if (i === undefined) return;
      const key = element("i", { style: `border-color:${s.color};border-top-style:${s.dashed ? "dashed" : "solid"}` });
      rows.push(element("div", {}, key, element("b", {}, this.options.y.format(s.y[i])), ` ${s.label}`));
    });
    this.tooltip.replaceChildren(element("div", { class: "when" }, this.options.x.format(value)), ...rows);
    this.tooltip.hidden = false;
    const width = this.tooltip.offsetWidth;
    this.tooltip.style.left = `${at + 12 + width > this.width ? Math.max(0, at - 12 - width) : at + 12}px`;
  }

  hide() {
    this.shown = undefined;
    this.tooltip.hidden = true;
    this.hover.setAttribute("visibility", "hidden");
  }

  // Marca permanente, usada para acompanhar a animação.
  setCursor(value) {
    this.cursorValue = value;
    if (!this.cursor || value === null) return;
    this.cursor.setAttribute("x1", this.px(value));
    this.cursor.setAttribute("x2", this.px(value));
    this.cursor.setAttribute("visibility", "visible");
  }
}

export function legend(items) {
  return element("ul", { class: "legend" }, ...items.map(({ label, color, kind = "line" }) =>
    element("li", {}, element("i", { class: kind, style: `--color:${color}` }), label)));
}
