# raster-2d-cutting

Heurística construtiva em dois estágios e Algoritmo Genético em **C++** para o problema de Corte Bidimensional Irregular (*Irregular Strip Packing Problem*).

As peças são rasterizadas em uma grade binária (*raster*) e alocadas na folha pelo método *bottom-left* em dois estágios (primeiro pelo retângulo envolvente e, em seguida, pelo polígono real). O Algoritmo Genético busca permutações de ordenação das peças que minimizem o comprimento total utilizado da folha.

![](outputs/layout_shirts.png)

## Requisitos

- CMake 3.10+
- Compilador com suporte a C++17

## Compilar

```bash
cmake -S . -B build
cmake --build build
```

## Executar

Rode a partir da raiz do projeto. Todas as instâncias (`.txt`) de `dataset/` são executadas, cada uma com a escala e a largura de folha definidas em `config/config.txt`:

```
dataset = ./dataset
shirts   = 10  40     # <instancia> = <escala> <largura_folha_real>
trousers = 10  79
swim     = 0.1 5752
```
### Modo interativo

Permite escolher uma instância específica (ou todas) e definir o número de execuções do Algoritmo Genético:

```bash
./build/empacotador
```

### Modo direto

```bash
./build/empacotador [caminho_config] [instancia|todas] [num_execucoes]
```

O programa imprime uma tabela markdown (também salva em `outputs/resultados.md`) com total de peças alocadas, comprimento na grelha, comprimento real (C_L), eficiência do layout e tempo de execução de cada instância, e gera as imagens `outputs/layout_<instancia>.png`.

## Estrutura

```text
.
├── CMakeLists.txt
├── README.md
├── config/
│   └── config.txt
├── dataset/
│   ├── a_simples.txt
│   ├── shirts.txt
│   ├── shirts_adapted.txt
│   ├── swim.txt
│   └── trousers.txt
├── include/
│   ├── conversor.h
│   ├── empacotador.h
│   ├── genetico.h
│   ├── grid.h
│   ├── io.h
│   └── molde.h
└── src/
    ├── conversor.cpp
    ├── empacotador.cpp
    ├── genetico.cpp
    ├── grid.cpp
    ├── io.cpp
    ├── main.cpp
    ├── molde.cpp
    └── ppm2png.cpp
```
