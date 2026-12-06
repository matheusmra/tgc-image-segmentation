#include "graph/PartitionTree.hpp"
#include "graph/DisjointSets.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

HierarchicalSegmentation::HierarchicalSegmentation() = default;

int HierarchicalSegmentation::up_at(int node, int level) const {
    return up_[static_cast<size_t>(node) * log_levels_ + level];
}

/**
 * @brief Constroi a BPT processando as arestas da MST em ordem crescente de peso
 * e pre-computa profundidades e saltos binarios para consultas LCA rapidas.
 */
void HierarchicalSegmentation::build_from_mst(std::vector<Edge> mst_edges,
                                              int num_vertices) {
    if (num_vertices <= 0) {
        nodes.clear();
        mst_edges_.clear();
        depth.clear();
        up_.clear();
        root = -1;
        num_leaves_ = 0;
        log_levels_ = 0;
        return;
    }

    num_leaves_ = num_vertices;
    const int n = num_vertices;
    mst_edges_ = std::move(mst_edges);
    std::stable_sort(mst_edges_.begin(), mst_edges_.end());

    // Uma BPT sobre n pixels possui n folhas e ate n - 1 nos internos
    nodes.clear();
    nodes.reserve(static_cast<size_t>(2 * n - 1));

    for (int i = 0; i < n; ++i) {
        HierarchyNode leaf;
        leaf.id = i;
        nodes.push_back(leaf);
    }

    DisjointSet dsu(n);
    std::vector<int> node_of_component(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        node_of_component[i] = i;
    }

    // Cada aresta da MST une duas subarvores em um novo no interno
    int next_id = n;
    for (const Edge& edge : mst_edges_) {
        int cu = dsu.find(edge.u);
        int cv = dsu.find(edge.v);
        if (cu == cv) {
            continue;
        }

        int left_id = node_of_component[cu];
        int right_id = node_of_component[cv];
        int new_size = dsu.component_size(cu) + dsu.component_size(cv);

        nodes.emplace_back(next_id, left_id, right_id, edge.weight, new_size);
        nodes[left_id].parent = next_id;
        nodes[right_id].parent = next_id;

        dsu.unite(cu, cv);
        node_of_component[dsu.find(edge.u)] = next_id;
        ++next_id;
    }

    root = next_id - 1;
    const int total_nodes = next_id;
    log_levels_ = 1;
    while ((1 << log_levels_) <= total_nodes) {
        ++log_levels_;
    }

    depth.assign(static_cast<size_t>(total_nodes), 0);
    up_.assign(static_cast<size_t>(total_nodes) * log_levels_, 0);

    // Como os nos internos recebem indices maiores que seus filhos, iterar de
    // cima para baixo garante que o pai ja esteja inicializado antes dos filhos.
    for (int i = total_nodes - 1; i >= 0; --i) {
        int p = nodes[i].parent;
        size_t row = static_cast<size_t>(i) * log_levels_;
        if (p == -1) {
            depth[i] = 0;
            for (int j = 0; j < log_levels_; ++j) {
                up_[row + j] = i;
            }
        } else {
            depth[i] = depth[p] + 1;
            up_[row] = p;
            for (int j = 1; j < log_levels_; ++j) {
                int mid = up_[row + (j - 1)];
                up_[row + j] = up_[static_cast<size_t>(mid) * log_levels_ + (j - 1)];
            }
        }
    }
}

/**
 * @brief Corta a hierarquia fundindo apenas arestas da MST com peso <= lambda.
 */
std::vector<int> HierarchicalSegmentation::cut_at_level(double lambda) const {
    std::vector<int> labels(static_cast<size_t>(num_leaves_), -1);
    if (num_leaves_ <= 0) {
        return labels;
    }

    DisjointSet dsu(num_leaves_);
    for (const Edge& edge : mst_edges_) {
        if (edge.weight <= lambda) {
            dsu.unite(edge.u, edge.v);
        }
    }

    for (int i = 0; i < num_leaves_; ++i) {
        labels[i] = dsu.find(i);
    }
    return labels;
}

/**
 * @brief Funde as arestas mais leves da MST ate restarem exatamente k componentes.
 */
std::vector<int> HierarchicalSegmentation::cut_by_num_segments(int k) const {
    if (k < 1) {
        throw std::invalid_argument("cut_by_num_segments: k deve ser >= 1");
    }

    std::vector<int> labels(static_cast<size_t>(num_leaves_), -1);
    if (num_leaves_ <= 0) {
        return labels;
    }

    DisjointSet dsu(num_leaves_);
    for (const Edge& edge : mst_edges_) {
        if (dsu.num_components() <= k) {
            break;
        }
        dsu.unite(edge.u, edge.v);
    }

    for (int i = 0; i < num_leaves_; ++i) {
        labels[i] = dsu.find(i);
    }
    return labels;
}

/**
 * @brief Retorna a quantidade de componentes geradas pelo corte no nivel lambda.
 */
int HierarchicalSegmentation::num_segments_at_level(double lambda) const {
    if (num_leaves_ <= 0) {
        return 0;
    }

    DisjointSet dsu(num_leaves_);
    for (const Edge& edge : mst_edges_) {
        if (edge.weight <= lambda) {
            dsu.unite(edge.u, edge.v);
        }
    }
    return dsu.num_components();
}

/**
 * @brief Consulta o LCA de dois nos igualando profundidades e subindo por potencias de 2.
 */
int HierarchicalSegmentation::lca(int u, int v) const {
    const int total_nodes = static_cast<int>(nodes.size());
    if (u < 0 || u >= total_nodes || v < 0 || v >= total_nodes) {
        throw std::out_of_range("HierarchicalSegmentation::lca fora dos limites");
    }

    if (u == v) return u;
    if (depth[u] < depth[v]) {
        std::swap(u, v);
    }

    for (int j = log_levels_ - 1; j >= 0; --j) {
        if (depth[u] - (1 << j) >= depth[v]) {
            u = up_at(u, j);
        }
    }
    if (u == v) return u;

    for (int j = log_levels_ - 1; j >= 0; --j) {
        int next_u = up_at(u, j);
        int next_v = up_at(v, j);
        if (next_u != next_v) {
            u = next_u;
            v = next_v;
        }
    }
    return up_at(u, 0);
}

/**
 * @brief Projeta os niveis ultrametricos de fusao (LCA) sobre os pixels de fronteira.
 */
Image compute_saliency_map(const HierarchicalSegmentation& hierarchy,
                           const ImageGraph& graph,
                           int width, int height) {
    if (width <= 0 || height <= 0 || hierarchy.nodes.empty()) {
        return Image(std::max(0, width), std::max(0, height), 1);
    }

    std::vector<double> saliency(static_cast<size_t>(width) * height, 0.0);
    double max_saliency = 0.0;

    for (const Edge& edge : graph.edges) {
        const int u = edge.u;
        const int v = edge.v;
        const int lca_node = hierarchy.lca(u, v);
        const double sal = hierarchy.nodes[lca_node].merge_level;

        const int ux = u % width;
        const int uy = u / width;
        const int vx = v % width;
        const int vy = v / width;

        // Arestas horizontais marcam o pixel a direita; verticais marcam o de baixo;
        // diagonais propagam a saliencia maxima para ambos os extremos.
        if (uy == vy) {
            int idx = uy * width + std::max(ux, vx);
            saliency[idx] = std::max(saliency[idx], sal);
        } else if (ux == vx) {
            int idx = std::max(uy, vy) * width + ux;
            saliency[idx] = std::max(saliency[idx], sal);
        } else {
            int idx_v = vy * width + vx;
            int idx_u = uy * width + ux;
            saliency[idx_v] = std::max(saliency[idx_v], sal);
            saliency[idx_u] = std::max(saliency[idx_u], sal);
        }

        max_saliency = std::max(max_saliency, sal);
    }

    Image result(width, height, 1);
    if (max_saliency > 0.0) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int idx = y * width + x;
                uint8_t val = static_cast<uint8_t>(
                    std::round(saliency[idx] / max_saliency * 255.0));
                result.set(x, y, 0, val);
            }
        }
    }
    return result;
}
