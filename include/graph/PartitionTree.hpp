#ifndef PARTITION_TREE_HPP
#define PARTITION_TREE_HPP

#include "graph/PixelGraph.hpp"
#include "image/ImageBuffer.hpp"

#include <vector>

/**
 * @brief No da Binary Partition Tree (BPT / dendrograma de regioes).
 *
 * Nos folha (0 .. n-1) representam pixels individuais.
 * Nos internos (n .. 2n-2) representam a fusao de duas componentes na MST.
 */
struct HierarchyNode {
    int id = -1;              ///< Identificador do no na arvore.
    int left_child = -1;      ///< Filho esquerdo (-1 se folha).
    int right_child = -1;     ///< Filho direito (-1 se folha).
    int parent = -1;          ///< Pai na BPT (-1 se raiz).
    double merge_level = 0.0; ///< Peso da aresta da MST que originou a fusao.
    int size = 1;             ///< Quantidade total de pixels na subarvore.

    /** @brief Construtor padrao (cria folha unitaria). */
    HierarchyNode() = default;

    /**
     * @brief Construtor de no interno da BPT.
     * @param id Identificador do novo no.
     * @param left Id do filho esquerdo.
     * @param right Id do filho direito.
     * @param level Nivel de fusao (peso da aresta MST).
     * @param sz Soma dos tamanhos das duas subarvores filhas.
     */
    HierarchyNode(int id, int left, int right, double level, int sz)
        : id(id), left_child(left), right_child(right), parent(-1),
          merge_level(level), size(sz) {}

    /** @brief Indica se o no e uma folha (pixel individual). */
    bool is_leaf() const { return left_child == -1 && right_child == -1; }
};

/**
 * @brief Segmentacao hierarquica baseada em Binary Partition Tree (Cousty et al., 2018).
 *
 * Constroi o dendrograma a partir da MST e suporta cortes horizontais em escala
 * lambda, cortes por quantidade exata de regioes K e consultas de LCA em O(log V).
 */
class HierarchicalSegmentation {
public:
    std::vector<HierarchyNode> nodes; ///< Nos da BPT (folhas + nos internos).
    int root = -1;                    ///< Identificador do no raiz.

    /** @brief Construtor padrao. */
    HierarchicalSegmentation();

    /**
     * @brief Constroi a BPT e pre-computa a tabela de Binary Lifting a partir da MST.
     * @param mst_edges Arestas da Arvore Geradora Minima.
     * @param num_vertices Numero total de vertices (pixels).
     */
    void build_from_mst(std::vector<Edge> mst_edges, int num_vertices);

    /**
     * @brief Extrai a particao plana no nivel lambda (zonas quase-planas).
     *
     * Une todos os vertices conectados por arestas da MST com peso <= lambda.
     *
     * @param lambda Limiar de corte na escala dos pesos da MST.
     * @return Vetor de rotulos por pixel (tamanho = numero de folhas).
     */
    std::vector<int> cut_at_level(double lambda) const;

    /**
     * @brief Extrai uma particao com exatamente k segmentos a partir da MST.
     *
     * Equivale a remover as k - 1 arestas de maior peso da MST (limitado ao
     * intervalo [1, num_folhas] em grafos conexos).
     *
     * @param k Numero desejado de regioes (>= 1).
     * @return Vetor de rotulos por pixel (tamanho = numero de folhas).
     * @throws std::invalid_argument Se k < 1.
     */
    std::vector<int> cut_by_num_segments(int k) const;

    /**
     * @brief Conta quantos segmentos resultam do corte horizontal no nivel lambda.
     * @param lambda Nivel de corte.
     * @return Numero de componentes conexas apos aplicar o limiar.
     */
    int num_segments_at_level(double lambda) const;

    /**
     * @brief Encontra o menor ancestral comum (LCA) entre dois nos da BPT em O(log V).
     * @param u Primeiro no (tipicamente um pixel).
     * @param v Segundo no (tipicamente um pixel).
     * @return Identificador do LCA na hierarquia.
     * @throws std::out_of_range Se u ou v estiverem fora do intervalo valido.
     */
    int lca(int u, int v) const;

private:
    int num_leaves_ = 0;          ///< Quantidade de nos folha (pixels).
    int log_levels_ = 0;          ///< Quantidade de potencias de 2 no Binary Lifting.
    std::vector<Edge> mst_edges_; ///< Arestas da MST ordenadas por peso crescente.
    std::vector<int> depth;       ///< Profundidade de cada no a partir da raiz.
    std::vector<int> up_;         ///< Tabela contigua [no * log_levels_ + j] de ancestrais.

    /** @brief Acessa o (2^level)-esimo ancestral do no na tabela contigua. */
    int up_at(int node, int level) const;
};

/**
 * @brief Gera o Mapa de Saliencia (ultrametric contour / saliency map) da hierarquia.
 *
 * Para cada aresta (u, v) do grafo original da imagem, consulta o nivel de fusao
 * do LCA(u, v) na BPT, acumula o valor maximo nos pixels de fronteira e normaliza
 * a imagem resultante para o intervalo [0, 255].
 *
 * @param hierarchy Hierarquia BPT previamente construida.
 * @param graph Grafo original da imagem contendo todas as arestas.
 * @param width Largura da imagem.
 * @param height Altura da imagem.
 * @return Imagem em tons de cinza (1 canal) com as saliencias normalizadas.
 */
Image compute_saliency_map(const HierarchicalSegmentation& hierarchy,
                           const ImageGraph& graph,
                           int width, int height);

#endif // PARTITION_TREE_HPP
