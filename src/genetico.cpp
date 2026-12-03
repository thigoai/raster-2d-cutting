#include "genetico.h"

#include <algorithm>
#include <numeric>

Solucao construir_solucao(const std::vector<Componente>& componentes, 
                          const std::vector<int>& ordem, 
                          int largura_folha) {
    int comprimento_max = 10;
    for (const auto& comp : componentes) comprimento_max += comp.grid.get_comprimento();

    Grid folha(largura_folha, comprimento_max);

    Solucao solucao;
    solucao.ordem = ordem;
    solucao.coordenada_ref.resize(componentes.size());

    int comprimento_usado = 0;
    for (int i : ordem) {
        solucao.coordenada_ref[i] = alocar_componente(folha, componentes[i], comprimento_usado);
    }
    solucao.comprimento = comprimento_usado;
    return solucao;
}

double fitness(const Solucao& solucao) {
    return solucao.comprimento > 0 ? 1.0 / solucao.comprimento : 0.0;
}

std::vector<Solucao> gerar_populacao(const std::vector<Componente>& componentes, 
                                    int tamanho,
                                    int largura_folha, 
                                    std::mt19937& rng) {
    std::vector<int> ordem(componentes.size());
    std::iota(ordem.begin(), ordem.end(), 0);

    std::vector<Solucao> populacao;
    populacao.reserve(tamanho);
    for (int k = 0; k < tamanho; ++k) {
        std::shuffle(ordem.begin(), ordem.end(), rng);
        populacao.push_back(construir_solucao(componentes, ordem, largura_folha));
    }
    return populacao;
}

int selecionar_pai(const std::vector<Solucao>& populacao, std::mt19937& rng) {
    std::vector<double> pesos;
    pesos.reserve(populacao.size());
    for (const auto& s : populacao) pesos.push_back(fitness(s));

    std::discrete_distribution<int> roleta(pesos.begin(), pesos.end());
    return roleta(rng);
}

std::pair<int, int> selecionar_pais(const std::vector<Solucao>& populacao, std::mt19937& rng) {
    int pai1 = selecionar_pai(populacao, rng);
    int pai2 = selecionar_pai(populacao, rng);
    while (populacao.size() > 1 && pai2 == pai1) {
        pai2 = selecionar_pai(populacao, rng);
    }
    return {pai1, pai2};
}

std::pair<std::vector<int>, std::vector<int>> cruzamento(const std::vector<int>& pai1, const std::vector<int>& pai2,
                                                         std::mt19937& rng) {
    const int tamanho = static_cast<int>(pai1.size());
    const int tam_trecho = tamanho / 3;
    if (tam_trecho == 0) return {pai1, pai2};

    std::uniform_int_distribution<int> dist(0, tamanho - tam_trecho);
    const int inicio = dist(rng);
    const int fim = inicio + tam_trecho;

    auto montar_filho = [&](const std::vector<int>& principal, const std::vector<int>& outro) {
        std::vector<int> filho;
        filho.reserve(tamanho);
        std::vector<bool> usado(tamanho, false);
        auto adicionar = [&](int gene) {
            if (!usado[gene]) {
                usado[gene] = true;
                filho.push_back(gene);
            }
        };

        for (int i = inicio; i < fim; ++i) adicionar(principal[i]); 
        for (int i = inicio; i < fim; ++i) adicionar(outro[i]);   
        for (int gene : principal) adicionar(gene);           
        return filho;
    };

    return {montar_filho(pai1, pai2), montar_filho(pai2, pai1)};
}

void mutacao_inversao(std::vector<int>& ordem, std::mt19937& rng) {
    if (ordem.size() < 2) return;

    std::uniform_int_distribution<size_t> dist(0, ordem.size() - 1);
    
    size_t idx1 = dist(rng);
    size_t idx2 = dist(rng);

    if (idx1 > idx2) {
        std::swap(idx1, idx2);
    }

    std::reverse(ordem.begin() + idx1, ordem.begin() + idx2 + 1);
}
