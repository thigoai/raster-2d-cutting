#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <vector>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <utility>
#include <numeric>

#include "grid.h"
#include "molde.h"
#include "empacotador.h"
#include "genetico.h"
#include "conversor.h"
#include "io.h"

struct Resultado {
    std::string instancia;
    double escala = 0.0;
    double largura_folha_real = 0.0;
    size_t total_pecas = 0;
    int comprimento_grid = 0;
    double comprimento_real = 0.0;
    double eficiencia = 0.0;
    double tempo_ms = 0.0;
};

// Dados de uma instância já carregada e rasterizada (nenhum caminho de arquivo aqui)
struct Instancia {
    std::string nome;
    ParametrosInstancia params;
    std::vector<Componente> pecas;
    int largura_folha_grid = 0;
    int area_pecas = 0;            // soma dos pixels ocupados por todas as peças
};

// Folha resultante de um empacotamento
struct Layout {
    Grid folha;
    int comprimento = 0;           // comprimento usado na folha (em células)
};

// Lê o arquivo da instância e rasteriza as peças. Única etapa que lê arquivo.
bool carregar_instancia(const std::string& caminho, const std::string& nome,
                        const ParametrosInstancia& params, Instancia& inst) {
    std::ifstream arquivo(caminho);
    if (!arquivo.is_open()) {
        std::cerr << "Erro ao abrir o ficheiro: " << caminho << std::endl;
        return false;
    }

    inst.nome = nome;
    inst.params = params;
    inst.pecas.clear();
    inst.largura_folha_grid = std::ceil(params.largura_folha_real * params.escala);
    inst.area_pecas = 0;

    Molde molde_atual;
    while (ler_molde(arquivo, molde_atual)) {
        Grid g = rasterizar_molde(molde_atual, params.escala);

        int pixeis_peca = 0;
        for (int y = 0; y < g.get_comprimento(); ++y) {
            for (int x = 0; x < g.get_largura(); ++x) {
                if (g.get_valor(x, y) != 0) pixeis_peca++;
            }
        }

        for (int q = 0; q < molde_atual.quant; ++q) {
            inst.pecas.push_back(Componente{molde_atual.id, g, g.get_largura() * g.get_comprimento()});
            inst.area_pecas += pixeis_peca;
        }
    }
    return true;
}

// Ordenação decrescente pela área do retângulo envolvente (heurística gulosa)
void ordenar_por_area(std::vector<Componente>& pecas) {
    std::sort(pecas.begin(), pecas.end(), [](const Componente& a, const Componente& b) {
        return a.area_retangulo > b.area_retangulo;
    });
}

// Empacota as peças em duas etapas, na ordem em que aparecem em `pecas`.
// Não lê nem escreve arquivos.
Layout executar_instancia(const std::vector<Componente>& pecas, int largura_folha_grid) {
    int comprimento_max = 10;
    for (const auto& peca : pecas) comprimento_max += peca.grid.get_comprimento();

    Layout layout{Grid(largura_folha_grid, comprimento_max), 0};
    for (const auto& peca : pecas) {
        alocar_componente(layout.folha, peca, layout.comprimento);
    }
    return layout;
}

Resultado build_resultado(const Instancia& inst, const Layout& layout, double tempo_ms) {
    Resultado resultado;
    resultado.instancia = inst.nome;
    resultado.escala = inst.params.escala;
    resultado.largura_folha_real = inst.params.largura_folha_real;
    resultado.total_pecas = inst.pecas.size();
    resultado.comprimento_grid = layout.comprimento;
    resultado.comprimento_real = layout.comprimento / inst.params.escala;
    resultado.eficiencia = static_cast<double>(inst.area_pecas) /
                           (static_cast<double>(inst.largura_folha_grid) * layout.comprimento) * 100.0;
    resultado.tempo_ms = tempo_ms;
    return resultado;
}

// Grava o layout em <dir_saida>/layout_<nome>.ppm e converte para PNG
bool salvar_layout(const Layout& layout, const std::string& nome, const std::string& dir_saida) {
    const std::string nome_ppm = dir_saida + "/layout_" + nome + ".ppm";
    if (!exportar_ppm(layout.folha, layout.comprimento, nome_ppm)) return false;
    converter_ppm_para_png(nome_ppm, dir_saida);
    return true;
}

std::string tabela_markdown(const std::vector<Resultado>& resultados) {
    std::ostringstream md;
    md << std::fixed;
    md << "| Instancia | Escala | Largura da folha | Total de pecas alocadas | Comprimento na grelha"
          " | Comprimento real (C_L) | Eficiencia do layout | Tempo de execucao |\n";
    md << "|---|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const auto& r : resultados) {
        md << "| " << r.instancia
           << " | " << std::defaultfloat << std::setprecision(6) << r.escala
           << " | " << r.largura_folha_real << std::fixed
           << " | " << r.total_pecas
           << " | " << r.comprimento_grid << " celulas"
           << " | " << std::setprecision(2) << r.comprimento_real
           << " | " << std::setprecision(2) << r.eficiencia << "%"
           << " | " << std::setprecision(3) << r.tempo_ms << " ms |\n";
    }
    return md.str();
}

struct ParametrosGenetico {
    int tamanho_populacao = 30;
    double taxa_cruzamento = 0.9;  // probabilidade de um par de pais ser cruzado
    double taxa_mutacao = 0.1;     // probabilidade de cada filho sofrer uma troca
    int elite = 2;                 // melhores indivíduos copiados intactos para a próxima geração
    int max_estagnacao = 30;       // para se passar tantas gerações seguidas sem melhorar o melhor indivíduo
    unsigned semente = 42;         // semente fixa para resultados reproduzíveis
};

// Uma geração: substitui `populacao` por filhos gerados por seleção, cruzamento e mutação
void genetico(std::vector<Solucao>& populacao, const std::vector<Componente>& pecas,
              int largura_folha, const ParametrosGenetico& params, std::mt19937& rng) {
    std::uniform_real_distribution<double> sorteio(0.0, 1.0);

    const size_t tam_pop = populacao.size();
    std::vector<Solucao> nova_populacao(tam_pop);
    std::vector<bool> precisa_avaliar(tam_pop, false);
    size_t pos = 0;

    // Elitismo
    const size_t n_elite = std::min(tam_pop, static_cast<size_t>(std::max(0, params.elite)));
    if (n_elite > 0) {
        std::vector<size_t> indices(tam_pop);
        std::iota(indices.begin(), indices.end(), 0);
        std::partial_sort(indices.begin(), indices.begin() + n_elite, indices.end(),
                          [&](size_t a, size_t b) { return populacao[a].comprimento < populacao[b].comprimento; });
        for (size_t k = 0; k < n_elite; ++k) {
            nova_populacao[pos++] = populacao[indices[k]];
        }
    }

    // Seleção, cruzamento e mutação (sequencial para manter reprodutibilidade do rng)
    while (pos < tam_pop) {
        const auto [i_pai1, i_pai2] = selecionar_pais(populacao, rng);
        const Solucao& pai1 = populacao[i_pai1];
        const Solucao& pai2 = populacao[i_pai2];

        const bool cruzou = sorteio(rng) < params.taxa_cruzamento;
        std::vector<int> ordem1 = pai1.ordem;
        std::vector<int> ordem2 = pai2.ordem;
        if (cruzou) {
            auto [filho1, filho2] = cruzamento(pai1.ordem, pai2.ordem, rng);
            ordem1 = std::move(filho1);
            ordem2 = std::move(filho2);
        }

        const bool mutou1 = sorteio(rng) < params.taxa_mutacao;
        const bool mutou2 = sorteio(rng) < params.taxa_mutacao;
        if (mutou1) mutacao_inversao(ordem1, rng);
        if (mutou2) mutacao_inversao(ordem2, rng);

        if (cruzou || mutou1) {
            nova_populacao[pos].ordem = std::move(ordem1);
            precisa_avaliar[pos] = true;
        } else {
            nova_populacao[pos] = pai1;
        }
        ++pos;

        if (pos < tam_pop) {
            if (cruzou || mutou2) {
                nova_populacao[pos].ordem = std::move(ordem2);
                precisa_avaliar[pos] = true;
            } else {
                nova_populacao[pos] = pai2;
            }
            ++pos;
        }
    }

    // Avaliação paralela apenas dos filhos modificados
    #pragma omp parallel for schedule(dynamic)
    for (size_t k = n_elite; k < tam_pop; ++k) {
        if (precisa_avaliar[k]) {
            nova_populacao[k] = construir_solucao(pecas, nova_populacao[k].ordem, largura_folha);
        }
    }

    populacao = std::move(nova_populacao);
}

// Reordena as peças segundo um cromossomo (ordem[k] = índice da k-ésima peça a alocar)
std::vector<Componente> aplicar_ordem(const std::vector<Componente>& pecas, const std::vector<int>& ordem) {
    std::vector<Componente> ordenadas;
    ordenadas.reserve(ordem.size());
    for (int i : ordem) ordenadas.push_back(pecas[i]);
    return ordenadas;
}

Solucao inicio_genetico(const std::vector<Componente>& pecas, int largura_folha, int comprimento_alvo,
                        const ParametrosGenetico& params, std::mt19937& rng, long long& geracoes) {
    const int tamanho = std::max(1, params.tamanho_populacao);
    std::vector<Solucao> populacao = gerar_populacao(pecas, tamanho, largura_folha, rng);

    auto menor_comprimento = [](const Solucao& a, const Solucao& b) {
        return a.comprimento < b.comprimento;
    };
    Solucao melhor = *std::min_element(populacao.begin(), populacao.end(), menor_comprimento);

    geracoes = 0;
    int sem_melhora = 0;
    while (sem_melhora < params.max_estagnacao) {
        genetico(populacao, pecas, largura_folha, params, rng);
        ++geracoes;

        const Solucao& melhor_geracao =
            *std::min_element(populacao.begin(), populacao.end(), menor_comprimento);
        if (melhor_geracao.comprimento < melhor.comprimento) {
            melhor = melhor_geracao;
            sem_melhora = 0;
        } else {
            ++sem_melhora;
        }
    }
    return melhor;
}

int main(int argc, char* argv[]) {
    const std::string caminho_config = (argc > 1) ? argv[1] : "./config/config.txt";

    Config config;
    if (!ler_config(caminho_config, config)) return 1;

    std::vector<std::filesystem::path> instancias;
    std::error_code ec;
    for (const auto& entrada : std::filesystem::directory_iterator(config.dataset, ec)) {
        if (entrada.is_regular_file() && entrada.path().extension() == ".txt") {
            instancias.push_back(entrada.path());
        }
    }
    if (ec) {
        std::cerr << "Erro ao listar " << config.dataset << ": " << ec.message() << std::endl;
        return 1;
    }
    std::sort(instancias.begin(), instancias.end());

    const std::string dir_saida = "outputs";
    std::vector<Resultado> resultados;
    bool houve_erro = false;

    for (const auto& caminho : instancias) {
        const std::string nome = caminho.stem().string();
        auto it = config.instancias.find(nome);
        if (it == config.instancias.end()) {
            std::cerr << "Instancia '" << nome << "' sem parametros em " << caminho_config
                      << " (adicione '" << nome << " = <escala> <largura_folha_real>'); ignorada" << std::endl;
            houve_erro = true;
            continue;
        }

        std::cout << "Executando " << nome << "..." << std::endl;
        Instancia inst;
        if (!carregar_instancia(caminho.string(), nome, it->second, inst)) {
            houve_erro = true;
            continue;
        }
        ordenar_por_area(inst.pecas);

        const auto inicio = std::chrono::steady_clock::now();
        const Layout layout = executar_instancia(inst.pecas, inst.largura_folha_grid);
        const auto fim = std::chrono::steady_clock::now();

        resultados.push_back(build_resultado(inst, layout,
            std::chrono::duration<double, std::milli>(fim - inicio).count()));

        if (!salvar_layout(layout, nome, dir_saida)) houve_erro = true;

        // Algoritmo genético
        const ParametrosGenetico params_ag;
        std::mt19937 rng(params_ag.semente);

        const auto inicio_ag = std::chrono::steady_clock::now();
        long long geracoes = 0;
        const Solucao melhor = inicio_genetico(inst.pecas, inst.largura_folha_grid, layout.comprimento,
                                               params_ag, rng, geracoes);
        std::cout << "  genetico: " << (melhor.comprimento <= layout.comprimento ? "alvo atingido" : "parou por estagnacao")
                  << " (alvo " << layout.comprimento << ", obtido " << melhor.comprimento
                  << ", " << geracoes << " geracoes)" << std::endl;
        const Layout layout_ag = executar_instancia(aplicar_ordem(inst.pecas, melhor.ordem),
                                                    inst.largura_folha_grid);
        const auto fim_ag = std::chrono::steady_clock::now();

        Resultado r_ag = build_resultado(inst, layout_ag,
            std::chrono::duration<double, std::milli>(fim_ag - inicio_ag).count());
        r_ag.instancia = nome + " (genetico)";
        resultados.push_back(r_ag);

        if (!salvar_layout(layout_ag, nome + "_genetico", dir_saida)) houve_erro = true;
    }

    const std::string tabela = tabela_markdown(resultados);
    std::cout << "\n=== RESULTADO DO EMPACOTAMENTO ===\n\n" << tabela << std::endl;

    const std::string caminho_md = dir_saida + "/resultados.md";
    std::filesystem::create_directories(dir_saida, ec);
    std::ofstream md(caminho_md);
    if (md.is_open()) {
        md << "# Resultados do empacotamento\n\n" << tabela;
        std::cout << "Tabela salva em " << caminho_md << std::endl;
    } else {
        std::cerr << "Erro ao criar " << caminho_md << std::endl;
        houve_erro = true;
    }

    return houve_erro ? 1 : 0;
}
