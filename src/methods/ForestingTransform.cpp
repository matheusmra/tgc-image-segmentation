#include "methods/ForestingTransform.hpp"
#include "image/MorphologicalGradient.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

/** @brief Estado de processamento de cada vertice durante a propagacao da IFT. */
enum class NodeState {
    UNVISITED, ///< Vertice ainda nao extraido em definitivo da fila de prioridade.
    SETTLED    ///< Vertice cujo custo otimo de caminho ja foi consolidado.
};

/** @brief Entrada na fila de prioridade minima (min-heap) da IFT. */
struct QueueNode {
    double cost;        ///< Custo acumulado do caminho ate o vertice.
    unsigned long seq;  ///< Ordem de insercao, usada no desempate FIFO.
    int node;           ///< Identificador linear do vertice (pixel).

    /**
     * @brief Ordena por custo e, em caso de empate, pela ordem de insercao.
     *
     * Falcao et al. (2004) resolvem empates na fila com politica FIFO: entre
     * vertices de mesmo custo, sai primeiro o que entrou primeiro. Isso faz
     * as frentes de propagacao avancarem de forma equilibrada pelos platos.
     */
    bool operator>(const QueueNode& other) const {
        if (cost != other.cost) {
            return cost > other.cost;
        }
        return seq > other.seq;
    }
};

/**
 * @brief Normaliza os rotulos iniciais das sementes para inteiros contiguos 0..S-1.
 */
std::vector<int> normalize_seed_labels(const std::vector<int>& input,
                                       int width, int height) {
    const int n_pixels = width * height;
    std::vector<int> labels(static_cast<size_t>(n_pixels), -1);
    std::unordered_map<int, int> remap;
    int next = 0;

    for (int i = 0; i < n_pixels; ++i) {
        if (input[i] < 0) continue;
        auto it = remap.find(input[i]);
        if (it == remap.end()) {
            it = remap.emplace(input[i], next++).first;
        }
        labels[i] = it->second;
    }
    return labels;
}

/**
 * @brief Nucleo da Image Foresting Transform (algoritmo tipo Dijkstra com f_max).
 *
 * A partir das sementes com custo 0, propaga o rotulo ao longo de caminhos de
 * menor custo maximo, com peso de arco w(s, t) = G(t) (valor do gradiente no
 * vertice de destino), conforme a transformada de watershed por marcadores
 * descrita por Falcao et al. (2004): custo(t) = max(custo(s), G(t)).
 */
SegmentationResult run_ift_with_gradient(
    const Image& gradient,
    const std::vector<int>& seed_labels,
    int connectivity,
    std::chrono::high_resolution_clock::time_point t_start
) {
    const int width = gradient.width;
    const int height = gradient.height;
    const int n_pixels = width * height;

    std::vector<NodeState> state(static_cast<size_t>(n_pixels), NodeState::UNVISITED);

    // Caso nao haja sementes explicitas, utiliza todos os minimos regionais do gradiente
    const std::vector<int> seeds =
        seed_labels.empty() ? find_regional_minima(gradient, connectivity) : seed_labels;
    std::vector<int> normalized = normalize_seed_labels(seeds, width, height);

    std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<QueueNode>> pq;
    std::vector<double> cost(static_cast<size_t>(n_pixels),
                             std::numeric_limits<double>::infinity());
    std::vector<int> labels(static_cast<size_t>(n_pixels), -1);

    unsigned long next_seq = 0;

    // Inicializa todas as sementes com custo de caminho zero
    for (int i = 0; i < n_pixels; ++i) {
        if (normalized[i] >= 0) {
            labels[i] = normalized[i];
            cost[i] = 0.0;
            pq.push({0.0, next_seq++, i});
        }
    }

    static constexpr int dx[8] = {1, -1, 0, 0, 1, -1, 1, -1};
    static constexpr int dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    const int neighbor_count = (connectivity == 4) ? 4 : 8;

    // Loop principal de relaxamento de caminhos minimos (sem alocacoes por pixel)
    while (!pq.empty()) {
        QueueNode top = pq.top();
        pq.pop();
        const int u = top.node;

        if (state[u] == NodeState::SETTLED) continue;
        state[u] = NodeState::SETTLED;

        const int ux = u % width;
        const int uy = u / width;

        for (int i = 0; i < neighbor_count; ++i) {
            const int nx = ux + dx[i];
            const int ny = uy + dy[i];
            if (nx < 0 || nx >= width || ny < 0 || ny >= height) continue;

            const int v = ny * width + nx;
            if (state[v] == NodeState::SETTLED) continue;

            // Peso do arco (u, v) e o gradiente no vertice de destino: w(u, v) = G(v)
            const double w = static_cast<double>(gradient.at(nx, ny, 0));
            const double new_cost = std::max(cost[u], w);

            if (new_cost < cost[v]) {
                cost[v] = new_cost;
                labels[v] = labels[u];
                pq.push({new_cost, next_seq++, v});
            }
        }
    }

    SegmentationResult result;
    std::unordered_set<int> unique_labels(labels.begin(), labels.end());
    result.num_segments = static_cast<int>(unique_labels.size());
    if (result.num_segments == 0) {
        result.num_segments = 1;
    }

    result.segmentation_image = colorize_segmentation(labels, width, height);

    auto t_end = std::chrono::high_resolution_clock::now();
    result.elapsed_ms =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    return result;
}

/** @brief Valida conectividade e numero de canais da imagem de entrada. */
void validate_ift_inputs(const Image& image, int connectivity) {
    if (connectivity != 4 && connectivity != 8) {
        throw std::invalid_argument("IFT: connectivity deve ser 4 ou 8");
    }
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("IFT requer 1 ou 3 canais");
    }
}

} // namespace

/**
 * @brief Seguindo os passos descritos no artigo executa a IFT: gradiente -> reconstrucao superior -> marcadores -> propagacao.
 */
SegmentationResult ift_segment(const Image& image, const IFTParams& params) {
    auto t_start = std::chrono::high_resolution_clock::now();
    validate_ift_inputs(image, params.connectivity);

    // Reconstrucao superior: cada bacia rasa vira um unico plato, fazendo com que 
    // os minimos regionais restantes (sementes) correspondem a regioes relevantes

    Image gradient = superior_reconstruction(compute_gradient(image),
        params.reconstruction_h,
        params.connectivity);
    if (!params.auto_seeds) {
        return run_ift_with_gradient(gradient, {}, params.connectivity, t_start);
    }

    MarkerParams mp;
    mp.min_region_size = params.min_region_size;
    mp.connectivity = params.connectivity;

    std::vector<int> seeds = generate_markers_from_gradient(gradient, mp);

    // Se o filtro de area descartar todos os minimos, recorre a todos os minimos regionais
    const bool has_seed = std::any_of(seeds.begin(), seeds.end(),
                                      [](int s) { return s >= 0; });
    if (!has_seed) {
        seeds.clear();
    }
    return run_ift_with_gradient(gradient, seeds, params.connectivity, t_start);
}

/**
 * @brief Executa a IFT com mapa de sementes fornecido pelo chamador.
 */
SegmentationResult ift_segment_with_seeds(
    const Image& image,
    const std::vector<int>& seed_labels,
    int connectivity
) {
    auto t_start = std::chrono::high_resolution_clock::now();
    validate_ift_inputs(image, connectivity);

    Image gradient = compute_gradient(image);
    return run_ift_with_gradient(gradient, seed_labels, connectivity, t_start);
}
