// Desenho de um quadro: plano em canvas 2D e volume em WebGL2.
import { rgb } from "./format.js";

export class PlaneRenderer {
  // region: parte do quadro que aparece, { x, y, side }. Mostrar menos células deixa cada uma maior.
  constructor(canvas, size, colors, region) {
    canvas.width = canvas.height = region.side;
    this.rowLength = size[0];
    this.region = region;
    this.context = canvas.getContext("2d");
    this.image = this.context.createImageData(region.side, region.side);
    this.pixels = new Uint32Array(this.image.data.buffer);
    // Um inteiro por cor, na ordem de bytes ABGR (little-endian, como em todos os navegadores atuais).
    this.palette = colors.map(rgb).map(([r, g, b]) => ((255 << 24) | (b << 16) | (g << 8) | r) >>> 0);
  }

  draw(cells) {
    const { x, y, side } = this.region;
    for (let row = 0, i = 0; row < side; row++) {
      const start = (y + row) * this.rowLength + x;
      for (let column = 0; column < side; column++) this.pixels[i++] = this.palette[cells[start + column]];
    }
    this.context.putImageData(this.image, 0, 0);
  }
}

// Vista aproximada: poucas células, grandes, separadas por linhas.
export class CellRenderer {
  constructor(canvas, size, colors, region) {
    this.scale = 24;  // pixels por célula; a tela reduz para a largura disponível
    canvas.width = canvas.height = region.side * this.scale;
    this.rowLength = size[0];
    this.region = region;
    this.colors = colors;
    this.context = canvas.getContext("2d");
  }

  draw(cells) {
    const { context, scale, region: { x, y, side } } = this;
    for (let row = 0; row < side; row++) {
      for (let column = 0; column < side; column++) {
        context.fillStyle = this.colors[cells[(y + row) * this.rowLength + x + column]];
        context.fillRect(column * scale, row * scale, scale, scale);
      }
    }
    context.fillStyle = "#191c2140";
    for (let i = 0; i <= side; i++) {
      context.fillRect(i * scale - 1, 0, 2, side * scale);
      context.fillRect(0, i * scale - 1, side * scale, 2);
    }
  }
}

const VERTEX = `#version 300 es
in vec2 corner;
out vec2 screen;
void main() { screen = corner; gl_Position = vec4(corner, 0.0, 1.0); }`;

// Cada pixel lança um raio que atravessa o volume célula por célula e para na primeira visível.
const FRAGMENT = `#version 300 es
precision highp float;
precision highp int;
precision highp usampler3D;
in vec2 screen;
out vec4 color;
uniform usampler3D cells;
uniform vec3 size;
uniform vec3 eye, right, up, forward;
uniform vec3 palette[4];
uniform bool shown[4];
uniform float cut;      // fração do volume mantida no eixo z

void main() {
  vec3 ray = normalize(forward + screen.x * right + screen.y * up);
  ray = mix(ray, vec3(1e-6), lessThan(abs(ray), vec3(1e-6)));
  vec3 limit = vec3(size.xy, floor(size.z * cut));
  vec3 a = -eye / ray, b = (limit - eye) / ray;
  vec3 near = min(a, b), far = max(a, b);
  float enter = max(max(near.x, near.y), max(near.z, 0.0));
  float leave = min(far.x, min(far.y, far.z));
  color = vec4(0.0);
  if (enter >= leave) return;

  vec3 position = eye + ray * enter;
  vec3 cell = clamp(floor(position), vec3(0.0), limit - 1.0);
  vec3 direction = sign(ray);
  vec3 delta = abs(1.0 / ray);
  vec3 next = (cell + max(direction, 0.0) - eye) / ray;
  vec3 face = vec3(equal(near, vec3(enter)));
  int steps = int(size.x + size.y + size.z);
  for (int i = 0; i < steps; i++) {
    int state = int(texelFetch(cells, ivec3(cell), 0).r);
    if (shown[state]) {
      float light = dot(face, vec3(0.82, 1.05, 0.95)) / max(dot(face, vec3(1.0)), 1.0);
      float depth = 1.0 - 0.3 * smoothstep(1.9, 3.4, distance(eye, cell) / size.x);
      color = vec4(palette[state] * light * depth, 1.0);
      return;
    }
    face = vec3(0.0);
    if (next.x < next.y && next.x < next.z) { cell.x += direction.x; next.x += delta.x; face.x = 1.0; }
    else if (next.y < next.z)               { cell.y += direction.y; next.y += delta.y; face.y = 1.0; }
    else                                    { cell.z += direction.z; next.z += delta.z; face.z = 1.0; }
    if (any(lessThan(cell, vec3(0.0))) || any(greaterThanEqual(cell, limit))) return;
  }
}`;

export class VolumeRenderer {
  constructor(canvas, size, colors) {
    this.canvas = canvas;
    this.size = size;
    this.shown = [true, true, true, true];
    this.cut = 0.5;  // começa aberto ao meio, para mostrar o interior
    this.yaw = 0.7;
    this.pitch = 0.5;
    const gl = canvas.getContext("webgl2", { antialias: false });
    if (!gl) throw new Error("Este navegador não oferece WebGL2, necessário para o volume. A fatia continua disponível.");
    this.gl = gl;
    this.colors = new Float32Array(colors.flatMap((c) => rgb(c).map((v) => v / 255)));
    this.setup();
    canvas.addEventListener("webglcontextlost", (event) => event.preventDefault());
    canvas.addEventListener("webglcontextrestored", () => { this.setup(); if (this.cells) this.draw(this.cells); });
    this.listen();
  }

  setup() {
    const gl = this.gl;
    const program = gl.createProgram();
    for (const [type, source] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]]) {
      const shader = gl.createShader(type);
      gl.shaderSource(shader, source);
      gl.compileShader(shader);
      gl.attachShader(program, shader);
    }
    gl.bindAttribLocation(program, 0, "corner");
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS) && !gl.isContextLost()) {
      throw new Error(`Falha ao preparar o volume: ${gl.getProgramInfoLog(program)}`);
    }
    gl.useProgram(program);
    this.at = (name) => gl.getUniformLocation(program, name);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    gl.bindTexture(gl.TEXTURE_3D, gl.createTexture());
    for (const filter of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) {
      gl.texParameteri(gl.TEXTURE_3D, filter, gl.NEAREST);
    }
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    gl.texStorage3D(gl.TEXTURE_3D, 1, gl.R8UI, ...this.size);
    gl.uniform3fv(this.at("palette"), this.colors);
    gl.uniform3f(this.at("size"), ...this.size);
  }

  listen() {
    const { canvas } = this;
    let last = null;
    canvas.addEventListener("pointerdown", (event) => {
      last = event;
      canvas.setPointerCapture(event.pointerId);
    });
    canvas.addEventListener("pointermove", (event) => {
      if (last) this.rotate((event.clientX - last.clientX) * 0.01, (event.clientY - last.clientY) * 0.01);
      if (last) last = event;
    });
    for (const name of ["pointerup", "pointercancel"]) canvas.addEventListener(name, () => { last = null; });
    canvas.addEventListener("keydown", (event) => {
      const turn = { ArrowLeft: [-0.1, 0], ArrowRight: [0.1, 0], ArrowUp: [0, -0.1], ArrowDown: [0, 0.1] }[event.key];
      if (!turn) return;
      this.rotate(...turn);
      event.preventDefault();
    });
  }

  rotate(yaw, pitch) {
    this.yaw -= yaw;
    this.pitch = Math.min(1.5, Math.max(-1.5, this.pitch + pitch));
    this.refresh();
  }

  draw(cells) {
    this.cells = cells;
    const gl = this.gl;
    gl.texSubImage3D(gl.TEXTURE_3D, 0, 0, 0, 0, ...this.size, gl.RED_INTEGER, gl.UNSIGNED_BYTE, cells);
    this.refresh();
  }

  // Junta pedidos seguidos em um desenho só por quadro de tela.
  refresh() {
    this.scheduled ??= requestAnimationFrame(() => { this.scheduled = null; this.paint(); });
  }

  paint() {
    const { gl, canvas, size } = this;
    const side = Math.round(Math.min(900, canvas.clientWidth * devicePixelRatio));
    if (!side) return;
    if (canvas.width !== side) canvas.width = canvas.height = side;
    gl.viewport(0, 0, side, side);
    const [cy, sy, cp, sp] = [Math.cos(this.yaw), Math.sin(this.yaw), Math.cos(this.pitch), Math.sin(this.pitch)];
    const forward = [-sy * cp, -sp, -cy * cp];
    const right = [cy, 0, -sy];
    const up = [-sy * sp, cp, -cy * sp];
    const center = [size[0] / 2, size[1] / 2, (size[2] * this.cut) / 2];  // meio da parte visível
    const distance = 2.6 * size[0];
    const zoom = 0.36;  // tangente de metade do ângulo de visão
    gl.uniform3fv(this.at("eye"), center.map((c, i) => c - forward[i] * distance));
    gl.uniform3fv(this.at("forward"), forward);
    gl.uniform3fv(this.at("right"), right.map((v) => v * zoom));
    gl.uniform3fv(this.at("up"), up.map((v) => v * zoom));
    gl.uniform1iv(this.at("shown"), this.shown.map(Number));
    gl.uniform1f(this.at("cut"), this.cut);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
}
