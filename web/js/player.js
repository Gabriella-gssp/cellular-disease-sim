// Controles de animação. Uma ou mais vistas (grade, fatia, volume) dividem os mesmos controles.
import { Frames } from "./data.js";

export const ACUTE_WEEKS = 10;  // 2(τ+1), a duração da infecção primária no artigo

export class Player {
  // views: [{ name, data, create(size) -> objeto com draw(cells) }]
  // data: nome da vista nos dados, se for diferente. Vistas com os mesmos dados dividem o download.
  constructor(root, folder, meta, views, { startStep, onStep }) {
    this.find = (role) => root.querySelector(`[data-role="${role}"]`);
    this.onStep = onStep;
    this.step = startStep;
    const sources = new Map();
    this.views = new Map(views.map((v) => {
      const data = v.data ?? v.name;
      if (!sources.has(data)) sources.set(data, new Frames(folder, meta.views[data]));
      return [v.name, { ...v, frames: sources.get(data) }];
    }));
    this.slider = this.find("slider");
    this.playButton = this.find("play");
    this.playButton.addEventListener("click", () => (this.playing ? this.pause() : this.play()));
    this.find("restart").addEventListener("click", () => this.show(0));
    this.slider.addEventListener("input", () => { this.pause(); this.show(Number(this.slider.value)); });
  }

  // Troca de vista na mesma semana, ou na mais próxima que ela tiver.
  async select(name) {
    this.view = this.views.get(name);
    this.failed(null);
    try {
      this.view.renderer ??= this.view.create(this.view.frames.view.size);
    } catch (error) {
      this.pause();
      this.failed(error);
      return;
    }
    this.slider.max = this.view.frames.steps.length - 1;
    await this.seek(this.step);
  }

  seek(step) {
    const { steps } = this.view.frames;
    const distance = (i) => Math.abs(steps[i] - step);
    return this.show(steps.reduce((best, _, i) => (distance(i) < distance(best) ? i : best), 0));
  }

  async show(frame) {
    const { view } = this;
    this.frame = frame;
    this.slider.value = frame;
    // O token descarta respostas atrasadas quando outro quadro já foi pedido.
    const token = (this.token = {});
    if (!view.frames.isReady(frame)) this.find("status").textContent = "Carregando…";
    try {
      await view.frames.ensure(frame);
    } catch (error) {
      if (token === this.token) { this.pause(); this.failed(error); }
      return;
    }
    if (token !== this.token) return;
    this.failed(null);
    view.renderer.draw(view.frames.unpack(frame));
    this.step = view.frames.steps[frame];
    this.slider.setAttribute("aria-valuetext", `Semana ${this.step}`);
    const years = (this.step / 52).toLocaleString("pt-BR", { maximumFractionDigits: 1 });
    this.find("week").textContent = this.step < 52 ? `Semana ${this.step}` : `Semana ${this.step} (${years} anos)`;
    this.onStep(this.step);
  }

  failed(error) {
    this.find("status").textContent = error ? error.message : "";
  }

  play() {
    this.playing = true;
    this.playButton.textContent = "Pausar";
    const { steps } = this.view.frames;
    if (this.frame >= steps.length - 1) this.show(0);
    this.tick();
  }

  pause() {
    this.playing = false;
    this.playButton.textContent = "Reproduzir";
    clearTimeout(this.timer);
  }

  // A espera segue o intervalo entre os quadros, que não é sempre o mesmo.
  tick() {
    clearTimeout(this.timer);
    const { steps } = this.view.frames;
    const next = this.frame + 1;
    if (next >= steps.length) { this.pause(); return; }
    // A fase aguda dura só 10 semanas; em ritmo normal, passaria sem dar tempo de ver.
    const chosen = Number(this.find("speed").value);
    const weeksPerSecond = steps[this.frame] < ACUTE_WEEKS ? Math.min(2, chosen) : chosen;
    this.timer = setTimeout(async () => {
      await this.show(next);
      if (this.playing) this.tick();
    }, (1000 * (steps[next] - steps[this.frame])) / weeksPerSecond);
  }
}
