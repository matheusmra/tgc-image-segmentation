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
 * @brief Aplica suavizacao gaussiana horizontal usada como pre-processamento.
 *
 * Reduz ruido de alta frequencia antes da construcao do grafo de pixels,
 * evitando fragmentacao excessiva por pequenas variacoes locais.
 */
Image gaussian_blur(const Image& image, double sigma) {
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("Felzenszwalb requer 1 ou 3 canais");
    }
    if (sigma <= 0.0) {
        return image;
    }

    const int radius = std::max(1, static_cast<int>(std::ceil(2.0 * sigma)));
    const int size = 2 * radius + 1;
    std::vector<double> kernel(size);
    double sum = 0.0;
    for (int i = 0; i < size; ++i) {
        int x = i - radius;
        double value = std::exp(-(x * x) / (2.0 * sigma * sigma));
        kernel[i] = value;
        sum += value;
    }
    for (double& value : kernel) {
        value /= sum;
    }

    Image blurred(image.width, image.height, image.channels);
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            for (int c = 0; c < image.channels; ++c) {
                double acc = 0.0;
                for (int i = 0; i < size; ++i) {
                    int nx = x + (i - radius);
                    if (nx < 0 || nx >= image.width) {
                        continue;
                    }
                    acc += static_cast<double>(image.at(nx, y, c)) * kernel[i];
                }
                blurred.set(x, y, c, static_cast<uint8_t>(std::max(0.0, std::min(255.0, acc))));
            }
        }
    }
    return blurred;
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
        int label = labels[i];
        int seq = -1;
        if (label >= 0 && static_cast<size_t>(label) < n) {
            seq = root_to_seq[label];
            if (seq < 0) {
                seq = next_label++;
                root_to_seq[label] = seq;
            }
        }
        remapped[i] = seq;
    }

    return {std::move(remapped), next_label};
}

/**
 * @brief Constroi mapa de saliencia destacando as arestas de fronteira entre regioes distintas.
 */
Image build_boundary_saliency(const std::vector<int>& labels,
                              int width,
                              int height,
                              const std::vector<Edge>& edges) {
    Image saliency(width, height, 1);
    if (edges.empty()) {
        return saliency;
    }

    double max_weight = 0.0;
    for (const Edge& edge : edges) {
        max_weight = std::max(max_weight, edge.weight);
    }

    std::vector<double> strengths(static_cast<size_t>(width) * height, 0.0);
    for (const Edge& edge : edges) {
        if (labels[edge.u] == labels[edge.v]) {
            continue;
        }
        double strength = (max_weight > 0.0) ? (edge.weight / max_weight) * 255.0 : 0.0;
        strengths[edge.u] = std::max(strengths[edge.u], strength);
        strengths[edge.v] = std::max(strengths[edge.v], strength);
    }

    for (int i = 0; i < width * height; ++i) {
        int value = static_cast<int>(std::round(strengths[i]));
        value = std::max(0, std::min(255, value));
        saliency.set(i % width, i / width, 0, static_cast<uint8_t>(value));
    }
    return saliency;
}

} // namespace

/**
 * @brief Executa o algoritmo de segmentacao baseado em grafos de Felzenszwalb-Huttenlocher.
 *
 * Etapas:
 * 1. Suavizacao gaussiana opcional (sigma).
 * 2. Construcao do grafo de pixels e ordenacao das arestas por peso crescente.
 * 3. Fusao gulosa estilo Kruskal: une C1 e C2 se peso(e) <= min(Int(C1) + k/|C1|, Int(C2) + k/|C2|).
 * 4. Pos-processamento: funde componentes adjacentes com tamanho < min_size.
 * 5. Renumeracao sequencial, mapa de saliencia de fronteiras e colorizacao.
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

    // 1. Pre-processamento e construcao do grafo ordenado
    Image preprocessed = gaussian_blur(image, params.sigma);
    Connectivity conn = (params.connectivity == 4)
                            ? Connectivity::FOUR
                            : Connectivity::EIGHT;
    ImageGraph graph(preprocessed, conn);
    graph.sort_edges();

    // 2. Particionamento guloso por diferenca interna adaptativa
    DisjointSet dsu(graph.num_vertices);
    std::vector<double> internal_diff(graph.num_vertices, 0.0);

    for (const Edge& edge : graph.edges) {
        int cu = dsu.find(edge.u);
        int cv = dsu.find(edge.v);
        if (cu == cv) {
            continue;
        }

        double tau_u = params.k / static_cast<double>(dsu.component_size(cu));
        double tau_v = params.k / static_cast<double>(dsu.component_size(cv));
        double threshold = std::min(internal_diff[cu] + tau_u,
                                    internal_diff[cv] + tau_v);

        if (edge.weight <= threshold) {
            dsu.unite(cu, cv);
            int root = dsu.find(cu);
            // Como as arestas estao ordenadas, edge.weight e o maior peso da MST interna
            internal_diff[root] = edge.weight;
        }
    }

    // 3. Pos-processamento: elimina componentes menores que min_size
    for (const Edge& edge : graph.edges) {
        int ru = dsu.find(edge.u);
        int rv = dsu.find(edge.v);
        if (ru == rv) {
            continue;
        }
        if (dsu.component_size(ru) < params.min_size ||
            dsu.component_size(rv) < params.min_size) {
            dsu.unite(ru, rv);
        }
    }

    // 4. Extracao, compactacao dos rotulos e geracao das imagens de saida
    std::vector<int> labels(graph.num_vertices);
    for (int i = 0; i < graph.num_vertices; ++i) {
        labels[i] = dsu.find(i);
    }

    auto [remapped_labels, num_segments] = renumber_labels(labels);
    labels = std::move(remapped_labels);

    SegmentationResult result;
    result.num_segments = (num_segments == 0) ? 1 : num_segments;

    if (params.compute_saliency) {
        result.saliency_image = build_boundary_saliency(
            labels, image.width, image.height, graph.edges);
    }

    result.segmentation_image =
        colorize_segmentation(labels, image.width, image.height);

    auto t_end = std::chrono::high_resolution_clock::now();
    result.elapsed_ms = std::chrono::duration<double, std::milli>(
                            t_end - t_start)
                            .count();

    return result;
}
