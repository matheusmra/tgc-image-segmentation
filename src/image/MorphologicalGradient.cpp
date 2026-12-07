#include "image/MorphologicalGradient.hpp"

#include <algorithm>
#include <functional>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

/** @brief Restringe um inteiro ao intervalo valido de 8 bits [0, 255]. */
uint8_t clamp255(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<uint8_t>(v);
}

} // namespace

/**
 * @brief Calcula o gradiente morfologico usando elemento estruturante 3x3.
 *
 * Em cada pixel (x, y) e em cada canal c, determina o maximo e o minimo na
 * vizinhanca 3x3 e toma max_c(max_v - min_v) como medida de borda local.
 */
Image compute_gradient(const Image& image) {
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("compute_gradient requer 1 ou 3 canais");
    }

    const int w = image.width;
    const int h = image.height;
    const int nch = image.channels;
    Image grad(w, h, 1);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int max_chan_diff = 0;
            for (int c = 0; c < nch; ++c) {
                int minv = 255;
                int maxv = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int nx = x + dx;
                        int ny = y + dy;
                        if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                        int v = image.at(nx, ny, c);
                        if (v < minv) minv = v;
                        if (v > maxv) maxv = v;
                    }
                }
                int diff = maxv - minv;
                if (diff > max_chan_diff) max_chan_diff = diff;
            }
            grad.set(x, y, 0, clamp255(max_chan_diff));
        }
    }

    return grad;
}

/**
 * @brief Reconstrucao superior via IFT (Algoritmo 2 com f_peak e h(t) = I(t) + h).
 *
 * Todos os pixels entram na fila com custo do caminho trivial h(t). Cada pixel
 * extraido s oferece aos vizinhos t o custo max(C(s), I(t)); o handicap de t so
 * e vencido quando existe um caminho cujo pico e menor que I(t) + h, ou seja,
 * quando t pertence a uma bacia rasa (profundidade <= h) que e entao inundada.
 */
Image superior_reconstruction(const Image& image, int h, int connectivity) {
    if (image.channels != 1) {
        throw std::runtime_error("superior_reconstruction requer 1 canal");
    }
    if (connectivity != 4 && connectivity != 8) {
        throw std::invalid_argument("superior_reconstruction: connectivity deve ser 4 ou 8");
    }
    if (h < 0) {
        throw std::invalid_argument("superior_reconstruction: h nao pode ser negativo");
    }
    if (h == 0) {
        return image;
    }

    static constexpr int dxs[8] = {1, -1, 0, 0, 1, -1, 1, -1};
    static constexpr int dys[8] = {0, 0, 1, -1, 1, 1, -1, -1};

    const int w = image.width;
    const int ht = image.height;
    const int n = w * ht;

    std::vector<int> cost(static_cast<size_t>(n));
    std::vector<char> done(static_cast<size_t>(n), 0);

    using Entry = std::pair<int, int>; // (custo, pixel)
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pq;

    for (int i = 0; i < n; ++i) {
        cost[i] = static_cast<int>(image.pixels[static_cast<size_t>(i)]) + h;
        pq.push({cost[i], i});
    }

    while (!pq.empty()) {
        const Entry top = pq.top();
        pq.pop();
        const int s = top.second;
        if (done[s]) continue;
        done[s] = 1;

        const int sx = s % w;
        const int sy = s / w;
        for (int k = 0; k < connectivity; ++k) {
            const int nx = sx + dxs[k];
            const int ny = sy + dys[k];
            if (nx < 0 || nx >= w || ny < 0 || ny >= ht) continue;

            const int t = ny * w + nx;
            if (done[t] || cost[t] <= cost[s]) continue;

            const int offered = std::max(cost[s], static_cast<int>(image.pixels[static_cast<size_t>(t)]));
            if (offered < cost[t]) {
                cost[t] = offered;
                pq.push({offered, t});
            }
        }
    }

    Image out(w, ht, 1);
    for (int i = 0; i < n; ++i) {
        out.pixels[static_cast<size_t>(i)] = clamp255(cost[i]);
    }
    return out;
}

/**
 * @brief Detecta platos de minimo regional por busca em largura (BFS) na adjacencia escolhida.
 */
std::vector<RegionalMinimum> extract_regional_minima(const Image& gradient,
                                                    int connectivity) {
    if (gradient.channels != 1) {
        throw std::runtime_error("extract_regional_minima requer 1 canal");
    }
    if (connectivity != 4 && connectivity != 8) {
        throw std::invalid_argument("extract_regional_minima: connectivity deve ser 4 ou 8");
    }

    static constexpr int dxs[8] = {1, -1, 0, 0, 1, -1, 1, -1};
    static constexpr int dys[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    const int neighbor_count = connectivity;

    const int w = gradient.width;
    const int h = gradient.height;
    std::vector<char> visited(static_cast<size_t>(w) * h, 0);
    std::vector<RegionalMinimum> minima;

    auto id = [w](int x, int y) { return y * w + x; };
    int current_label = 0;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int idx = id(x, y);
            if (visited[idx]) continue;

            int val = gradient.at(x, y, 0);
            std::queue<int> q;
            std::vector<int> comp;

            visited[idx] = 1;
            q.push(idx);
            comp.push_back(idx);
            bool is_min = true;

            // Explora todo o plato conexo de mesmo nivel; se houver qualquer
            // vizinho externo menor, o plato nao e minimo regional.
            while (!q.empty()) {
                int cur = q.front();
                q.pop();

                int cx = cur % w;
                int cy = cur / w;

                for (int k = 0; k < neighbor_count; ++k) {
                    const int nx = cx + dxs[k];
                    const int ny = cy + dys[k];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;

                    const int nidx = id(nx, ny);
                    const int nval = gradient.at(nx, ny, 0);

                    if (nval == val) {
                        if (!visited[nidx]) {
                            visited[nidx] = 1;
                            q.push(nidx);
                            comp.push_back(nidx);
                        }
                    } else if (nval < val) {
                        is_min = false;
                    }
                }
            }

            if (is_min) {
                RegionalMinimum rm;
                rm.label = current_label++;
                rm.level = val;
                rm.pixels = std::move(comp);
                minima.push_back(std::move(rm));
            }
        }
    }

    return minima;
}

/**
 * @brief Converte a lista de minimos regionais em um vetor de rotulos por pixel.
 */
std::vector<int> find_regional_minima(const Image& gradient, int connectivity) {
    auto minima = extract_regional_minima(gradient, connectivity);
    std::vector<int> labels(
        static_cast<size_t>(gradient.width) * gradient.height, -1);

    for (const auto& m : minima) {
        for (int p : m.pixels) {
            labels[p] = m.label;
        }
    }
    return labels;
}

/**
 * @brief Filtra minimos regionais pequenos para reduzir supersegmentacao na IFT.
 */
std::vector<int> generate_markers_from_gradient(const Image& gradient,
                                                const MarkerParams& params) {
    auto minima = extract_regional_minima(gradient, params.connectivity);
    std::vector<int> labels(
        static_cast<size_t>(gradient.width) * gradient.height, -1);

    int current_label = 0;
    for (const auto& m : minima) {
        if (static_cast<int>(m.pixels.size()) < params.min_region_size) {
            continue;
        }
        for (int p : m.pixels) {
            labels[p] = current_label;
        }
        current_label++;
    }
    return labels;
}

/**
 * @brief Calcula o gradiente e gera marcadores automaticos para uma imagem.
 */
std::vector<int> generate_markers(const Image& image,
                                  const MarkerParams& params) {
    Image gradient = compute_gradient(image);
    return generate_markers_from_gradient(gradient, params);
}
