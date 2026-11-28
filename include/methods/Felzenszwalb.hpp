#ifndef FELZENSZWALB_HPP
#define FELZENSZWALB_HPP

#include "image/ImageBuffer.hpp"
#include "methods/SegmentationTypes.hpp"

/**
 * @brief Parametros de configuracao do algoritmo de Felzenszwalb-Huttenlocher (2004).
 */
struct FelzenszwalbParams {
    double k = 300.0;            ///< Parametro de escala (valores maiores produzem regioes maiores).
    int min_size = 50;           ///< Tamanho minimo (em pixels) permitido apos pos-processamento.
    int connectivity = 8;        ///< Conectividade do grafo (4 ou 8 vizinhos).
    double sigma = 0.5;          ///< Desvio padrao do filtro gaussiano de pre-processamento.
    bool compute_saliency = true;///< Indica se o mapa de saliencia nas fronteiras deve ser gerado.
};

/**
 * @brief Segmenta uma imagem pelo algoritmo guloso baseado em MST de Felzenszwalb-Huttenlocher.
 * @param image Imagem de entrada (1 canal cinza ou 3 canais RGB).
 * @param params Parametros de escala, tamanho minimo, conectividade e suavizacao.
 * @return SegmentationResult com imagem rotulada, contagem de segmentos, saliencia e tempo.
 * @throws std::invalid_argument Se connectivity nao for 4 nem 8.
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
SegmentationResult felzenszwalb_segment(const Image& image,
                                         const FelzenszwalbParams& params);

#endif // FELZENSZWALB_HPP
