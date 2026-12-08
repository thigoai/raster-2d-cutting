#ifndef GENETICO_HPP
#define GENETICO_HPP

#include <random>
#include <utility>
#include <vector>
#include "molde.h"
#include "empacotador.h"

struct Solucao {
    std::vector<int> ordem;              // cromossomo: permutação dos índices de `componentes`
    std::vector<Ponto> coordenada_ref;   // coordenada_ref[i] = canto inferior esquerdo do componente i no grid
    int comprimento = 0;                 // comprimento usado na folha (minimizar)
};

// Alocação e preenchimento de coordenada_ref e comprimento de cada elemento da população
Solucao construir_solucao(const std::vector<Componente>& componentes, const std::vector<int>& ordem,
                    int largura_folha);

// fitness = 1 / comprimento 
double fitness(const Solucao& solucao);

std::vector<Solucao> gerar_populacao(const std::vector<Componente>& componentes, int tamanho,
                                     int largura_folha, std::mt19937& rng);
                                    
int selecionar_pai(const std::vector<Solucao>& populacao, std::mt19937& rng);

std::pair<int, int> selecionar_pais(const std::vector<Solucao>& populacao, std::mt19937& rng);

// Gera dois filhos a partir de dois pais (first = pai1_sub, second = pai2_sub)
std::pair<std::vector<int>, std::vector<int>> cruzamento(const std::vector<int>& pai1, const std::vector<int>& pai2,
                                                         std::mt19937& rng);

void mutacao_inversao(std::vector<int>& ordem, std::mt19937& rng);

#endif
