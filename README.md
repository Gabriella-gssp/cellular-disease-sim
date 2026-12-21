# Simulador de doenças com autômatos celulares paralelos

Simulador **intra-hospedeiro**: modela como uma doença se espalha entre as células de um tecido, dentro do corpo, e não entre pessoas. O tecido é uma grade 2D ou 3D em que cada célula muda de estado conforme suas vizinhas. Cada doença é um conjunto de regras que se encaixa em um motor paralelo comum.

**[Ver a página com as animações](https://gabriella-gssp.github.io/cellular-disease-sim/)**

> **Aviso:** os modelos são qualitativos e simplificados, com fins de estudo. Não têm uso clínico e não servem para diagnóstico, prognóstico ou decisão de tratamento.

## Estado atual

| Etapa | Conteúdo | Situação |
|---|---|---|
| 0 | Estrutura, build e testes | concluída |
| 1 | Motor sequencial e HIV em 2D | concluída |
| 2 | Paralelismo 2D com MPI | concluída |
| 3 | Extensão para 3D | concluída |
| 4 | Benchmarks de strong e weak scaling | concluída |
| 5 | Página estática com animações e gráficos | concluída |
| 6 | Novas doenças: tumor com difusão de oxigênio e infecção viral aguda | a fazer |

## Ponto de partida

Este é um projeto próprio, de portfólio. A ideia nasceu de um trabalho anterior, o **Game of Life paralelo**, feito durante a graduação:

<https://github.com/Gabriella-gssp/game-of-life-paralelo>

Aquele trabalho, em Python com NumPy, dividia a grade em faixas horizontais com *ghost rows*, usando threads e processos. O melhor speedup foi de 1,51x, limitado pelo GIL e pelo custo de enviar as faixas entre processos a cada geração. Daqui em diante:

| Game of Life | Este projeto |
|---|---|
| Regra única, fixa no código | Regras plugáveis por doença |
| 2D | 2D e 3D |
| Faixas horizontais | Blocos em 2D e 3D |
| `threading` e `multiprocessing` | C++20 e MPI |
| Regras determinísticas | Regras probabilísticas, reprodutíveis com qualquer número de processos |

## Compilar e rodar

Requisitos: g++ 13 ou outro compilador com C++20, CMake 3.24+ e, para a versão paralela, MPI (testado com OpenMPI 4.1). Sem MPI, só a versão sequencial é compilada. A primeira configuração precisa de internet para baixar as bibliotecas de teste e de JSON.

```bash
sudo apt install g++ cmake openmpi-bin libopenmpi-dev

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Rodar uma simulação:

```bash
./build/cellsim configs/hiv_2d.json                      # sequencial
mpirun -np 8 ./build/cellsim_mpi configs/hiv_2d.json     # 8 processos, mesmo resultado
mpirun -np 8 ./build/cellsim_mpi configs/hiv_3d_figura.json   # 300×300×300
```

A saída vai para `results/hiv_2d/`: `series.csv` (células por estado a cada passo), `meta.json` (parâmetros e formato) e um arquivo `.bin` para cada vista da grade definida na configuração. Em 3D, as vistas são uma fatia em resolução cheia e um volume reduzido. Opções: `--seed N`, `--out PASTA`, `--no-frames`, `--quiet` e, na versão paralela, `--process-grid 2x4x1` para escolher a divisão da grade.

Gráficos, em Python:

```bash
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt

python tools/plot_series.py results/hiv_2d
python tools/plot_frames.py results/hiv_2d --steps 5 18 25 200 --crop 500 430 200 200
python tools/plot_frames.py results/hiv_3d_figura --view slice --steps 5 52 80 120
```

Repetir as validações do HIV, com tempos medidos em 8 núcleos antes da otimização da etapa 4:

```bash
# 2D: 200 simulações, cerca de 3 minutos
python tools/ensemble.py configs/hiv_2d_900.json --samples 200
python tools/validate_hiv.py results/hiv_2d_900_ensemble --lattice square

# 3D: 40 simulações, cerca de 16 minutos
python tools/ensemble.py configs/hiv_3d_figura.json --samples 40
python tools/validate_hiv.py results/hiv_3d_figura_ensemble --lattice cubic
```

## Como funciona

| Pasta | Conteúdo |
|---|---|
| `src/core/` | motor genérico: grade, vizinhança, bordas, números aleatórios e saída |
| `src/diseases/` | regras de cada doença |
| `src/app/` | programa de linha de comando |
| `configs/` | parâmetros das simulações |
| `tests/` | testes automáticos |
| `tools/` | gráficos, ensembles e validação em Python |
| `bench/` | medição de desempenho e resultados em CSV |
| `web/` | página estática e seus dados reduzidos |

A cada passo, o motor conta as vizinhas de cada célula e pergunta à doença qual é o próximo estado. A doença não conhece a dimensão da grade nem a divisão entre processos. Os sorteios dependem apenas da seed, da célula e do passo, de modo que o resultado não muda com a ordem de cálculo.

### Versão paralela

A grade é dividida em blocos, um por processo. Cada bloco tem uma moldura de células fantasma com cópias das bordas vizinhas, atualizada a cada passo por mensagens MPI. A grade inteira nunca circula entre os processos.

O programa testa as formas possíveis de dividir a grade e escolhe a que troca menos células. Em uma grade quadrada, 4 processos viram 4 faixas e 8 viram blocos 2×4.

**O resultado é idêntico, byte a byte, ao da versão sequencial.** Os testes verificam isso em 2D e 3D, a cada passo, com 1, 2, 3, 4, 6 e 8 processos, inclusive em grades que não se dividem exatamente.

### Testes

Os testes comparam o motor com uma implementação ingênua e independente, em 2D e 3D, e conferem o gerador aleatório com os vetores oficiais do Philox.

## Modelos

### HIV

Cada célula está **saudável**, **infectada-A1** (transmite livremente), **infectada-A2** (já reconhecida pelo sistema imune) ou **morta**. Um passo equivale a uma semana, e as bordas são periódicas.

1. Saudável vira A1 se tiver ao menos uma vizinha A1 ou ao menos `R` vizinhas A2.
2. A1 vira A2 depois de `τ` passos.
3. A2 morre no passo seguinte.
4. Morta é reposta com probabilidade `p_repl`. A célula nova é A1 com probabilidade `p_infec`; caso contrário, saudável.

| Parâmetro | 2D | 3D, figura (padrão) | 3D, texto |
|---|---|---|---|
| Vizinhança | Moore, 8 | Moore, 26 | Moore, 26 |
| `R` | 4 | 13 | 13 |
| `τ` | 4 | 4 | 4 |
| `p_repl` | 0,99 | 0,99 | 0,99 |
| `p_HIV` (fração inicial de A1) | 0,05 | 0,005 | 0,05 |
| `p_infec` | 1e-5 | 1e-6 | 1e-5 |

Há duas configurações 3D porque o texto e as figuras do artigo de 2008 não coincidem. Os valores da coluna "figura" foram **inferidos por este projeto**, não declarados pelos autores, e reproduzem os resultados publicados. A análise está em [docs/decisoes.md](docs/decisoes.md).

#### Resultado em 2D

![Curvas do modelo sobre os pontos do artigo](docs/img/hiv_2d_validacao.png)

As três fases aparecem: infecção aguda com pico na semana 4, latência de anos e queda das células saudáveis abaixo de 30%, limiar associado à AIDS. A curva média cruza esse limiar na semana 370, cerca de 7 anos, como no artigo. A maior diferença para os pontos publicados é de 0,014.

![Grade nas semanas 5, 18, 25 e 200](docs/img/hiv_2d_quadros.png)

A latência longa vem de estruturas espaciais raras. Uma onda simples passa e some; uma "fonte" emite anéis sem parar, até tomar o tecido.

#### Resultado em 3D

![Curvas do modelo 3D sobre os pontos do artigo](docs/img/hiv_3d_validacao.png)

As três fases se mantêm, com as diferenças que o artigo de 2008 descreve: o pico vem uma semana depois do 2D e a latência cai de cerca de 7 para 2 anos, já que cada célula tem 26 vizinhas em vez de 8.

| | Configuração "figura" | Artigo de 2008 | Configuração "texto" |
|---|---|---|---|
| Pico de infectadas | semana 5 | semana 5 | semanas 3 e 4 |
| Saudáveis abaixo de 30% | 108 ± 12 semanas | 107,5 ± 11,8 semanas (Fig. 6) | 67 ± 3 semanas |
| Maior diferença para os pontos da Fig. 2 | 0,025 | | 0,62 |
| Simulações | 40 | 50 (Fig. 6) | 24 |

![Fatia da grade 3D nas semanas 5, 52, 80 e 120](docs/img/hiv_3d_fatias.png)

A imagem é uma fatia no meio do volume. As ondas são cascas de cubos, que no corte aparecem como quadrados.

A rede triangular, também estudada no artigo, está em `configs/hiv_2d_triangular.json` e reproduz a curva publicada com diferença máxima de 0,016.

**Referências**

- R. M. Zorzenon dos Santos e S. Coutinho, "Dynamics of HIV Infection: A Cellular Automata Approach", *Physical Review Letters* 87, 168102 (2001). [doi:10.1103/PhysRevLett.87.168102](https://doi.org/10.1103/PhysRevLett.87.168102). O texto consultado foi o preprint de 2000, "On the Dynamics of the Evolution of HIV Infection", [arXiv:cond-mat/0008081](https://arxiv.org/abs/cond-mat/0008081).
- P. H. Figueirêdo, S. Coutinho e R. M. Zorzenon dos Santos, "Robustness of a Cellular Automata Model for the HIV Infection" (2008). [arXiv:0807.2411](https://arxiv.org/abs/0807.2411).

Os PDFs não são distribuídos aqui por direitos autorais. Para consultá-los, baixe-os pelos links e salve em `docs/referencias/`.

## Desempenho

Com 8 processos, a simulação fica **3,8 vezes mais rápida em 2D e 4,1 vezes em 3D** que a versão sequencial, feita sem MPI. As medidas são de um notebook com Intel i7-11800H (8 núcleos), sob WSL2.

![Speedup e eficiência em 2D e 3D](docs/img/desempenho.png)

Pontos: mediana de 7 rodadas. Faixas: menor e maior valor. No strong scaling, a grade é fixa, com 16,8 milhões de células (4096² e 256³). No weak scaling, são 2,1 milhões de células por processo.

| Processos | Speedup 2D | Speedup 3D | Teto 2D | Teto 3D | Espera 2D | Espera 3D | Bordas 2D | Bordas 3D |
|---|---|---|---|---|---|---|---|---|
| 1 | 1,0x | 1,0x | 1,0x | 1,0x | 0% | 0% | 0,2% | 0,9% |
| 2 | 1,7x | 1,7x | 1,7x | 1,7x | 1% | 1% | 0,2% | 0,9% |
| 4 | 2,6x | 2,6x | 3,0x | 3,1x | 14% | 12% | 0,2% | 0,9% |
| 8 | 3,8x | 4,1x | 5,0x | 4,9x | 21% | 17% | 0,3% | 1,0% |
| 16 | 5,4x | 5,8x | 6,5x | 6,4x | 19% | 17% | 2,8% | 3,0% |

- **Teto:** ganho de várias cópias independentes do programa sequencial, sem comunicação. É o máximo que se pode esperar desta máquina. Com 8 processos, a versão paralela alcança 76% dele em 2D e 83% em 3D.
- **Espera:** parte do tempo em que os processos aguardam uns aos outros na soma das contagens, a cada passo. É a maior perda da versão paralela.
- **Bordas:** parte do tempo gasta na troca de bordas. É pequena mesmo em 3D, onde as bordas são maiores.
- **2D e 3D:** os dois escalam de forma parecida. Em valores absolutos, o 3D é mais lento: 103 milhões de células por segundo no sequencial, contra 241 milhões em 2D, porque cada célula tem 26 vizinhas em vez de 8.

O teto de cerca de 5x não vem da memória: um laço que cabe no cache de cada núcleo para no mesmo ponto. As causas possíveis são a queda de frequência do processador sob carga e a distribuição dos processos pelo Windows, que não dá para separar de dentro do WSL2. Os detalhes estão em [docs/decisoes.md](docs/decisoes.md), entradas 25 a 28.

Repetir as medições, cerca de 35 minutos com a máquina livre e na tomada:

```bash
python bench/run_benchmarks.py --rounds 7
python bench/plot_benchmarks.py
```

## Página

A pasta `web/` traz uma página com a animação do tecido em 2D, a fatia e o volume em 3D, a comparação com o artigo e o desempenho. É HTML, CSS e JavaScript sem bibliotecas nem etapa de build. Para abrir localmente:

```bash
python3 -m http.server 8000 -d web    # http://localhost:8000
```

É preciso um navegador com `DecompressionStream`; o volume também usa WebGL2. Os dados ocupam 9 MB e já estão em `web/data/`. Para gerá-los de novo, depois das validações do HIV descritas acima:

```bash
./build/cellsim configs/web_hiv_2d.json
mpirun -np 8 ./build/cellsim_mpi configs/web_hiv_3d.json
python tools/export_web.py
```

O workflow `.github/workflows/pages.yml` publica a pasta no GitHub Pages a cada mudança enviada à `main`.

## Adicionar uma doença

Uma doença nova exige um arquivo de regras, um de configuração e duas linhas de registro, sem mexer no motor. O passo a passo está em [docs/adicionar-doenca.md](docs/adicionar-doenca.md).

## Limitações

- Os modelos reproduzem comportamento qualitativo, não pacientes reais.
- O desempenho foi medido em um só notebook; não há testes em vários computadores.
- A versão final do artigo de 2001 não foi conferida; as regras vêm do preprint e coincidem com as do artigo de 2008.

## Documentação

- [docs/adicionar-doenca.md](docs/adicionar-doenca.md): como adicionar uma doença.
- [docs/decisoes.md](docs/decisoes.md): decisões, alternativas e o que não funcionou.

## Licença

[MIT](LICENSE).
