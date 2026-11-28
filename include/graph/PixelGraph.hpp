#ifndef PIXEL_GRAPH_HPP
#define PIXEL_GRAPH_HPP

#include "image/ImageBuffer.hpp"

#include <utility>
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

    std::vector<Edge> edges;                              ///< Lista unica de arestas.
    std::vector<std::vector<std::pair<int, double>>> adj; ///< Lista de adjacencia simetrica.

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
    /** @brief Registra uma aresta nao-direcionada na lista global e na adjacencia. */
    void add_edge(int u, int v, double weight);

    /**
     * @brief Calcula o peso da aresta entre os pixels (x1, y1) e (x2, y2).
     *
     * Combina diferenca direta de cor/intensidade com o gradiente local maximo:
     * peso = min(255.0, 1.8 * dist(p1, p2) + 0.7 * max(grad(p1), grad(p2))).
     *
     * @param image Imagem de referencia.
     * @param x1 Coluna do primeiro pixel.
     * @param y1 Linha do primeiro pixel.
     * @param x2 Coluna do segundo pixel.
     * @param y2 Linha do segundo pixel.
     * @return Peso no intervalo [0.0, 255.0].
     */
    static double compute_weight(const Image& image, int x1, int y1,
                                 int x2, int y2);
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
