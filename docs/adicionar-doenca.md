# Como adicionar uma doença

Uma doença nova exige um arquivo de regras, um de configuração e duas linhas no registro. O motor, em `src/core/`, não muda.

O exemplo abaixo é **fictício** e serve só para mostrar a mecânica. Em uma doença de verdade, cada regra e cada parâmetro devem vir de uma referência citada no cabeçalho do arquivo e no README.

## 1. Defina os estados e o que precisa ser contado

Responda antes de escrever código:

- **Estados:** por quais situações uma célula passa? Cada estado é um número de 0 a 255. Se o tempo em um estado importa, use um número por idade, como o HIV faz com A1.
- **Canais:** que tipos de vizinha influenciam a regra? Cada tipo é um canal. São no máximo 4.
- **Grupos:** como os estados devem aparecer nos gráficos?

No exemplo, a célula está saudável (0), infectada (1) ou recuperada (2), e só as vizinhas infectadas importam.

## 2. Escreva as regras

Crie `src/diseases/exemplo.hpp`:

```cpp
// Doença fictícia, usada apenas no guia.
#pragma once

#include <array>

#include "core/disease.hpp"
#include "core/params.hpp"

namespace cellsim {

struct Exemplo {
  double p_inicial;      // fração inicial de infectadas
  double p_contagio;     // chance de contágio por passo, se houver vizinha infectada
  double p_recuperacao;  // chance de recuperação por passo

  static constexpr int channels = 1;  // 0: vizinhas infectadas
  static constexpr std::array<Group, 3> groups{{
      {"healthy", "Saudável", "#257de0", "healthy"},
      {"infected", "Infectada", "#e8601c", "infected"},
      {"recovered", "Recuperada", "#3d4450", "recovered"},
  }};

  static Exemplo from_json(const nlohmann::json& params) {
    ParamReader p(params, "params");
    Exemplo d{};
    d.p_inicial = p.probability("p_inicial");
    d.p_contagio = p.probability("p_contagio");
    d.p_recuperacao = p.probability("p_recuperacao");
    p.finish();  // recusa nomes desconhecidos no JSON
    return d;
  }

  // Estado no passo 0.
  State init(CellRng& rng) const { return rng.chance(p_inicial) ? 1 : 0; }

  // Canal em que uma célula neste estado é contada pelas vizinhas, ou -1.
  int channel(State s) const { return s == 1 ? 0 : -1; }

  // Estado no passo seguinte. Recebe o estado atual e as contagens de vizinhas.
  State next(State s, const Counts<channels>& neighbors, CellRng& rng) const {
    if (s == 0 && neighbors[0] > 0 && rng.chance(p_contagio)) return 1;
    if (s == 1 && rng.chance(p_recuperacao)) return 2;
    return s;
  }

  // Posição do estado na lista "groups".
  int group(State s) const { return s; }
};

// Verifica o contrato aqui, onde o erro é fácil de entender, e não dentro do registro.
static_assert(Disease<Exemplo>);

}  // namespace cellsim
```

Três cuidados:

- **Sorteie só com o `rng` recebido.** Usar `rand()` ou `<random>` quebra a garantia de resultado igual com qualquer número de processos.
- **Não guarde dados que mudam durante a simulação.** As funções são `const`: a regra depende apenas do que recebe.
- **`group` é chamada para os 256 valores possíveis**, inclusive os que a doença não usa. O resultado só importa para estados que existem.

## 3. Registre a doença

Em `src/diseases/registry.cpp`, inclua o arquivo e acrescente uma linha à tabela:

```cpp
#include "diseases/exemplo.hpp"
```
```cpp
      {"exemplo", &run_disease<Exemplo>},
```

## 4. Crie a configuração

`configs/exemplo.json`:

```json
{
  "name": "exemplo",
  "disease": "exemplo",
  "params": { "p_inicial": 0.001, "p_contagio": 0.3, "p_recuperacao": 0.1 },
  "grid": { "size": [300, 300], "neighborhood": "moore" },
  "steps": 200,
  "step_unit": "passo",
  "seed": 1,
  "views": [{ "name": "grid", "schedule": [{ "from": 0, "to": 200, "every": 2 }] }]
}
```

| Campo | Significado |
|---|---|
| `grid.size` | `[x, y]` para 2D ou `[x, y, z]` para 3D |
| `grid.neighborhood` | `moore` (inclui diagonais), `von_neumann` (só lados ou faces) ou `triangular` (6 vizinhas, só em 2D) |
| `views` | regiões da grade salvas em imagem, cada uma em um arquivo `<name>.bin`; opcional |
| `views[].schedule` | trechos em que se salvam quadros; `every` é o intervalo em passos |
| `views[].origin`, `views[].size` | recorte salvo; o padrão é a grade toda. Em 3D, `size` com `z = 1` é uma fatia |
| `views[].reduce` | resume blocos de N células por lado no estado mais comum; útil para volumes 3D |

## 5. Compile e rode

```bash
cmake --build build -j
./build/cellsim configs/exemplo.json
python tools/plot_series.py results/exemplo
python tools/plot_frames.py results/exemplo --steps 0 20 50 100
```

Se faltar alguma função, o `static_assert` falha e o compilador indica o requisito que não foi atendido, por exemplo `the required expression 'd.channel(s)' is invalid`.

## 6. Teste e documente

- Teste cada regra isolada, como em `tests/test_hiv.cpp`, e inclua o arquivo em `tests/CMakeLists.txt`.
- Acrescente um caso em "motor concorda com o oráculo", em `tests/test_engine.cpp`.
- Compare o resultado com a referência e registre interpretações em `docs/decisoes.md`.
- Inclua regras, parâmetros, referência e limitações no README.

## Limites atuais

- No máximo 4 canais e vizinhança de raio 1.
- Ainda não há campos contínuos, como oxigênio ou medicamento. Eles chegam com o modelo de tumor.
