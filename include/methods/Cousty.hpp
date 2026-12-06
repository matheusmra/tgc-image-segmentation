#ifndef COUSTY_HPP
#define COUSTY_HPP

#include "image/ImageBuffer.hpp"
#include "methods/SegmentationTypes.hpp"

/**
 * @brief Parametros do pipeline hierarquico de Cousty et al. (2018).
 */
struct CoustyParams {
    double lambda = 30.0;         ///< Nivel de corte na hierarquia (pesos em [0, 255] cinza ou [0, 441] RGB).
    int connectivity = 8;         ///< Conectividade do grafo (4 ou 8 vizinhos).
    bool compute_saliency = true; ///< Indica se o mapa de saliencia ultrametrico deve ser gerado.
    bool verbose = true;          ///< Controla impressao de estatisticas da MST e execucao.
    int target_segments = 0;      ///< Se > 0, corta a MST para obter exatamente K regioes em vez de usar lambda.
};

/**
 * @brief Segmenta uma imagem usando a abordagem hierarquica de Cousty (MST + BPT + QFZ).
 * @param image Imagem de entrada (1 canal cinza ou 3 canais RGB).
 * @param params Parametros de corte, conectividade e saliencia.
 * @return SegmentationResult com particao colorizada, saliencia, contagem de regioes e tempo.
 * @throws std::invalid_argument Se connectivity nao for 4/8 ou target_segments < 0.
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
SegmentationResult cousty_segment(const Image& image, const CoustyParams& params);

#endif // COUSTY_HPP
