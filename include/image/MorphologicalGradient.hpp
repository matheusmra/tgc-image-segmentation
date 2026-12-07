#ifndef MORPHOLOGICAL_GRADIENT_HPP
#define MORPHOLOGICAL_GRADIENT_HPP

#include "image/ImageBuffer.hpp"

#include <vector>

/**
 * @brief Representa um minimo regional extraido do mapa de gradiente.
 */
struct RegionalMinimum {
    int label;               ///< Rotulo sequencial atribuido ao plato minimo.
    int level;               ///< Nivel de intensidade constante dos pixels do plato.
    std::vector<int> pixels; ///< Indices linearizados (y * width + x) pertencentes ao minimo.
};

/**
 * @brief Parametros para filtragem e selecao automatica de marcadores (sementes) para a IFT.
 */
struct MarkerParams {
    int min_region_size = 5; ///< Area minima em pixels para reter um minimo regional como semente.
    int connectivity = 8;    ///< Adjacencia (4 ou 8) usada para definir platos e minimos regionais.
};

/**
 * @brief Calcula o gradiente morfologico em janela 3x3 (dilatacao - erosao).
 *
 * Para imagens RGB, calcula a amplitude (max - min) por canal e retorna
 * o valor maximo entre os tres canais em uma imagem de 1 canal.
 *
 * @param image Imagem de entrada (1 ou 3 canais).
 * @return Imagem de gradiente de 1 canal com intensidades em [0, 255].
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
Image compute_gradient(const Image& image);
/**
 * @brief Reconstrucao morfologica superior (fechamento por reconstrucao / h-minima).
 *
 * Implementada pela propria IFT, como na Secao 6.2 de Falcao et al. (2004):
 * custo f_peak com handicap h(t) = I(t) + h > I(t) para todo pixel. O mapa de
 * custos resultante C(t) e a reconstrucao superior de I, que preenche toda bacia
 * com profundidade menor ou igual a h, eliminando os minimos regionais
 * irrelevantes (ruido/textura) que causariam supersegmentacao.
 *
 * @param image Imagem de 1 canal (tipicamente o gradiente).
 * @param h Altura dos handicaps (h >= 0); h = 0 retorna a imagem inalterada.
 * @param connectivity Adjacencia (4 ou 8).
 * @return Imagem de 1 canal reconstruida, com C(t) >= I(t).
 * @throws std::runtime_error Se a imagem nao tiver 1 canal.
 * @throws std::invalid_argument Se connectivity nao for 4 nem 8 ou h < 0.
 */
Image superior_reconstruction(const Image& image, int h, int connectivity = 8);

/**
 * @brief Extrai todos os minimos regionais de um mapa de gradiente.
 *
 * Um plato conexo de mesma intensidade e considerado minimo regional quando
 * nenhum pixel vizinho externo possui valor estritamente menor. Platos e
 * vizinhancas seguem a mesma relacao de adjacencia do grafo da IFT.
 *
 * @param gradient Imagem de gradiente de 1 canal.
 * @param connectivity Adjacencia (4 ou 8).
 * @return Vetor com todos os minimos regionais detectados.
 * @throws std::runtime_error Se o gradiente nao tiver 1 canal.
 * @throws std::invalid_argument Se connectivity nao for 4 nem 8.
 */
std::vector<RegionalMinimum> extract_regional_minima(const Image& gradient,
                                                    int connectivity = 8);

/**
 * @brief Gera um mapa de rotulos contendo os minimos regionais de um gradiente.
 * @param gradient Imagem de gradiente de 1 canal.
 * @param connectivity Adjacencia (4 ou 8).
 * @return Vetor de tamanho width * height com o id do minimo (>= 0) ou -1 fora de minimos.
 */
std::vector<int> find_regional_minima(const Image& gradient, int connectivity = 8);

/**
 * @brief Gera marcadores filtrados a partir de um gradiente ja computado.
 * @param gradient Imagem de gradiente de 1 canal.
 * @param params Parametros de filtragem (ex.: min_region_size).
 * @return Vetor de sementes com rotulos >= 0 para marcadores e -1 nos demais pixels.
 */
std::vector<int> generate_markers_from_gradient(const Image& gradient,
                                                const MarkerParams& params);

/**
 * @brief Calcula o gradiente da imagem e extrai marcadores automaticos para a IFT.
 * @param image Imagem de entrada (1 ou 3 canais).
 * @param params Parametros de filtragem de marcadores.
 * @return Vetor de sementes com rotulos >= 0 para marcadores e -1 nos demais pixels.
 */
std::vector<int> generate_markers(const Image& image,
                                  const MarkerParams& params);

#endif // MORPHOLOGICAL_GRADIENT_HPP
