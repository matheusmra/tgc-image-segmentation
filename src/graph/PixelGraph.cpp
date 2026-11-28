#include "graph/PixelGraph.hpp"
#include "graph/DisjointSets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace {

/**
 * @brief Calcula a maior diferenca absoluta de intensidade em 4-vizinhanca (cinza).
 */
double compute_gray_gradient(const Image& image, int x, int y) {
    int center = image.at(x, y, 0);
    int left = (x > 0) ? image.at(x - 1, y, 0) : center;
    int right = (x + 1 < image.width) ? image.at(x + 1, y, 0) : center;
    int up = (y > 0) ? image.at(x, y - 1, 0) : center;
    int down = (y + 1 < image.height) ? image.at(x, y + 1, 0) : center;

    return std::max({
        std::abs(center - left),
        std::abs(center - right),
        std::abs(center - up),
        std::abs(center - down)
    });
}

/**
 * @brief Calcula o gradiente vetorial euclidiano em 4-vizinhanca para imagens RGB.
 */
double compute_rgb_gradient(const Image& image, int x, int y) {
    const int channels = std::min(image.channels, 3);
    std::array<double, 3> center = {
        static_cast<double>(image.at(x, y, 0)),
        static_cast<double>(image.at(x, y, 1)),
        static_cast<double>(image.at(x, y, 2))
    };

    std::array<double, 3> max_diff = {{0.0, 0.0, 0.0}};
    const std::array<int, 4> dx = {{-1, 1, 0, 0}};
    const std::array<int, 4> dy = {{0, 0, -1, 1}};

    for (int i = 0; i < 4; ++i) {
        int nx = x + dx[i];
        int ny = y + dy[i];
        if (nx < 0 || ny < 0 || nx >= image.width || ny >= image.height) {
            continue;
        }
        for (int c = 0; c < channels; ++c) {
            double diff = std::abs(center[c] - static_cast<double>(image.at(nx, ny, c)));
            max_diff[c] = std::max(max_diff[c], diff);
        }
    }

    double grad = 0.0;
    for (int c = 0; c < channels; ++c) {
        grad += max_diff[c] * max_diff[c];
    }
    return std::sqrt(grad);
}

} // namespace

ImageGraph::ImageGraph()
    : num_vertices(0), width(0), height(0) {}

/**
 * @brief Constroi o grafo percorrendo cada pixel e inserindo apenas arestas "a frente"
 * (direita, baixo e diagonais inferiores) para evitar duplicacao.
 */
ImageGraph::ImageGraph(const Image& image, Connectivity conn)
    : num_vertices(image.width * image.height),
      width(image.width),
      height(image.height),
      adj(static_cast<size_t>(num_vertices)) {
    if (image.channels != 1 && image.channels != 3) {
        throw std::invalid_argument("ImageGraph requer 1 ou 3 canais");
    }
    if (width <= 0 || height <= 0) {
        return;
    }

    size_t expected_edges =
        static_cast<size_t>(width) * (height - 1) +
        static_cast<size_t>(height) * (width - 1);
    if (conn == Connectivity::EIGHT) {
        expected_edges += 2 * static_cast<size_t>(width - 1) * (height - 1);
    }
    edges.reserve(expected_edges);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x + 1 < width) {
                double w = compute_weight(image, x, y, x + 1, y);
                add_edge(pixel_to_id(x, y), pixel_to_id(x + 1, y), w);
            }
            if (y + 1 < height) {
                double w = compute_weight(image, x, y, x, y + 1);
                add_edge(pixel_to_id(x, y), pixel_to_id(x, y + 1), w);
            }
            if (conn == Connectivity::EIGHT) {
                if (x + 1 < width && y + 1 < height) {
                    double w = compute_weight(image, x, y, x + 1, y + 1);
                    add_edge(pixel_to_id(x, y), pixel_to_id(x + 1, y + 1), w);
                }
                if (x - 1 >= 0 && y + 1 < height) {
                    double w = compute_weight(image, x, y, x - 1, y + 1);
                    add_edge(pixel_to_id(x, y), pixel_to_id(x - 1, y + 1), w);
                }
            }
        }
    }
}

int ImageGraph::pixel_to_id(int x, int y) const {
    return y * width + x;
}

void ImageGraph::id_to_pixel(int id, int& x, int& y) const {
    x = id % width;
    y = id / width;
}

void ImageGraph::sort_edges() {
    std::sort(edges.begin(), edges.end());
}

void ImageGraph::add_edge(int u, int v, double weight) {
    edges.emplace_back(u, v, weight);
    adj[u].emplace_back(v, weight);
    adj[v].emplace_back(u, weight);
}

/**
 * @brief Calcula a dissimilaridade entre dois pixels adjacentes na mesma escala [0, 255]
 * tanto para tons de cinza quanto para imagens coloridas RGB.
 */
double ImageGraph::compute_weight(const Image& image,
                                  int x1, int y1,
                                  int x2, int y2) {
    if (image.channels == 1) {
        double diff = std::abs(static_cast<double>(image.at(x1, y1, 0)) -
                               static_cast<double>(image.at(x2, y2, 0)));
        double grad = std::max(compute_gray_gradient(image, x1, y1),
                               compute_gray_gradient(image, x2, y2));
        return std::min(255.0, diff * 1.8 + 0.7 * grad);
    }

    double dr = static_cast<double>(image.at(x1, y1, 0)) -
                static_cast<double>(image.at(x2, y2, 0));
    double dg = static_cast<double>(image.at(x1, y1, 1)) -
                static_cast<double>(image.at(x2, y2, 1));
    double db = static_cast<double>(image.at(x1, y1, 2)) -
                static_cast<double>(image.at(x2, y2, 2));
    double color_dist = std::sqrt(dr * dr + dg * dg + db * db);
    double grad = std::max(compute_rgb_gradient(image, x1, y1),
                           compute_rgb_gradient(image, x2, y2));
    return std::min(255.0, color_dist * 1.8 + 0.7 * grad);
}

/**
 * @brief Executa o algoritmo de Kruskal ordenando as arestas e unindo componentes via DSU.
 */
MSTResult kruskal_mst(int num_vertices, std::vector<Edge> edges) {
    MSTResult result;
    result.total_weight = 0.0;

    if (num_vertices <= 1) {
        return result;
    }

    result.mst_edges.reserve(static_cast<size_t>(num_vertices - 1));
    std::sort(edges.begin(), edges.end());
    DisjointSet dsu(num_vertices);

    for (const Edge& edge : edges) {
        // Interrompe assim que a arvore geradora atingir n - 1 arestas
        if (static_cast<int>(result.mst_edges.size()) == num_vertices - 1) {
            break;
        }
        int root_u = dsu.find(edge.u);
        int root_v = dsu.find(edge.v);
        if (root_u != root_v) {
            dsu.unite(root_u, root_v);
            result.mst_edges.push_back(edge);
            result.total_weight += edge.weight;
        }
    }

    return result;
}
