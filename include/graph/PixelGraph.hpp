#ifndef PIXEL_GRAPH_HPP
#define PIXEL_GRAPH_HPP

#include "image/ImageBuffer.hpp"

#include <vector>

/**
 * @brief Aresta nao-direcionada ponderada entre dois pixels do grafo.
 */
struct Edge {
    int u = 0;           ///< Indice do primeiro vertice (pixel).
    int v = 0;           ///< Indice do segundo vertice (pixel).
    double weight = 0.0; ///< Peso de dissimilaridade entre u e v.

    /** @brief Construtor padrao. */
    Edge() = default;

    /**
     * @brief Construtor parametrizado.
     * @param u Vertice de origem.
     * @param v Vertice de destino.
     * @param w Peso da aresta.
     */
    Edge(int u, int v, double w) : u(u), v(v), weight(w) {}

    /** @brief Ordena arestas por peso crescente (utilizado em Kruskal e Felzenszwalb). */
    bool operator<(const Edge& other) const {
        return weight < other.weight;
    }
};

/**
 * @brief Relacao de vizinhanca espacial utilizada na construcao do grafo da imagem.
 */
enum class Connectivity {
    FOUR, ///< 4-vizinhanca (arestas horizontais e verticais).
    EIGHT ///< 8-vizinhanca (inclui as duas direcoes diagonais).
};

/**
 * @brief Grafo nao-direcionado ponderado construido sobre os pixels de uma imagem.
 *
 * Cada pixel (x, y) e mapeado para um vertice id = y * width + x e conectado
 * aos seus vizinhos conforme a conectividade escolhida, sem duplicacao de arestas.
 */
class ImageGraph {
public:
    int num_vertices; ///< Total de vertices (width * height).
    int width;        ///< Largura da imagem associada.
    int height;       ///< Altura da imagem associada.

    std::vector<Edge> edges; ///< Lista unica de arestas (sem duplicacao u-v / v-u).

    /** @brief Construtor padrao (grafo vazio). */
    ImageGraph();

    /**
     * @brief Constroi o grafo ponderado a partir de uma imagem e tipo de conectividade.
     * @param image Imagem de entrada (1 canal cinza ou 3 canais RGB).
     * @param conn Conectividade (FOUR ou EIGHT).
     * @throws std::invalid_argument Se a imagem nao tiver 1 ou 3 canais.
     */
    ImageGraph(const Image& image, Connectivity conn);

    /**
     * @brief Constroi o grafo a partir de intensidades em ponto flutuante.
     *
     * Utilizado quando a imagem passa por pre-processamento (ex.: suavizacao
     * gaussiana) e nao deve ser re-quantizada para 8 bits antes do calculo
     * dos pesos das arestas.
     *
     * @param values Intensidades intercaladas: values[(y * width + x) * channels + c].
     * @param width Largura da imagem.
     * @param height Altura da imagem.
     * @param channels Numero de canais (1 ou 3).
     * @param conn Conectividade (FOUR ou EIGHT).
     * @throws std::invalid_argument Se channels nao for 1 ou 3 ou o tamanho for inconsistente.
     */
    ImageGraph(const std::vector<float>& values, int width, int height,
               int channels, Connectivity conn);

    /**
     * @brief Converte coordenadas (x, y) no identificador linear do vertice.
     * @param x Coluna do pixel.
     * @param y Linha do pixel.
     * @return Id do vertice (y * width + x).
     */
    int pixel_to_id(int x, int y) const;

    /**
     * @brief Converte identificador linear do vertice nas coordenadas (x, y) do pixel.
     * @param id Indice do vertice.
     * @param x Saida da coluna do pixel.
     * @param y Saida da linha do pixel.
     */
    void id_to_pixel(int id, int& x, int& y) const;

    /** @brief Ordena o vetor edges em ordem nao-decrescente de peso. */
    void sort_edges();

private:
    /**
     * @brief Gera todas as arestas da grade com peso de dissimilaridade.
     *
     * O peso segue a definicao dos artigos de Felzenszwalb-Huttenlocher (2004)
     * e Cousty et al. (2018): w(p, q) = |I(p) - I(q)| em niveis de cinza e
     * w(p, q) = ||I(p) - I(q)||_2 (distancia Euclidiana) em imagens RGB.
     * Assim, os pesos variam em [0, 255] (cinza) ou [0, 255 * sqrt(3)] (RGB).
     */
    void build_edges(const std::vector<float>& values, int channels, Connectivity conn);
};

/**
 * @brief Resultado do calculo da Arvore Geradora Minima (MST).
 */
struct MSTResult {
    std::vector<Edge> mst_edges; ///< Arestas selecionadas para compor a MST.
    double total_weight = 0.0;   ///< Soma dos pesos das arestas da MST.
};

/**
 * @brief Calcula a Arvore Geradora Minima (MST) pelo algoritmo de Kruskal em O(E log E).
 * @param num_vertices Numero total de vertices do grafo.
 * @param edges Copia da lista de arestas do grafo.
 * @return MSTResult com as arestas da arvore (ou floresta) e peso total.
 */
MSTResult kruskal_mst(int num_vertices, std::vector<Edge> edges);

#endif // PIXEL_GRAPH_HPP
