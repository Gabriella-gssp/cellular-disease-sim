# Registro de decisões

Cada entrada traz data, contexto, alternativas, decisão e motivo. Entradas novas vão no fim. Uma decisão revista ganha uma entrada nova que aponta para a antiga.

## 1. Núcleo em C++20 com MPI
**Data:** 2026-12-14

**Contexto:** no Game of Life em Python, o melhor speedup foi 1,51x com threads, e os processos ficaram sempre abaixo de 1x. O relatório atribui isso ao GIL e ao envio de cerca de 4 MB por geração entre processos.

**Alternativas:**
- Python com Numba e mpi4py: mais próximo do projeto anterior, mas com regras plugáveis limitadas pelo Numba.
- C++ com MPI e OpenMP: permite comparação híbrida, com mais combinações para testar.
- CUDA: fora do escopo por enquanto.

**Decisão:** C++20 com MPI no núcleo. Python só para gráficos e preparo dos dados da página.

**Por quê:** cada processo mantém seu bloco e troca só as bordas, e as regras são embutidas no laço pelo compilador. As partes menos óbvias do C++ serão explicadas no próprio código.

## 2. Doença como parâmetro de template
**Data:** 2026-12-14

**Contexto:** uma doença nova não pode exigir mudanças no núcleo, mas a regra roda bilhões de vezes.

**Alternativas:**
- Função virtual: mais simples de ler, porém com uma chamada indireta por célula que impede o compilador de embutir a regra.
- Regras só em arquivo de configuração: exigiria um interpretador de regras, lento e limitado.

**Decisão:** cada doença é um `struct` passado como template ao motor, verificado por um `concept`. Os parâmetros numéricos vêm de um JSON.

**Por quê:** mantém o núcleo independente sem custo por célula.

## 3. Um único núcleo para 2D e 3D
**Data:** 2026-12-14

**Contexto:** 3D é objetivo principal, e a ordem de trabalho começa em 2D.

**Alternativas:** dois núcleos separados, com código duplicado; dimensão como parâmetro de template, com mais complexidade.

**Decisão:** a grade é sempre (nz, ny, nx), e 2D é o caso nz=1 sem ghost em z. A vizinhança é uma lista de deslocamentos escolhida na configuração.

**Por quê:** há um só caminho de código para testar. Se a medição mostrar perda em 2D, a decisão será revista.

## 4. Números aleatórios por contador (Philox)
**Data:** 2026-12-14

**Contexto:** a mesma seed deve dar o mesmo resultado com qualquer número de processos.

**Alternativas:** um gerador com seed diferente por processo, em que o resultado muda com a divisão da grade; um gerador central, que serializa a simulação.

**Decisão:** Philox4x32-10. Cada número é função de (seed, índice global da célula, passo, número do sorteio).

**Por quê:** não há estado para dividir entre processos, então o resultado não depende de quem calcula a célula. Também ficam de fora as distribuições da biblioteca padrão, que variam entre implementações, e `-ffast-math`.

## 5. Troca de bordas um eixo por vez
**Data:** 2026-12-14

**Contexto:** a vizinhança de Moore precisa também de arestas e cantos, o que em 3D envolve 26 blocos vizinhos.

**Alternativas:** 26 mensagens diretas por passo.

**Decisão:** trocar em x, depois em y, depois em z, incluindo os ghosts já recebidos. São 6 mensagens em 3D.

**Por quê:** os cantos chegam em etapas, com menos mensagens e menos código. O custo é que os eixos não podem ser trocados ao mesmo tempo.

## 6. Fontes do modelo de HIV
**Data:** 2026-12-14

**Contexto:** o PDF tratado como o artigo da PRL de 2001 é o preprint arXiv cond-mat/0008081, de agosto de 2000, com outro título.

**Decisão:** usar as regras do preprint, conferidas com a descrição do artigo de 2008, e citar o preprint e a versão publicada. O README informa que a versão da PRL não foi conferida.

**Leituras fixadas:**
- A1 dura exatamente τ passos. Isso segue do período τ+3 e da largura de onda τ+1 citados no artigo.
- A reposição e a infecção da célula nova (regras 4a e 4b) ocorrem no mesmo passo, como explicita o artigo de 2008.
- `p_HIV = 0,05` é o valor das simulações, embora o texto o justifique com "1 em 10² a 10³" células, que seria menor.
- A Fig. 2 do preprint está deslocada em uma semana em relação à Fig. 1 de 2008. A comparação usa a de 2008.
- A legenda da Fig. 5 de 2008 parece trocar os símbolos das redes cúbica e triangular, já que o texto descreve o comportamento oposto.

## 7. Parâmetros do HIV em 3D: texto e figura divergem
**Data:** 2026-12-14

**Contexto:** o artigo de 2008 diz que o 3D usa os parâmetros do 2D, exceto L e R. Isso daria `p_HIV = 0,05` e `p_infec = 1e-5`, mas as figuras mostram outra coisa.

**Evidências:**
- *`p_HIV`:* enquanto só há contágio por A1, uma célula segue saudável se não houver infectada inicial a até t células de distância. A fração saudável é (1 − p_HIV)^((2t+1)³). Com 0,005, ela vale 0,873, 0,534 e 0,179 nas semanas 1 a 3, como os pontos da Fig. 2. Com 0,05, valeria 0,250 já na semana 1.
- *`p_infec`:* a Fig. 5 mostra latência de cerca de 60 semanas em 1e-5 e 107 em 1e-6. A Fig. 6, com τ=4 e R=13, mostra cerca de 107.
- *Simulação exploratória (L=200, 4 amostras por caso):*

| `p_HIV` | `p_infec` | Pico (semana) | Saudáveis abaixo de 30% (semana) |
|---|---|---|---|
| 0,05 (texto) | 1e-5 (texto) | 3 | 64 ± 4 |
| 0,005 | 1e-5 | 5 | 57 ± 1 |
| 0,05 | 1e-6 | 3 | 124 ± 22 |
| **0,005** | **1e-6** | **5** | **106 ± 23** |

O artigo relata pico uma semana depois do 2D (semana 4) e latência de cerca de 2 anos, o que só a última linha atende.

**Alternativas:** usar só os valores do texto; usar as duas configurações com o texto como padrão.

**Decisão:** manter as duas, com a da figura como padrão.

**Por quê:** a da figura permite validar contra um resultado publicado. Os valores são uma inferência deste projeto, e o README diz isso.

## 8. Como medir a latência clínica
**Data:** 2026-12-14

**Contexto:** o artigo de 2008 define a latência como o tempo até as saudáveis caírem a cerca de 30% "após a infecção primária", sem dizer onde a contagem começa.

**Decisão:** registrar a semana do cruzamento contada desde t=0 e a latência contada desde o fim da infecção primária, fixado em 2(τ+1) pelo preprint. A comparação com as figuras usa a contagem desde t=0.

**Cuidado:** uma amostra pode nunca cruzar 30%. Na simulação exploratória 2D isso ocorreu em 1 de 104 com L=700. Esses casos são contados à parte e não entram na média.

## 9. Simulação exploratória antes de escrever o motor
**Data:** 2026-12-14

**Contexto:** era preciso saber se as regras extraídas reproduzem as três fases antes de construir a arquitetura sobre elas.

**O que foi feito:** um protótipo descartável em JavaScript, com gerador aleatório sem seed. Serve como indício, não como resultado do projeto; os números serão refeitos com o motor definitivo.

**Resultado em 2D (L=900, 30 amostras):** fração média de saudáveis de 0,97, 0,91, 0,83, 0,72, 0,58, 0,43 e 0,31 nos anos 1 a 7, próxima da Fig. 1 de 2008. Pico de infectadas de 0,98 na semana 4 (L=700). Regime final perto de 1/7 de saudáveis.

**O que não funcionou:** avaliar a latência com 12 amostras deu 318 ± 71 semanas, abaixo dos cerca de 7 anos do artigo. Com 30 amostras em L=900, foram 355 ± 72. A dispersão é grande, e a validação exige ao menos 100 amostras.

## 10. Dependências e ambiente
**Data:** 2026-12-14

**Contexto:** a máquina tinha g++ 13, mas não CMake nem MPI.

**Alternativas:** copiar as bibliotecas de terceiros para o repositório; usar os pacotes do sistema, cuja versão varia.

**Decisão:** nlohmann/json 3.11.3 e doctest 2.4.12 baixados pelo CMake, presos por hash. MPI vem do sistema.

**Observação:** na etapa 0, o CMake foi instalado com pip no `.venv` local para testar o build sem permissão de administrador. O caminho recomendado no README é o `apt`.

## 11. Contagem de vizinhas em uma passagem por linha
**Data:** 2026-12-14

**Contexto:** a regra do HIV precisa de duas contagens, A1 e A2, e outras doenças podem precisar de mais.

**Alternativas:** uma grade auxiliar por canal, com mais memória; contar dentro da regra, o que faria cada doença conhecer a vizinhança.

**Decisão:** somar linha a linha, com até 4 canais empacotados em um inteiro de 32 bits. A doença recebe só os totais.

**Por quê:** é simples e mantém a doença independente da dimensão. Rende cerca de 117 milhões de células por segundo em 2D com um núcleo. Otimizações ficam para a etapa 4, com medições.

## 12. Configuração recusa nomes desconhecidos
**Data:** 2026-12-14

**Contexto:** um parâmetro digitado errado, se ignorado, mudaria o modelo sem aviso.

**Decisão:** qualquer nome não reconhecido no JSON é erro, assim como valores fora do intervalo válido.

## 13. Quatro grupos na saída, três curvas nos gráficos
**Data:** 2026-12-14

**Contexto:** os artigos somam A1 e A2 nas curvas, mas mostram as duas separadas nas imagens da grade.

**Decisão:** os arquivos guardam os quatro grupos, e cada grupo indica a curva a que pertence.

**Cores:** as do artigo (amarelo, verde, vermelho) se confundem para pessoas com daltonismo. Foram trocadas por azul, laranja, amarelo e cinza-escuro, conferidas com simulação de daltonismo.

## 14. Comparação com as coordenadas vetoriais do artigo
**Data:** 2026-12-14

**Contexto:** "as três fases aparecem" é um critério vago para validar.

**Alternativas:** comparar a olho com a figura.

**Decisão:** extrair a posição dos marcadores das Figs. 1 e 2 de 2008, que são vetoriais no PDF. Os valores estão em `tools/reference/figueiredo2008.csv`, com erro estimado de 0,003. A curva de mortas ficou de fora porque o centro do triângulo não coincide com o valor plotado.

**Efeito na entrada 7:** os pontos do 3D dão 0,996, 0,875, 0,535 e 0,180 de saudáveis nas semanas 0 a 3. Isso confirma `p_HIV = 0,005`, agora com leitura precisa.

## 15. Validação do HIV em 2D
**Data:** 2026-12-14

**Resultado:** 200 amostras por tamanho, com o código do commit `4189dca`.

| | L=700 | L=900 | Artigo de 2008 (L=900) |
|---|---|---|---|
| Pico de infectadas | 0,984 na semana 4 | 0,984 na semana 4 | 0,985 na semana 4 |
| Saudáveis na semana 10 | 0,983 | 0,983 | 0,984 |
| Curva média cruza 30% | semana 362 | semana 370 | cerca de 7 anos (364) |
| Início da AIDS por amostra | 343 ± 96 semanas | 357 ± 70 semanas | não informado |
| Fração final de saudáveis | 0,143 | 0,143 | 0,143 |
| Maior diferença para os pontos do artigo | 0,038 | 0,014 | |

**Leitura:** as três fases são reproduzidas. A comparação direta é a de L=900, o tamanho usado na figura. Com L=700, o declínio é um pouco mais rápido e varia mais entre amostras; não investigamos se é efeito do tamanho ou flutuação.

**Espaço:** os quadros mostram as duas estruturas descritas no preprint, a onda simples e a fonte que emite anéis.

## 16. Problemas encontrados na etapa 1
**Data:** 2026-12-14

- **Teste estatístico com tolerância arbitrária.** O teste da fração saudável inicial falhou com desvio de 0,0102 para um limite de 0,01. Antes de afrouxar o limite, medimos 60 seeds: a média concorda com a teoria (desvios abaixo de 2 erros-padrão). A tolerância passou a ser de 4 desvios-padrão medidos.
- **Busca do início da AIDS.** Na infecção primária as saudáveis também ficam abaixo de 30%. A busca só começa depois que elas se recuperam.
- **Amostras que nunca chegam à AIDS.** Na exploração inicial houve 1 caso em 104. Nas 400 simulações da validação não houve nenhum, mas o código continua preparado para isso.
- **Erro obscuro ao esquecer uma função da doença.** Só com o `concept` no motor, o compilador reclamava da tabela de registro, sem citar a função ausente. Um `static_assert(Disease<...>)` no fim de cada arquivo de regras resolveu. O problema apareceu ao testar o guia de novas doenças em uma cópia do projeto.

## 17. Divisão da grade por busca, em vez de `MPI_Dims_create`
**Data:** 2026-12-14

**Contexto:** o plano previa `MPI_Dims_create`, que divide o número de processos em fatores parecidos sem olhar o formato da grade. Uma grade de 8000×100 com 4 processos seria cortada em 2×2, com mais bordas do que o necessário.

**Decisão:** testar todas as fatorações e ficar com a que troca menos células por processo. No empate, evitar cortes em x e depois em y, porque as bordas em x ficam espalhadas na memória. A malha escolhida é passada a `MPI_Cart_create`.

**Por quê:** são poucas combinações, o cálculo é instantâneo e a regra pode ser testada sem MPI.

**Consequência inesperada:** com 4 processos em grade quadrada, o resultado são 4 faixas, e não blocos 2×2. O volume trocado é o mesmo (1400 células com L=700), com 2 mensagens em vez de 4. Os testes foram escritos esperando 2×2 e tiveram de ser corrigidos. Em 3D há empate semelhante com 8 processos em um cubo, entre 1×2×4 e 2×2×2. O custo considera só o volume; a etapa 4 mede se a escolha é boa na prática.

## 18. Sequencial e paralelo com o mesmo motor
**Data:** 2026-12-14

**Contexto:** a comparação entre versões só é justa se a única diferença for a comunicação.

**Alternativas:** duas implementações do laço; um programa só que sempre exige MPI.

**Decisão:** o motor recebe a comunicação como template (`SerialComm` ou `MpiComm`), e o mesmo código gera `cellsim` e `cellsim_mpi`. Eixos não divididos usam a cópia local nas duas versões.

**Por quê:** a versão sequencial compila sem MPI e serve de referência para os testes e de baseline para os benchmarks.

## 19. Quadros reunidos no processo principal
**Data:** 2026-12-14

**Contexto:** o plano citava MPI-IO para gravar o estado completo.

**Decisão:** por enquanto, cada processo envia sua parte do recorte ao processo principal, que grava o arquivo. O limite é de 2³¹ células por quadro.

**Por quê:** os quadros são recortes ou fatias, pequenos perto da grade. O formato do arquivo fica igual ao sequencial, o que permite comparar byte a byte. MPI-IO só se justifica se for preciso salvar estados 3D completos com frequência.

## 20. Verificação da etapa 2
**Data:** 2026-12-14

**O que foi verificado:**
- Estado local e contagens iguais aos do sequencial em todos os passos, com 1, 2, 3, 4, 6 e 8 processos.
- `series.csv` e `frames.bin` idênticos byte a byte, inclusive em `hiv_2d` completo (700×700, 728 semanas) com 1, 4 e 8 processos.
- Quatro defeitos introduzidos de propósito (sentidos trocados, canto ausente, sorteio por índice local em x e em y) são detectados com 2 e com 6 processos.
- Um erro de configuração encerra todos os processos, sem travar.

**Medição preliminar, sem rigor de benchmark:** em uma grade 3000×3000, 4 processos rendem cerca de 2,9x e 8 rendem cerca de 4,3x sobre o sequencial. O ganho menor que o ideal será investigado na etapa 4.

## 21. Várias vistas por execução
**Data:** 2026-12-14

**Contexto:** a saída guardava uma única região por execução. Em 3D, a página precisa de uma fatia nítida e de um volume leve. O estado completo de 300³ ocupa 27 MB por passo.

**Decisão:** a configuração traz uma lista de vistas, cada uma com região, intervalo, fator de redução e arquivo próprio.

**Redução por maioria:** cada bloco de 3×3×3 células vira o estado mais comum. Pegar uma célula por bloco seria mais simples, mas as ondas se repetem a cada 7 células, e a amostragem regular criaria padrões falsos. A contrapartida é que estruturas menores que o bloco podem sumir.

## 22. Rede triangular em grade inclinada
**Data:** 2026-12-14

**Contexto:** o artigo de 2008 também usa uma rede com 6 vizinhas e R=3.

**Decisão:** representá-la na mesma grade quadrada, com coordenadas inclinadas: as vizinhas são as 4 laterais e duas diagonais. Um teste confere que, na posição real, todas ficam à mesma distância.

**Limite:** as imagens dessa rede saem deformadas, porque a grade é desenhada como quadrada.

## 23. Validação do HIV em 3D
**Data:** 2026-12-14

**Resultado:** L=300, código do commit `563ebeb`.

| | Figura (40 amostras) | Texto (24 amostras) | Artigo de 2008 |
|---|---|---|---|
| Pico de infectadas | semana 5 | semanas 3 e 4 | semana 5 (Fig. 2) |
| Início da AIDS, desde t=0 | 108,2 ± 11,7 semanas | 67,4 ± 3,4 semanas | 107,5 ± 11,8 semanas (Fig. 6, τ=4) |
| Maior diferença para a Fig. 2 | 0,025 | 0,62 | |

**Leitura:**
- Os valores inferidos na entrada 7 reproduzem a média e também a dispersão da Fig. 6. Os do texto não reproduzem a Fig. 2. A inferência fica bem apoiada, embora só os autores possam confirmá-la.
- A coincidência vale para a contagem desde t=0. Contada desde o fim da infecção primária, a nossa latência seria de 98 semanas. Isso indica que o artigo conta desde o início da simulação, a dúvida da entrada 8. Continuamos registrando as duas.
- As três fases também aparecem com os valores do texto, só que mais rápidas. O comportamento qualitativo não depende dessa escolha.

**Rede triangular:** 200 amostras com L=900. Pico de 0,956 na semana 4 (artigo: 0,957) e diferença máxima de 0,016 para a Fig. 1.

## 24. Problemas encontrados na etapa 3
**Data:** 2026-12-14

- **Teste que parecia completo e não era.** A escolha automática da malha de processos nunca corta os três eixos com até 8 processos, então a passagem dos cantos por três trocas não era exercitada. `MpiComm` passou a aceitar uma malha definida por quem chama, e os testes percorrem todas as malhas possíveis.
- **Gravação mais lenta que a simulação.** Com 8 processos, a primeira execução completa de 300³ rendeu só 1,8x. A redução do volume zerava 256 contadores por bloco de 27 células. Com um contador por grupo, o tempo caiu de 65 s para 33 s, com saída idêntica.

## 25. Contagem de vizinhas mais rápida
**Data:** 2026-12-14

**Contexto:** antes de medir a escalabilidade, convinha acelerar o sequencial. Um programa lento escala melhor só porque a comunicação pesa menos.

**Decisão:** três mudanças no motor, com resultados idênticos aos de antes.
- Cada linha vizinha é traduzida em pesos uma única vez, e não uma vez por vizinha. O laço de somas fica sem consultas a tabela, e o compilador o vetoriza.
- As somas usam 16 bits quando a doença tem até 2 canais.
- A contagem dos grupos usa quatro contadores alternados por estado.

**Resultado:** medianas de 4 medições alternadas, na tomada, em milhões de células por segundo.

| | Antes | Depois | Ganho |
|---|---|---|---|
| 2D, sequencial | 154 | 221 | 43% |
| 2D, 8 processos | 655 | 1083 | 65% |
| 3D, sequencial | 73 | 108 | 48% |
| 3D, 8 processos | 266 | 501 | 88% |

**Alternativa não adotada:** compilar para instruções AVX2 ou para o processador local. Ganhou de 25% a 30% em um teste isolado, feito antes da soma em 16 bits, mas o executável deixaria de rodar em qualquer máquina x86-64.

## 26. Como medir o desempenho
**Data:** 2026-12-14

**Contexto:** as primeiras medições caíram de 35% a 40% de um minuto para o outro. O notebook tinha saído da tomada.

**Decisão:**
- Cada rodada mede todos os casos em ordem sorteada, e o speedup usa o sequencial da mesma rodada.
- O script não começa na bateria e descarta a rodada em que a energia cair.
- A referência é o programa sequencial sem MPI, e não o paralelo com 1 processo.
- O teto da máquina é medido com cópias independentes, sem comunicação.

## 27. O que limita o speedup
**Data:** 2026-12-14

**Resultado:** com 8 processos, 3,8x em 2D e 4,1x em 3D, contra um teto de 5,0x e 4,9x.

**Do teto até o medido: espera.** Os processos passam 21% (2D) e 17% (3D) do tempo aguardando os outros na soma das contagens. A troca de bordas custa até 1%. A espera se espalha por todos os processos, sem um que seja sempre o mais lento, o que sugere atrasos passageiros e não uma divisão desigual.

**De 8x até o teto: a máquina.** A primeira hipótese era a frequência do processador, e a segunda, a memória. Dois testes, com 5 repetições e 8 cópias simultâneas:

| Carga | Ganho com 8 cópias |
|---|---|
| Laço simples, só com registradores | 7,1x |
| Laço vetorial com 4 KB de dados | 5,1x |
| Simulador, de 512² a 4096² e de 64³ a 256³ | 4,9x a 5,2x |

- A memória não é a causa principal: o limite é o mesmo com dados que cabem no cache de cada núcleo.
- O limite depende do tipo de cálculo. Isso combina com queda de frequência sob carga vetorial, mas também com duas cópias dividindo um núcleo físico.
- Não dá para separar as duas: o WSL2 não informa a frequência, e sua numeração de CPUs não corresponde aos núcleos físicos. As CPUs 0 e 1, que deveriam dividir um núcleo, renderam 1,98x juntas.

**Forma da divisão:** com 8 processos, cortar só em x foi a pior escolha (3,65x contra 3,80x em 2D; 3,68x contra 4,09x em 3D), pois essas bordas ficam espalhadas na memória. Em 2D, as demais formas ficam dentro da variação entre rodadas. A escolha automática ficou entre as melhores nos dois casos.

## 28. Tentativas da etapa 4 que não ajudaram
**Data:** 2026-12-14

- **Somar as contagens em lotes de 64 passos.** A espera na soma caiu de cerca de 20% para quase zero, mas passou para a troca de bordas, e a velocidade não melhorou. O código foi desfeito.
- **Fixar cada processo em um núcleo.** Sem diferença em relação ao padrão, o que combina com a numeração virtual do WSL2.
- **Erro no script de medição.** As cópias simultâneas regravavam o mesmo arquivo de configuração enquanto outras o liam. Agora ele é gravado uma vez só.

## 29. Página sem bibliotecas nem build
**Data:** 2026-12-21

**Alternativas:** D3 ou Plotly para os gráficos e three.js para o volume; um gerador de site com etapa de build.

**Decisão:** HTML, CSS e módulos JavaScript escritos à mão, com gráficos em SVG e volume em WebGL2.

**Por quê:** são só gráficos de linha e uma grade de cubos. A pasta `web/` é publicada como está, sem dependências para atualizar. A contrapartida é manter o código dos gráficos.

**Volume:** cada pixel lança um raio que percorre as células até achar uma visível. O custo não cresce com o número de cubos à mostra, ao contrário do desenho de um cubo por célula, que seriam até 1 milhão.

## 30. Intervalo entre quadros da animação
**Data:** 2026-12-21

**Contexto:** as ondas das fontes se repetem a cada τ+3 = 7 semanas. As execuções anteriores salvavam um quadro a cada 4 semanas em 2D e a cada 5 no volume. Com mais de meio período entre quadros, as ondas parecem andar para trás, como rodas de carro em filmes.

**Decisão:** quadros a cada 2 semanas depois da fase aguda, que segue semanal. As configurações `web_hiv_2d` e `web_hiv_3d` usam os mesmos parâmetros e seed das originais, e as séries saíram idênticas.

**Para compensar o tamanho:** a imagem 2D é um recorte de 400×400, escolhido por conter uma fonte e ondas simples, e vai até a semana 468. O volume vai até a semana 150, já no regime final.

## 31. Formato dos dados da página
**Data:** 2026-12-21

**Decisão:** 2 bits por célula, em blocos de quadros comprimidos com gzip e abertos pelo próprio navegador (`DecompressionStream`). São 3,0 MB em 2D e 6,1 MB em 3D, contra 137 MB brutos.

**Por quê:** vídeo borraria as células e não permitiria girar o volume. Os blocos deixam a animação começar antes de baixar tudo, e o volume só é baixado se for aberto.

**Verificação:** os quadros descompactados são idênticos, byte a byte, aos gravados pelo simulador.

**Limite:** o formato aceita até 4 grupos por doença. O exportador recusa mais que isso.

## 32. Desenhos mais simples na página
**Data:** 2026-12-21

**Contexto:** a primeira versão ficou confusa para quem a viu: quatro cores fortes, anéis de uma célula de largura, um volume que parecia um monte de cacos e nenhuma explicação junto da imagem.

**Decisão:**
- Três cores nas imagens, como nas curvas: A1 e A2 aparecem juntas, e as saudáveis viram um fundo claro. Os dados continuam com os quatro grupos.
- Imagens de 250×250 células, com cada célula em 2×2 pixels. O recorte é feito no navegador.
- Volume como um bloco sólido cortado ao meio, em vez de só as ondas flutuando. Esconder as saudáveis virou opção.
- Botões para as três fases, com um texto que muda com a semana e diz o que observar.
- Fase aguda a 2 semanas por segundo, porque dura só 10 semanas.

## 33. Rótulos nas ondas em 2D
**Data:** 2026-12-21

**Contexto:** mesmo com menos cores, os quadrados da imagem continuavam sem explicação para quem não conhece o modelo.

**Decisão:** rótulos "fonte" e "onda única" sobre a imagem, entre as semanas 16 e 92, e um texto curto sobre como ler as cores e por que as ondas são quadradas.

**Limite:** a posição vem de uma conta (a borda avança uma célula por semana) com valores medidos nesta simulação. Mudar a seed ou a região da imagem exige medir de novo.

## 34. Vista aproximada com grade em 2D
**Data:** 2026-12-21

**Contexto:** na vista do tecido, cada célula ocupa 2×2 pixels. Linhas entre elas cobririam quase metade da imagem.

**Decisão:** uma segunda vista, "Células", com 40×40 células no centro da fonte, grade quadriculada e cores separadas para A1 e A2. Usa os mesmos dados, sem download extra.

**Alternativas não adotadas:**
- Afastar a vista do tecido para 400×400: cada célula teria 1,25 pixel, e os anéis sairiam com espessuras irregulares.
- Escolher a região com um clique: mais um controle, e muitas regiões mostrariam só tecido saudável.

**Limite:** depois da semana 30, os quadros são de 2 em 2 semanas, e a onda anda duas células por vez.
