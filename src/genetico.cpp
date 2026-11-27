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

std::vector<int> cruzamento_ox(const std::vector<int>& pai1, const std::vector<int>& pai2, std::mt19937& rng) {
    const int n = static_cast<int>(pai1.size());
    if (n < 2) return pai1;

    std::uniform_int_distribution<int> posicao(0, n - 1);
    int a = posicao(rng);
    int b = posicao(rng);
    if (a > b) std::swap(a, b);

    std::vector<int> filho(n, -1);
    std::vector<bool> usado(n, false);           // genes são índices 0..n-1

    // 1. Trecho [a, b] vem de pai1
    for (int i = a; i <= b; ++i) {
        filho[i] = pai1[i];
        usado[pai1[i]] = true;
    }

    // 2. Demais posições (a partir de b+1, circulando) recebem os genes de pai2
    //    que ainda não estão no filho, na ordem em que aparecem em pai2 a partir de b+1
    int k = (b + 1) % n;
    for (int j = 0; j < n; ++j) {
        const int gene = pai2[(b + 1 + j) % n];
        if (usado[gene]) continue;
        filho[k] = gene;
        k = (k + 1) % n;
    }
    return filho;
}

void mutacao_troca(std::vector<int>& ordem, std::mt19937& rng) {
    if (ordem.size() < 2) return;
    std::uniform_int_distribution<size_t> posicao(0, ordem.size() - 1);
    const size_t i = posicao(rng);
    size_t j = posicao(rng);
    while (j == i) j = posicao(rng);
    std::swap(ordem[i], ordem[j]);
}
