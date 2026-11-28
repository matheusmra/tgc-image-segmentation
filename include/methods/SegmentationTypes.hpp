#ifndef SEGMENTATION_TYPES_HPP
#define SEGMENTATION_TYPES_HPP

#include "image/ImageBuffer.hpp"

/**
 * @brief Identifica uma das tres metodologias de segmentacao baseadas em grafos.
 */
enum class SegmentationMethod {
    FELZENSZWALB_MST,    ///< Felzenszwalb & Huttenlocher (IJCV, 2004) - MST adaptativa.
    COUSTY_HIERARCHICAL, ///< Cousty et al. (JMIV, 2018) - MST hierarquica / BPT / saliencia.
    FALCAO_IFT           ///< Falcao, Stolfi & Lotufo (TPAMI, 2004) - Image Foresting Transform.
};

/**
 * @brief Resultado padronizado retornado por todos os pipelines de segmentacao.
 */
struct SegmentationResult {
    Image segmentation_image; ///< Imagem RGB colorizada com as regioes obtidas.
    int num_segments = 0;     ///< Quantidade total de regioes/componentes na particao.
    double elapsed_ms = 0.0;  ///< Tempo de execucao do algoritmo em milissegundos.
    Image saliency_image;     ///< Mapa de saliencia (1 canal) quando suportado pelo metodo.
};

#endif // SEGMENTATION_TYPES_HPP
