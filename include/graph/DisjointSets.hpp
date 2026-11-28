#ifndef DISJOINT_SETS_HPP
#define DISJOINT_SETS_HPP

#include <vector>

/**
 * @brief Estrutura Union-Find (Disjoint Set Union) com Path Compression e Union by Rank.
 *
 * Mantem o particionamento dinamico dos vertices com custo amortizado O(alpha(V))
 * por operacao, usada em Kruskal, Felzenszwalb e nos cortes da hierarquia de Cousty.
 */
class DisjointSet {
public:
    /**
     * @brief Inicializa n conjuntos unitarios disjuntos (0 .. n-1).
     * @param n Numero total de elementos.
     */
    explicit DisjointSet(int n);

    /**
     * @brief Encontra o representante (raiz) do conjunto de i aplicando Path Compression.
     * @param i Elemento consultado.
     * @return Identificador do representante do conjunto.
     */
    int find(int i);

    /**
     * @brief Une os conjuntos que contem i e j usando Union by Rank.
     * @param i Primeiro elemento.
     * @param j Segundo elemento.
     * @return true se pertenciam a componentes distintas e foram unidas; false caso contrario.
     */
    bool unite(int i, int j);

    /**
     * @brief Retorna a quantidade de elementos na componente de i.
     * @param i Elemento cuja componente sera consultada.
     * @return Tamanho (em pixels) da componente conexa.
     */
    int component_size(int i);

    /**
     * @brief Retorna o numero atual de componentes disjuntas ativas.
     * @return Contagem de componentes.
     */
    int num_components() const;

private:
    std::vector<int> parent; ///< parent[i] guarda o pai de i na floresta.
    std::vector<int> rank;   ///< Limite superior da altura da subarvore enraizada em i.
    std::vector<int> size;   ///< Quantidade de elementos na componente quando i e raiz.
    int count;               ///< Total corrente de componentes independentes.
};

#endif // DISJOINT_SETS_HPP
