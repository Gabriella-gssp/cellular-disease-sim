# Simulador de doenças com autômatos celulares paralelos

Simulador **intra-hospedeiro**: modela como uma doença se espalha entre as células de um tecido, dentro do corpo, e não entre pessoas. O tecido é uma grade 2D ou 3D em que cada célula muda de estado conforme suas vizinhas. Cada doença é um conjunto de regras que se encaixa em um motor paralelo comum.

> **Aviso:** os modelos são qualitativos e simplificados, com fins de estudo. Não têm uso clínico e não servem para diagnóstico, prognóstico ou decisão de tratamento.

## Estado atual

| Etapa | Conteúdo | Situação |
|---|---|---|
| 0 | Estrutura, build e testes | concluída |
| 1 | Motor sequencial e HIV em 2D | a fazer |
| 2 | Paralelismo 2D com MPI | a fazer |
| 3 | Extensão para 3D | a fazer |
| 4 | Benchmarks de strong e weak scaling | a fazer |
| 5 | Página estática com animações e gráficos | a fazer |
| 6 | Novas doenças: tumor com difusão de oxigênio e infecção viral aguda | a fazer |

## Ponto de partida

Este é um projeto próprio, de portfólio. A ideia nasceu de um trabalho anterior, o **Game of Life paralelo**, feito durante a graduação:

- GitHub: <https://github.com/Gabriella-gssp/game-of-life-paralelo>
- Cópia local usada como referência: `~/ProgParalelaDistribuida`

Aquele trabalho, em Python com NumPy, dividia a grade em faixas horizontais com *ghost rows*, usando threads e processos. O melhor speedup foi de 1,51x, limitado pelo GIL e pelo custo de enviar as faixas entre processos a cada geração. Daqui em diante:

| Game of Life | Este projeto |
|---|---|
| Regra única, fixa no código | Regras plugáveis por doença |
| 2D | 2D e 3D |
| Faixas horizontais | Blocos em 2D e 3D |
| `threading` e `multiprocessing` | C++20 e MPI |
| Regras determinísticas | Regras probabilísticas, reprodutíveis com qualquer número de processos |

## Compilar e testar

Requisitos: g++ 13 ou outro compilador com C++20, CMake 3.24+ e, a partir da etapa 2, OpenMPI. A primeira configuração precisa de internet para baixar as bibliotecas de teste e de JSON.

```bash
sudo apt install g++ cmake openmpi-bin libopenmpi-dev

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Ainda não há simulação para executar; ela chega na etapa 1.

## Modelos

### HIV (em implementação)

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

Há duas configurações 3D porque o texto e as figuras do artigo de 2008 não coincidem. Os valores da coluna "figura" foram **inferidos por este projeto**, não declarados pelos autores. A análise está em [docs/decisoes.md](docs/decisoes.md).

**Referências**

- R. M. Zorzenon dos Santos e S. Coutinho, "Dynamics of HIV Infection: A Cellular Automata Approach", *Physical Review Letters* 87, 168102 (2001). [doi:10.1103/PhysRevLett.87.168102](https://doi.org/10.1103/PhysRevLett.87.168102). O texto consultado foi o preprint de 2000, "On the Dynamics of the Evolution of HIV Infection", [arXiv:cond-mat/0008081](https://arxiv.org/abs/cond-mat/0008081).
- P. H. Figueirêdo, S. Coutinho e R. M. Zorzenon dos Santos, "Robustness of a Cellular Automata Model for the HIV Infection" (2008). [arXiv:0807.2411](https://arxiv.org/abs/0807.2411).

Os PDFs não são distribuídos aqui por direitos autorais. Para consultá-los, baixe-os pelos links e salve em `docs/referencias/`.

## Desempenho

Medições previstas para a etapa 4: strong e weak scaling, comparando 2D e 3D.

## Adicionar uma doença

O guia passo a passo será escrito na etapa 1, junto com as primeiras regras. A meta é que uma doença nova exija um arquivo de regras, um de configuração e uma linha de registro, sem mexer no motor.

## Limitações

- Os modelos reproduzem comportamento qualitativo, não pacientes reais.
- A versão final do artigo de 2001 não foi conferida; as regras vêm do preprint e coincidem com as do artigo de 2008.

## Documentação

- [docs/decisoes.md](docs/decisoes.md): decisões, alternativas e o que não funcionou.
