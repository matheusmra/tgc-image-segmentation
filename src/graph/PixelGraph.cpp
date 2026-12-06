#include "graph/PixelGraph.hpp"
#include "graph/DisjointSets.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

ImageGraph::ImageGraph()
    : num_vertices(0), width(0), height(0) {}

/**
 * @brief Converte a imagem de 8 bits para ponto flutuante e constroi as arestas.
 */
ImageGraph::ImageGraph(const Image& image, Connectivity conn)
    : num_vertices(image.width * image.height),
      width(image.width),
      height(image.height) {
    if (image.channels != 1 && image.channels != 3) {
        throw std::invalid_argument("ImageGraph requer 1 ou 3 canais");
    }
    if (width <= 0 || height <= 0) {
        return;
    }

    std::vector<float> values(static_cast<size_t>(num_vertices) * image.channels);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            for (int c = 0; c < image.channels; ++c) {
                values[(static_cast<size_t>(y) * width + x) * image.channels + c] =
                    static_cast<float>(image.at(x, y, c));
            }
        }
    }
    build_edges(values, image.channels, conn);
}

/**
 * @brief Constroi o grafo diretamente a partir de intensidades em ponto flutuante.
 */
ImageGraph::ImageGraph(const std::vector<float>& values, int width_, int height_,
                       int channels, Connectivity conn)
    : num_vertices(width_ * height_),
      width(width_),
      height(height_) {
    if (channels != 1 && channels != 3) {
        throw std::invalid_argument("ImageGraph requer 1 ou 3 canais");
    }
    if (width <= 0 || height <= 0) {
        return;
    }
    if (values.size() != static_cast<size_t>(num_vertices) * channels) {
        throw std::invalid_argument("ImageGraph: tamanho do vetor de intensidades incompativel");
    }
    build_edges(values, channels, conn);
}

/**
 * @brief Percorre cada pixel inserindo apenas arestas "a frente" (direita, baixo e
 * diagonais inferiores) para evitar duplicacao, com peso igual a distancia de cor.
 */
void ImageGraph::build_edges(const std::vector<float>& values, int channels,
                             Connectivity conn) {
    size_t expected_edges =
        static_cast<size_t>(width) * (height - 1) +
        static_cast<size_t>(height) * (width - 1);
    if (conn == Connectivity::EIGHT) {
        expected_edges += 2 * static_cast<size_t>(width - 1) * (height - 1);
    }
    edges.clear();
    edges.reserve(expected_edges);

    // Dissimilaridade: |I(p) - I(q)| (cinza) ou ||I(p) - I(q)||_2 (RGB)
    auto weight = [&](int p, int q) {
        const size_t bp = static_cast<size_t>(p) * channels;
        const size_t bq = static_cast<size_t>(q) * channels;
        double sum = 0.0;
        for (int c = 0; c < channels; ++c) {
            const double d = static_cast<double>(values[bp + c]) -
                             static_cast<double>(values[bq + c]);
            sum += d * d;
        }
        return std::sqrt(sum);
    };

    auto add = [&](int p, int q) {
        edges.emplace_back(p, q, weight(p, q));
    };

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int p = pixel_to_id(x, y);
            if (x + 1 < width) {
                add(p, pixel_to_id(x + 1, y));
            }
            if (y + 1 < height) {
                add(p, pixel_to_id(x, y + 1));
            }
            if (conn == Connectivity::EIGHT && y + 1 < height) {
                if (x + 1 < width) {
                    add(p, pixel_to_id(x + 1, y + 1));
                }
                if (x - 1 >= 0) {
                    add(p, pixel_to_id(x - 1, y + 1));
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
    // Ordenacao estavel: empates preservam a ordem de varredura (deterministico)
    std::stable_sort(edges.begin(), edges.end());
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
    std::stable_sort(edges.begin(), edges.end());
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
