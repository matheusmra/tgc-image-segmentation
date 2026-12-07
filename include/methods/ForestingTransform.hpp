#ifndef FORESTING_TRANSFORM_HPP
#define FORESTING_TRANSFORM_HPP

#include "image/ImageBuffer.hpp"
#include "methods/SegmentationTypes.hpp"

#include <vector>

/**
 * @brief Parametros da Transformada Imagem-Floresta (IFT) baseada em gradiente.
 */
struct IFTParams {
    int connectivity = 4;    ///< Relacao de adjacencia do grafo (4 ou 8 vizinhos).
    bool auto_seeds = true;  ///< Se true, filtra marcadores por area minima; se false, usa todos os minimos regionais.
    int min_region_size = 5; ///< Area minima (pixels) de um minimo regional para virar semente.
    int reconstruction_h = 10; ///< Altura h da reconstrucao superior do gradiente (bacias com profundidade <= h sao preenchidas); 0 desativa.
};

/**
 * @brief Segmenta uma imagem pela Image Foresting Transform (Falcao et al., 2004).
 *
 * Modela a segmentacao como problema de caminho minimo com funcao de custo suave
 * f_max (custo do caminho = maior peso de aresta ao longo do trajeto), gerando uma
 * floresta geradora otima enraizada nos marcadores extraidos do gradiente.
 * Antes da propagacao, o gradiente passa pela reconstrucao morfologica superior
 * (Item 6.2 do artigo), e os rotulos resultantes sao as bacias de captacao do
 * watershed sobre o gradiente reconstruido.
 *
 * @param image Imagem de entrada (1 canal cinza ou 3 canais RGB).
 * @param params Configuracao de conectividade e selecao automatica de sementes.
 * @return SegmentationResult com particao colorizada, contagem de segmentos e tempo.
 * @throws std::invalid_argument Se connectivity nao for 4 nem 8.
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
SegmentationResult ift_segment(const Image& image, const IFTParams& params);

/**
 * @brief Executa a IFT utilizando um mapa explicito de rotulos de sementes.
 * @param image Imagem de entrada (1 ou 3 canais).
 * @param seed_labels Vetor de sementes por pixel (>= 0 indica marcador; < 0 pixel livre; vazio usa minimos regionais).
 * @param connectivity Adjacencia do grafo (4 ou 8).
 * @return SegmentationResult com a particao obtida a partir das sementes fornecidas.
 */
SegmentationResult ift_segment_with_seeds(const Image& image,
                                          const std::vector<int>& seed_labels,
                                          int connectivity);

#endif // FORESTING_TRANSFORM_HPP
