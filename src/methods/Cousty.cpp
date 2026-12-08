#include "methods/Cousty.hpp"
#include "graph/PartitionTree.hpp"
#include "graph/PixelGraph.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include <utility>

/**
 * @brief Executa o pipeline completo de segmentacao hierarquica de Cousty et al.
 *
 * Etapas:
 * 1. Validacao dos parametros e canais da imagem.
 * 2. Construcao do grafo de pixels (4 ou 8 vizinhos).
 * 3. Calculo da Arvore Geradora Minima (MST) com Kruskal.
 * 4. Construcao da Binary Partition Tree (BPT) e tabela de Binary Lifting.
 * 5. Extracao da particao plana por limiar lambda ou por numero exato K de regioes.
 * 6. Geracao opcional do Mapa de Saliencia via consultas LCA na BPT.
 * 7. Colorizacao da particao e contabilizacao do tempo de execucao.
 */
SegmentationResult cousty_segment(const Image& image,
                                  const CoustyParams& params) {
    if (params.connectivity != 4 && params.connectivity != 8) {
        throw std::invalid_argument("Cousty: connectivity deve ser 4 ou 8");
    }
    if (params.target_segments < 0) {
        throw std::invalid_argument("Cousty: target_segments nao pode ser negativo");
    }
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("Cousty requer 1 ou 3 canais");
    }

    auto t_start = std::chrono::high_resolution_clock::now();
    SegmentationResult result;

    // 1. Construcao do grafo ponderado sobre a grade de pixels
    Connectivity conn = (params.connectivity == 4)
                            ? Connectivity::FOUR
                            : Connectivity::EIGHT;
    ImageGraph graph(image, conn);

    // 2. Calculo da Arvore Geradora Minima via Kruskal
    MSTResult mst = kruskal_mst(graph.num_vertices, graph.edges);

    double min_mst_weight = std::numeric_limits<double>::infinity();
    double max_mst_weight = 0.0;
    double sum_mst_weight = 0.0;
    if (params.verbose) {
        for (const Edge& edge : mst.mst_edges) {
            min_mst_weight = std::min(min_mst_weight, edge.weight);
            max_mst_weight = std::max(max_mst_weight, edge.weight);
            sum_mst_weight += edge.weight;
        }
    }

    // 3. Construcao da hierarquia (Binary Partition Tree) a partir da MST
    HierarchicalSegmentation hierarchy;
    hierarchy.build_from_mst(std::move(mst.mst_edges), graph.num_vertices);

    // 4. Corte da hierarquia por numero exato de regioes (K) ou por nivel lambda
    auto labels = (params.target_segments > 0)
                      ? hierarchy.cut_by_num_segments(params.target_segments)
                      : hierarchy.cut_at_level(params.lambda);

    std::unordered_set<int> unique_labels(labels.begin(), labels.end());
    result.num_segments = static_cast<int>(unique_labels.size());

    // 5. Geracao opcional do Mapa de Saliencia via consultas LCA
    if (params.compute_saliency) {
        result.saliency_image = compute_saliency_map(
            hierarchy, graph, image.width, image.height);
    }

    // 6. Geracao da imagem RGB colorizada dos segmentos
    result.segmentation_image = colorize_segmentation(
        labels, image.width, image.height);

    auto t_end = std::chrono::high_resolution_clock::now();
    result.elapsed_ms = std::chrono::duration<double, std::milli>(
                            t_end - t_start)
                            .count();

    if (params.verbose) {
        // std::defaultfloat nao desfaz std::setprecision: guarda a precisao original
        const std::streamsize prev_precision = std::cout.precision();
        const size_t edge_cnt =
            (graph.num_vertices > 0) ? static_cast<size_t>(graph.num_vertices - 1) : 0;
        const double avg_w = (edge_cnt > 0) ? (sum_mst_weight / edge_cnt) : 0.0;
        std::cout << "  [Cousty] MST (min=" << std::fixed << std::setprecision(2)
                  << min_mst_weight << ", max=" << max_mst_weight
                  << ", media=" << avg_w << std::defaultfloat << ")\n";
        std::cout.precision(prev_precision);
        std::cout << "  [Cousty] Dimensoes: " << image.width << "x" << image.height
                  << " (" << image.channels << " ch) | Vizinhanca: " << params.connectivity
                  << " | ";
        if (params.target_segments > 0) {
            std::cout << "K=" << params.target_segments;
        } else {
            std::cout << "lambda=" << params.lambda;
        }
        std::cout << " | Regioes: " << result.num_segments
                  << " | Tempo: " << std::fixed << std::setprecision(2)
                  << result.elapsed_ms << " ms" << std::defaultfloat << std::endl;
        std::cout.precision(prev_precision);
    }

    return result;
}
