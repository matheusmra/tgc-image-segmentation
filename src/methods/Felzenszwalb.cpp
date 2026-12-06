#include "methods/Felzenszwalb.hpp"
#include "graph/DisjointSets.hpp"
#include "graph/PixelGraph.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

/**
 * @brief Constroi o nucleo gaussiano 1D normalizado usado na suavizacao separavel.
 *
 * Segue a implementacao de referencia dos autores: o suporte do filtro e
 * truncado em 4 * sigma e os pesos sao normalizados para soma unitaria.
 */
std::vector<float> make_gaussian_kernel(double sigma) {
    const int radius = static_cast<int>(std::ceil(4.0 * sigma));
    std::vector<float> kernel(static_cast<size_t>(2 * radius + 1));
    double sum = 0.0;
    for (int i = -radius; i <= radius; ++i) {
        const double value = std::exp(-0.5 * (i / sigma) * (i / sigma));
        kernel[static_cast<size_t>(i + radius)] = static_cast<float>(value);
        sum += value;
    }
    for (float& value : kernel) {
        value = static_cast<float>(value / sum);
    }
    return kernel;
}

/**
 * @brief Aplica suavizacao gaussiana 2D separavel (horizontal e depois vertical).
 *
 * Conforme Felzenszwalb e Huttenlocher (2004), a imagem e suavizada com um filtro
 * gaussiano de desvio padrao sigma (0.8 nos experimentos do artigo) antes da
 * construcao do grafo, para remover artefatos de digitalizacao. Cada canal e
 * filtrado independentemente e o resultado e mantido em ponto flutuante, sem
 * re-quantizacao para 8 bits. Nas bordas, replica-se o pixel mais proximo.
 *
 * @return Intensidades intercaladas: out[(y * width + x) * channels + c].
 */
std::vector<float> gaussian_smooth(const Image& image, double sigma) {
    const int w = image.width;
    const int h = image.height;
    const int nch = image.channels;
    const size_t total = static_cast<size_t>(w) * h * nch;

    std::vector<float> src(total);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < nch; ++c) {
                src[(static_cast<size_t>(y) * w + x) * nch + c] =
                    static_cast<float>(image.at(x, y, c));
            }
        }
    }
    if (sigma <= 0.0) {
        return src;
    }

    const std::vector<float> kernel = make_gaussian_kernel(sigma);
    const int radius = static_cast<int>(kernel.size() / 2);
    std::vector<float> tmp(total);
    std::vector<float> dst(total);

    // Passada horizontal
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < nch; ++c) {
                double acc = 0.0;
                for (int i = -radius; i <= radius; ++i) {
                    const int nx = std::min(std::max(x + i, 0), w - 1);
                    acc += kernel[static_cast<size_t>(i + radius)] *
                           src[(static_cast<size_t>(y) * w + nx) * nch + c];
                }
                tmp[(static_cast<size_t>(y) * w + x) * nch + c] = static_cast<float>(acc);
            }
        }
    }

    // Passada vertical
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < nch; ++c) {
                double acc = 0.0;
                for (int i = -radius; i <= radius; ++i) {
                    const int ny = std::min(std::max(y + i, 0), h - 1);
                    acc += kernel[static_cast<size_t>(i + radius)] *
                           tmp[(static_cast<size_t>(ny) * w + x) * nch + c];
                }
                dst[(static_cast<size_t>(y) * w + x) * nch + c] = static_cast<float>(acc);
            }
        }
    }
    return dst;
}

/**
 * @brief Extrai um unico canal de um vetor de intensidades intercaladas.
 */
std::vector<float> extract_channel(const std::vector<float>& values,
                                   int num_pixels, int channels, int c) {
    std::vector<float> out(static_cast<size_t>(num_pixels));
    for (int i = 0; i < num_pixels; ++i) {
        out[static_cast<size_t>(i)] = values[static_cast<size_t>(i) * channels + c];
    }
    return out;
}

/**
 * @brief Nucleo do algoritmo de Felzenszwalb-Huttenlocher sobre um grafo ja ordenado.
 *
 * Percorre as arestas em ordem nao-decrescente de peso (estilo Kruskal) e funde
 * C1 e C2 quando w(e) <= MInt(C1, C2) = min(Int(C1) + k/|C1|, Int(C2) + k/|C2|),
 * isto e, quando o predicado D(C1, C2) de evidencia de fronteira e falso.
 */
void segment_graph(const std::vector<Edge>& sorted_edges, double k, DisjointSet& dsu,
                   int num_vertices) {
    // Int(C) inicial: componentes unitarios possuem diferenca interna nula
    std::vector<double> internal_diff(static_cast<size_t>(num_vertices), 0.0);

    for (const Edge& edge : sorted_edges) {
        const int cu = dsu.find(edge.u);
        const int cv = dsu.find(edge.v);
        if (cu == cv) {
            continue;
        }

        const double tau_u = k / static_cast<double>(dsu.component_size(cu));
        const double tau_v = k / static_cast<double>(dsu.component_size(cv));
        const double m_int = std::min(internal_diff[cu] + tau_u,
                                      internal_diff[cv] + tau_v);

        if (edge.weight <= m_int) {
            dsu.unite(cu, cv);
            // Como as arestas estao ordenadas, w(e) e o maior peso da MST do novo componente
            internal_diff[dsu.find(cu)] = edge.weight;
        }
    }
}

/**
 * @brief Pos-processamento: funde componentes adjacentes menores que min_size,
 * percorrendo as arestas em ordem crescente de peso (implementacao dos autores).
 */
void merge_small_components(const std::vector<Edge>& sorted_edges, int min_size,
                            DisjointSet& dsu) {
    if (min_size <= 1) {
        return;
    }
    for (const Edge& edge : sorted_edges) {
        const int ru = dsu.find(edge.u);
        const int rv = dsu.find(edge.v);
        if (ru == rv) {
            continue;
        }
        if (dsu.component_size(ru) < min_size || dsu.component_size(rv) < min_size) {
            dsu.unite(ru, rv);
        }
    }
}

/**
 * @brief Compacta rotulos de componentes para inteiros sequenciais 0..K-1 em O(V),
 * preservando exatamente a ordem de primeira aparicao na imagem.
 */
std::pair<std::vector<int>, int> renumber_labels(const std::vector<int>& labels) {
    const size_t n = labels.size();
    std::vector<int> remapped(n, -1);
    std::vector<int> root_to_seq(n, -1);
    int next_label = 0;

    for (size_t i = 0; i < n; ++i) {
        const int label = labels[i];
        int seq = -1;
        if (label >= 0 && static_cast<size_t>(label) < n) {
            seq = root_to_seq[static_cast<size_t>(label)];
            if (seq < 0) {
                seq = next_label++;
                root_to_seq[static_cast<size_t>(label)] = seq;
            }
        }
        remapped[i] = seq;
    }

    return {std::move(remapped), next_label};
}

} // namespace

/**
 * @brief Executa o algoritmo de segmentacao baseado em grafos de Felzenszwalb-Huttenlocher.
 *
 * Etapas (Secao 4 do artigo, grafos em grade):
 * 1. Suavizacao gaussiana 2D (sigma) de cada canal.
 * 2. Construcao do grafo em grade com w(p, q) = |I(p) - I(q)| e ordenacao das arestas.
 * 3. Fusao gulosa estilo Kruskal pelo predicado D(C1, C2).
 * 4. Imagens coloridas: o algoritmo e executado uma vez para cada plano de cor
 *    (R, G e B) e as tres particoes sao intersectadas -- dois pixels vizinhos
 *    ficam na mesma regiao somente se estiverem juntos nas tres segmentacoes.
 * 5. Pos-processamento: fusao de componentes com tamanho < min_size.
 * 6. Renumeracao sequencial e colorizacao.
 */
SegmentationResult felzenszwalb_segment(const Image& image,
                                         const FelzenszwalbParams& params) {
    auto t_start = std::chrono::high_resolution_clock::now();

    if (params.connectivity != 4 && params.connectivity != 8) {
        throw std::invalid_argument("Felzenszwalb: connectivity deve ser 4 ou 8");
    }
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("Felzenszwalb requer 1 ou 3 canais");
    }
    if (params.k < 0.0) {
        throw std::invalid_argument("Felzenszwalb: k nao pode ser negativo");
    }

    const int width = image.width;
    const int height = image.height;
    const int num_pixels = width * height;
    const Connectivity conn = (params.connectivity == 4)
                                  ? Connectivity::FOUR
                                  : Connectivity::EIGHT;

    // 1. Pre-processamento: suavizacao gaussiana 2D em ponto flutuante
    const std::vector<float> smoothed = gaussian_smooth(image, params.sigma);

    DisjointSet final_dsu(num_pixels);
    std::vector<Edge> postprocess_edges;

    if (image.channels == 1) {
        // 2-3. Grafo em grade com w = |I(p) - I(q)| e fusao gulosa adaptativa
        ImageGraph graph(smoothed, width, height, 1, conn);
        graph.sort_edges();
        segment_graph(graph.edges, params.k, final_dsu, num_pixels);
        postprocess_edges = std::move(graph.edges);
    } else {
        // 4. Uma segmentacao independente por plano de cor (R, G, B)
        std::vector<std::vector<int>> channel_labels(3);
        std::vector<Edge> grid_edges;
        for (int c = 0; c < 3; ++c) {
            ImageGraph graph(extract_channel(smoothed, num_pixels, 3, c),
                             width, height, 1, conn);
            graph.sort_edges();
            DisjointSet dsu(num_pixels);
            segment_graph(graph.edges, params.k, dsu, num_pixels);

            channel_labels[c].resize(static_cast<size_t>(num_pixels));
            for (int i = 0; i < num_pixels; ++i) {
                channel_labels[c][static_cast<size_t>(i)] = dsu.find(i);
            }
            if (c == 0) {
                grid_edges = std::move(graph.edges);
            }
        }

        // Intersecao: vizinhos unidos apenas se estiverem juntos nos tres planos
        for (const Edge& edge : grid_edges) {
            const size_t u = static_cast<size_t>(edge.u);
            const size_t v = static_cast<size_t>(edge.v);
            if (channel_labels[0][u] == channel_labels[0][v] &&
                channel_labels[1][u] == channel_labels[1][v] &&
                channel_labels[2][u] == channel_labels[2][v]) {
                final_dsu.unite(edge.u, edge.v);
            }
        }

        // Pos-processamento ordenado pela distancia de cor Euclidiana entre vizinhos
        ImageGraph color_graph(smoothed, width, height, 3, conn);
        color_graph.sort_edges();
        postprocess_edges = std::move(color_graph.edges);
    }

    // 5. Pos-processamento: elimina componentes menores que min_size
    merge_small_components(postprocess_edges, params.min_size, final_dsu);

    // 6. Extracao, compactacao dos rotulos e geracao da imagem de saida
    std::vector<int> labels(static_cast<size_t>(num_pixels));
    for (int i = 0; i < num_pixels; ++i) {
        labels[static_cast<size_t>(i)] = final_dsu.find(i);
    }
    auto [remapped_labels, num_segments] = renumber_labels(labels);
    labels = std::move(remapped_labels);

    SegmentationResult result;
    result.num_segments = (num_segments == 0) ? 1 : num_segments;
    result.segmentation_image = colorize_segmentation(labels, width, height);

    auto t_end = std::chrono::high_resolution_clock::now();
    result.elapsed_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    return result;
}
