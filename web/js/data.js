// Leitura dos dados gerados por tools/export_web.py.

export async function loadJson(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
  return response.json();
}

async function loadChunk(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
  const stream = response.body.pipeThrough(new DecompressionStream("gzip"));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

// Quadros de uma vista. Ficam na memória com 2 bits por célula, e só o quadro pedido é expandido.
export class Frames {
  constructor(folder, view) {
    this.folder = folder;
    this.view = view;
    this.steps = view.steps;
    this.cells = view.size.reduce((a, b) => a * b, 1);
    this.chunks = new Array(view.chunks.length).fill(null);
    this.pending = new Map();
  }

  chunkOf(frame) {
    return Math.floor(frame / this.view.frames_per_chunk);
  }

  isReady(frame) {
    return this.chunks[this.chunkOf(frame)] !== null;
  }

  request(chunk) {
    if (!this.pending.has(chunk)) {
      const promise = loadChunk(`${this.folder}/${this.view.chunks[chunk]}`)
        .then((bytes) => { this.chunks[chunk] = bytes; })
        .catch((error) => {
          this.pending.delete(chunk);  // permite tentar de novo
          throw error;
        });
      this.pending.set(chunk, promise);
    }
    return this.pending.get(chunk);
  }

  // Garante o quadro pedido e adianta o bloco seguinte, para a animação não parar.
  async ensure(frame) {
    const chunk = this.chunkOf(frame);
    await this.request(chunk);
    if (chunk + 1 < this.chunks.length) this.request(chunk + 1).catch(() => {});
  }

  // Um byte por célula, com o índice do grupo (0 a 3).
  unpack(frame) {
    const packed = this.chunks[this.chunkOf(frame)];
    const start = ((frame % this.view.frames_per_chunk) * this.cells) / 4;
    const cells = new Uint8Array(this.cells);
    for (let i = 0, byte = start; i < this.cells; byte++) {
      const four = packed[byte];
      cells[i++] = four & 3;
      cells[i++] = (four >> 2) & 3;
      cells[i++] = (four >> 4) & 3;
      cells[i++] = four >> 6;
    }
    return cells;
  }
}
