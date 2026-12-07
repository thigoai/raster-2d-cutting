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
    const int n = static_cast<int>(componentes.size());
    std::vector<int> base(n);
    std::iota(base.begin(), base.end(), 0);

    std::vector<std::vector<int>> ordens;
    ordens.reserve(tamanho);

    // 1. Semente: área do retângulo envolvente decrescente (ordem já vinda do main)
    if (static_cast<int>(ordens.size()) < tamanho) {
        ordens.push_back(base);
    }

    // 2. Semente: largura decrescente
    if (static_cast<int>(ordens.size()) < tamanho) {
        std::vector<int> por_largura = base;
        std::sort(por_largura.begin(), por_largura.end(), [&](int a, int b) {
            return componentes[a].grid.get_largura() > componentes[b].grid.get_largura();
        });
        ordens.push_back(std::move(por_largura));
    }

    // 3. Semente: comprimento decrescente
    if (static_cast<int>(ordens.size()) < tamanho) {
        std::vector<int> por_comp = base;
        std::sort(por_comp.begin(), por_comp.end(), [&](int a, int b) {
            return componentes[a].grid.get_comprimento() > componentes[b].grid.get_comprimento();
        });
        ordens.push_back(std::move(por_comp));
    }

    // 4. Semente: maior dimensão decrescente
    if (static_cast<int>(ordens.size()) < tamanho) {
        std::vector<int> por_max_dim = base;
        std::sort(por_max_dim.begin(), por_max_dim.end(), [&](int a, int b) {
            int da = std::max(componentes[a].grid.get_largura(), componentes[a].grid.get_comprimento());
            int db = std::max(componentes[b].grid.get_largura(), componentes[b].grid.get_comprimento());
            return da > db;
        });
        ordens.push_back(std::move(por_max_dim));
    }

    // 5. Pequenas perturbações da ordem por área 
    const int num_perturbados = std::min(tamanho - static_cast<int>(ordens.size()), std::max(0, tamanho / 5));
    std::uniform_int_distribution<int> dist(0, std::max(0, n - 1));
    for (int p = 0; p < num_perturbados; ++p) {
        std::vector<int> perturbada = base;
        if (n >= 2) {
            int trocas = std::max(1, n / 10); 
            for (int t = 0; t < trocas; ++t) {
                std::swap(perturbada[dist(rng)], perturbada[dist(rng)]);
            }
        }
        ordens.push_back(std::move(perturbada));
    }

    // 6. Restante da população totalmente aleatório
    std::vector<int> aleatoria = base;
    while (static_cast<int>(ordens.size()) < tamanho) {
        std::shuffle(aleatoria.begin(), aleatoria.end(), rng);
        ordens.push_back(aleatoria);
    }

    // Avaliação paralela
    std::vector<Solucao> populacao(tamanho);
    #pragma omp parallel for schedule(dynamic)
    for (int k = 0; k < tamanho; ++k) {
        populacao[k] = construir_solucao(componentes, ordens[k], largura_folha);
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
