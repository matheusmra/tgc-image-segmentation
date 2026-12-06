#ifndef FELZENSZWALB_HPP
#define FELZENSZWALB_HPP

#include "image/ImageBuffer.hpp"
#include "methods/SegmentationTypes.hpp"

/**
 * @brief Parametros de configuracao do algoritmo de Felzenszwalb-Huttenlocher (2004).
 */
struct FelzenszwalbParams {
    double k = 300.0;     ///< Parametro de escala (valores maiores produzem regioes maiores).
    int min_size = 50;    ///< Tamanho minimo (em pixels) permitido apos pos-processamento.
    int connectivity = 8; ///< Conectividade do grafo (4 ou 8 vizinhos).
    double sigma = 0.8;   ///< Desvio padrao da suavizacao gaussiana (0.8 no artigo original).
};

/**
 * @brief Segmenta uma imagem pelo algoritmo guloso baseado em MST de Felzenszwalb-Huttenlocher.
 *
 * Em imagens RGB, executa o algoritmo em cada plano de cor e intersecta as tres
 * particoes, como descrito na Secao 4 do artigo original.
 *
 * @param image Imagem de entrada (1 canal cinza ou 3 canais RGB).
 * @param params Parametros de escala, tamanho minimo, conectividade e suavizacao.
 * @return SegmentationResult com imagem rotulada, contagem de segmentos e tempo.
 * @throws std::invalid_argument Se connectivity nao for 4 nem 8 ou k for negativo.
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
SegmentationResult felzenszwalb_segment(const Image& image,
                                         const FelzenszwalbParams& params);

#endif // FELZENSZWALB_HPP
