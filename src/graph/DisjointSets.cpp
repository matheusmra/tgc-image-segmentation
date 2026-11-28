#include "graph/DisjointSets.hpp"

/**
 * @brief Construtor: cada elemento inicia como raiz de sua propria componente de tamanho 1.
 */
DisjointSet::DisjointSet(int n)
    : parent(n), rank(n, 0), size(n, 1), count(n) {
    for (int i = 0; i < n; ++i) {
        parent[i] = i;
    }
}

/**
 * @brief Busca o representante raiz comprimindo o caminho recursivamente.
 */
int DisjointSet::find(int i) {
    if (parent[i] == i) {
        return i;
    }
    return parent[i] = find(parent[i]);
}

/**
 * @brief Funde duas componentes mantendo a arvore de menor rank sob a maior.
 */
bool DisjointSet::unite(int i, int j) {
    int root_i = find(i);
    int root_j = find(j);
    if (root_i == root_j) {
        return false;
    }

    if (rank[root_i] < rank[root_j]) {
        parent[root_i] = root_j;
        size[root_j] += size[root_i];
    } else {
        parent[root_j] = root_i;
        size[root_i] += size[root_j];
        if (rank[root_i] == rank[root_j]) {
            rank[root_i]++;
        }
    }

    count--;
    return true;
}

/**
 * @brief Retorna o tamanho acumulado na raiz da componente que contem i.
 */
int DisjointSet::component_size(int i) {
    return size[find(i)];
}

/**
 * @brief Retorna o numero total de conjuntos disjuntos restantes.
 */
int DisjointSet::num_components() const {
    return count;
}
