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
#include <limits>
#include <string>

#include "grid.h"
#include "molde.h"
#include "empacotador.h"
#include "genetico.h"
#include "conversor.h"
#include "io.h"

struct ResultadoConstrutiva {
    std::string instancia;
    double escala = 0.0;
    double largura_folha_real = 0.0;
    size_t total_pecas = 0;
    int comprimento_grid = 0;
    double comprimento_real = 0.0;
    double eficiencia = 0.0;
    double tempo_ms = 0.0;
};

struct EstatisticasAG {
    std::string instancia;
    double escala = 0.0;
    double largura_folha_real = 0.0;
    size_t total_pecas = 0;
    int execucoes = 0;
    int melhor_comprimento = std::numeric_limits<int>::max();
    double media_comprimento = 0.0;
    double melhor_eficiencia = 0.0;
    double media_eficiencia = 0.0;
    double tempo_medio_ms = 0.0;
    int vezes_melhor = 0;
    Solucao melhor_solucao;
};

struct Instancia {
    std::string nome;
    ParametrosInstancia params;
    std::vector<Componente> pecas;
    int largura_folha_grid = 0;
    int area_pecas = 0;
};

struct Layout {
    Grid folha;
    int comprimento = 0;
};

struct ParametrosGenetico {
    int tamanho_populacao = 30;
    double taxa_cruzamento = 0.9;
    double taxa_mutacao = 0.1;
    int elite = 2;
    int max_estagnacao = 30;
    unsigned semente = 42;
};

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
    inst.largura_folha_grid = static_cast<int>(std::ceil(params.largura_folha_real * params.escala));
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

void ordenar_por_area(std::vector<Componente>& pecas) {
    std::sort(pecas.begin(), pecas.end(), [](const Componente& a, const Componente& b) {
        return a.area_retangulo > b.area_retangulo;
    });
}

Layout executar_instancia(const std::vector<Componente>& pecas, int largura_folha_grid) {
    int comprimento_max = 10;
    for (const auto& peca : pecas) comprimento_max += peca.grid.get_comprimento();

    Layout layout{Grid(largura_folha_grid, comprimento_max), 0};
    for (const auto& peca : pecas) {
        alocar_componente(layout.folha, peca, layout.comprimento);
    }
    return layout;
}

double calcular_eficiencia(const Instancia& inst, int comprimento_grid) {
    if (comprimento_grid <= 0 || inst.largura_folha_grid <= 0) return 0.0;
    return static_cast<double>(inst.area_pecas) /
           (static_cast<double>(inst.largura_folha_grid) * comprimento_grid) * 100.0;
}

ResultadoConstrutiva build_resultado(const Instancia& inst, const Layout& layout, double tempo_ms) {
    ResultadoConstrutiva r;
    r.instancia = inst.nome;
    r.escala = inst.params.escala;
    r.largura_folha_real = inst.params.largura_folha_real;
    r.total_pecas = inst.pecas.size();
    r.comprimento_grid = layout.comprimento;
    r.comprimento_real = layout.comprimento / inst.params.escala;
    r.eficiencia = calcular_eficiencia(inst, layout.comprimento);
    r.tempo_ms = tempo_ms;
    return r;
}

bool salvar_layout(const Layout& layout, const std::string& nome, const std::string& dir_saida) {
    const std::string nome_ppm = dir_saida + "/layout_" + nome + ".ppm";
    if (!exportar_ppm(layout.folha, layout.comprimento, nome_ppm)) return false;
    converter_ppm_para_png(nome_ppm, dir_saida);
    return true;
}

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

    // Seleção, cruzamento e mutação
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

std::vector<Componente> aplicar_ordem(const std::vector<Componente>& pecas, const std::vector<int>& ordem) {
    std::vector<Componente> ordenadas;
    ordenadas.reserve(ordem.size());
    for (int i : ordem) ordenadas.push_back(pecas[i]);
    return ordenadas;
}

Solucao inicio_genetico(const std::vector<Componente>& pecas, int largura_folha,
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

EstatisticasAG executar_ag_estatisticas(const Instancia& inst,
                                        const ParametrosGenetico& params_ag,
                                        int num_execucoes) {
    EstatisticasAG est;
    est.instancia = inst.nome;
    est.escala = inst.params.escala;
    est.largura_folha_real = inst.params.largura_folha_real;
    est.total_pecas = inst.pecas.size();
    est.execucoes = num_execucoes;

    std::vector<int> comprimentos;
    comprimentos.reserve(num_execucoes);

    double soma_comp = 0.0;
    double soma_efic = 0.0;
    double soma_tempo = 0.0;

    for (int r = 0; r < num_execucoes; ++r) {
        std::mt19937 rng(params_ag.semente + static_cast<unsigned>(r));
        long long geracoes = 0;

        const auto inicio_ag = std::chrono::steady_clock::now();
        const Solucao sol = inicio_genetico(inst.pecas, inst.largura_folha_grid, params_ag, rng, geracoes);
        const auto fim_ag = std::chrono::steady_clock::now();

        const double tempo_ms = std::chrono::duration<double, std::milli>(fim_ag - inicio_ag).count();
        const double efic = calcular_eficiencia(inst, sol.comprimento);

        std::cout << "  [exec " << (r + 1) << "/" << num_execucoes << "] "
                  << "C = " << sol.comprimento << " celulas ("
                  << std::fixed << std::setprecision(2) << efic << "%), "
                  << geracoes << " geracoes, "
                  << std::setprecision(2) << tempo_ms << " ms" << std::endl;

        comprimentos.push_back(sol.comprimento);
        soma_comp += sol.comprimento;
        soma_efic += efic;
        soma_tempo += tempo_ms;

        if (sol.comprimento < est.melhor_comprimento) {
            est.melhor_comprimento = sol.comprimento;
            est.melhor_eficiencia = efic;
            est.melhor_solucao = sol;
        }
    }

    est.media_comprimento = soma_comp / num_execucoes;
    est.media_eficiencia = soma_efic / num_execucoes;
    est.tempo_medio_ms = soma_tempo / num_execucoes;

    for (int c : comprimentos) {
        if (c == est.melhor_comprimento) est.vezes_melhor++;
    }
    return est;
}

bool salvar_e_imprimir_configuracao(const Instancia& inst, const Solucao& sol, const std::string& dir_saida) {
    std::ostringstream out;
    out << std::fixed;
    out << "=== CONFIGURACAO DA MELHOR SOLUCAO (" << inst.nome << " - Genetico) ===\n";
    out << "Comprimento na grelha: " << sol.comprimento << " celulas\n";
    out << "Comprimento real (C_L): " << std::setprecision(2) << (sol.comprimento / inst.params.escala) << "\n";
    out << "Eficiencia do layout: " << std::setprecision(2) << calcular_eficiencia(inst, sol.comprimento) << "%\n";
    out << "Ordem de alocacao (indices das pecas): ";
    for (size_t k = 0; k < sol.ordem.size(); ++k) {
        if (k > 0) out << " ";
        out << sol.ordem[k];
    }
    out << "\n\nPosicoes (canto inferior esquerdo de cada peca na ordem de alocacao):\n";
    out << "Ordem | Indice | ID Molde | X (grid) | Y (grid) | X (real) | Y (real)\n";
    for (size_t k = 0; k < sol.ordem.size(); ++k) {
        int idx = sol.ordem[k];
        const Ponto& p = sol.coordenada_ref[idx];
        out << std::setw(5) << (k + 1) << " | "
            << std::setw(6) << idx << " | "
            << std::setw(8) << inst.pecas[idx].id_molde << " | "
            << std::setw(8) << std::setprecision(0) << p.x << " | "
            << std::setw(8) << std::setprecision(0) << p.y << " | "
            << std::setw(8) << std::setprecision(2) << (p.x / inst.params.escala) << " | "
            << std::setw(8) << std::setprecision(2) << (p.y / inst.params.escala) << "\n";
    }

    std::cout << "\n" << out.str() << std::endl;

    std::error_code ec;
    std::filesystem::create_directories(dir_saida, ec);
    const std::string caminho = dir_saida + "/config_" + inst.nome + "_genetico.txt";
    std::ofstream arq(caminho);
    if (!arq.is_open()) {
        std::cerr << "Erro ao criar " << caminho << std::endl;
        return false;
    }
    arq << out.str();
    std::cout << "Configuracao salva em " << caminho << std::endl;
    return true;
}

std::string tabela_construtiva_md(const std::vector<ResultadoConstrutiva>& resultados) {
    std::ostringstream md;
    md << std::fixed;
    md << "| Instancia | Escala | Largura | Pecas | Comprimento (grid) | C_L | Eficiencia | Tempo |\n";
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

std::string tabela_genetico_md(const std::vector<EstatisticasAG>& estatisticas) {
    std::ostringstream md;
    md << std::fixed;
    md << "| Instancia | Execucoes | Melhor C (grid) | Media C (grid) | Melhor Efic. | Media Efic. | Vezes Melhor | Tempo Medio |\n";
    md << "|---|---:|---:|---:|---:|---:|---:|---:|\n";
    for (const auto& e : estatisticas) {
        md << "| " << e.instancia
           << " | " << e.execucoes
           << " | " << e.melhor_comprimento
           << " | " << std::setprecision(2) << e.media_comprimento
           << " | " << std::setprecision(2) << e.melhor_eficiencia << "%"
           << " | " << std::setprecision(2) << e.media_eficiencia << "%"
           << " | " << e.vezes_melhor << "/" << e.execucoes
           << " | " << std::setprecision(3) << e.tempo_medio_ms << " ms |\n";
    }
    return md.str();
}

int main(int argc, char* argv[]) {
    // Uso: ./build/empacotador [caminho_config] [instancia|todas] [num_execucoes]
    const std::string caminho_config = (argc > 1) ? argv[1] : "./config/config.txt";

    Config config;
    if (!ler_config(caminho_config, config)) return 1;

    std::vector<std::filesystem::path> disponiveis;
    std::error_code ec;
    for (const auto& entrada : std::filesystem::directory_iterator(config.dataset, ec)) {
        if (entrada.is_regular_file() && entrada.path().extension() == ".txt") {
            disponiveis.push_back(entrada.path());
        }
    }
    if (ec || disponiveis.empty()) {
        std::cerr << "Erro ao listar instancias em " << config.dataset << std::endl;
        return 1;
    }
    std::sort(disponiveis.begin(), disponiveis.end());

    std::vector<std::filesystem::path> selecionadas;
    int num_execucoes = 5;

    if (argc > 2) {
        const std::string filtro = argv[2];
        if (filtro == "todas") {
            selecionadas = disponiveis;
        } else {
            for (const auto& p : disponiveis) {
                if (p.stem().string() == filtro) {
                    selecionadas.push_back(p);
                    break;
                }
            }
            if (selecionadas.empty()) {
                std::cerr << "Instancia '" << filtro << "' nao encontrada em " << config.dataset << std::endl;
                return 1;
            }
        }
        if (argc > 3) {
            num_execucoes = std::max(1, std::stoi(argv[3]));
        }
    } else {
        std::cout << "=== INSTANCIAS DISPONIVEIS ===\n";
        std::cout << "0) Executar todas\n";
        for (size_t i = 0; i < disponiveis.size(); ++i) {
            std::cout << (i + 1) << ") " << disponiveis[i].stem().string() << "\n";
        }
        std::cout << "Escolha uma opcao: ";
        int opcao = 0;
        if (!(std::cin >> opcao) || opcao < 0 || opcao > static_cast<int>(disponiveis.size())) {
            std::cerr << "Opcao invalida." << std::endl;
            return 1;
        }
        if (opcao == 0) {
            selecionadas = disponiveis;
        } else {
            selecionadas.push_back(disponiveis[opcao - 1]);
        }

        std::cout << "Numero de execucoes do Algoritmo Genetico por instancia (ex.: 5): ";
        if (!(std::cin >> num_execucoes) || num_execucoes < 1) {
            num_execucoes = 1;
        }
    }

    const std::string dir_saida = "outputs";
    std::vector<ResultadoConstrutiva> res_construtiva;
    std::vector<EstatisticasAG> res_genetico;
    bool houve_erro = false;

    for (const auto& caminho : selecionadas) {
        const std::string nome = caminho.stem().string();
        auto it = config.instancias.find(nome);
        if (it == config.instancias.end()) {
            std::cerr << "Instancia '" << nome << "' sem parametros em " << caminho_config << "; ignorada." << std::endl;
            houve_erro = true;
            continue;
        }

        std::cout << "\nExecutando " << nome << "..." << std::endl;
        Instancia inst;
        if (!carregar_instancia(caminho.string(), nome, it->second, inst)) {
            houve_erro = true;
            continue;
        }
        ordenar_por_area(inst.pecas);

        // 1. Heurística construtiva
        const auto inicio = std::chrono::steady_clock::now();
        const Layout layout = executar_instancia(inst.pecas, inst.largura_folha_grid);
        const auto fim = std::chrono::steady_clock::now();

        res_construtiva.push_back(build_resultado(
            inst, layout, std::chrono::duration<double, std::milli>(fim - inicio).count()));
        if (!salvar_layout(layout, nome, dir_saida)) houve_erro = true;

        // 2. Algoritmo genético (múltiplas execuções)
        const ParametrosGenetico params_ag;
        EstatisticasAG est = executar_ag_estatisticas(inst, params_ag, num_execucoes);
        res_genetico.push_back(est);

        const Layout layout_ag = executar_instancia(
            aplicar_ordem(inst.pecas, est.melhor_solucao.ordem), inst.largura_folha_grid);
        if (!salvar_layout(layout_ag, nome + "_genetico", dir_saida)) houve_erro = true;
        if (!salvar_e_imprimir_configuracao(inst, est.melhor_solucao, dir_saida)) houve_erro = true;
    }

    const std::string md_const = tabela_construtiva_md(res_construtiva);
    const std::string md_ag = tabela_genetico_md(res_genetico);

    std::cout << "\n=== RESULTADO - HEURISTICA CONSTRUTIVA ===\n\n" << md_const;
    std::cout << "\n=== RESULTADO - ALGORITMO GENETICO ===\n\n" << md_ag << std::endl;

    const std::string caminho_md = dir_saida + "/resultados.md";
    std::filesystem::create_directories(dir_saida, ec);
    std::ofstream md(caminho_md);
    if (md.is_open()) {
        md << "# Resultados do empacotamento\n\n"
           << "## Heuristica Construtiva\n\n" << md_const << "\n"
           << "## Algoritmo Genetico\n\n" << md_ag;
        std::cout << "Relatorio salvo em " << caminho_md << std::endl;
    } else {
        std::cerr << "Erro ao criar " << caminho_md << std::endl;
        houve_erro = true;
    }

    return houve_erro ? 1 : 0;
}