#ifndef IMAGE_BUFFER_HPP
#define IMAGE_BUFFER_HPP

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * @brief Representa uma imagem digital em memoria com armazenamento contiguo row-major.
 *
 * Os componentes sao organizados na ordem (y * width + x) * channels + c,
 * suportando 1 canal (niveis de cinza) ou 3 canais (RGB).
 */
struct Image {
    int width = 0;               ///< Largura da imagem em pixels.
    int height = 0;              ///< Altura da imagem em pixels.
    int channels = 0;            ///< Numero de canais por pixel (1 = cinza, 3 = RGB).
    std::vector<uint8_t> pixels; ///< Vetor linearizado de intensidades (0 a 255).

    /** @brief Construtor padrao (imagem vazia). */
    Image() = default;

    /**
     * @brief Construtor que aloca uma imagem zerada com as dimensoes informadas.
     * @param w Largura em pixels (>= 0).
     * @param h Altura em pixels (>= 0).
     * @param c Numero de canais (>= 0).
     * @throws std::invalid_argument Se alguma dimensao for negativa.
     */
    Image(int w, int h, int c)
        : width(w), height(h), channels(c) {
        if (w < 0 || h < 0 || c < 0) {
            throw std::invalid_argument("Dimensoes da imagem nao podem ser negativas");
        }
        pixels.assign(static_cast<size_t>(w) * h * c, 0);
    }

    /**
     * @brief Le o valor de um componente do pixel (x, y) no canal c.
     * @param x Coordenada horizontal (coluna, 0 <= x < width).
     * @param y Coordenada vertical (linha, 0 <= y < height).
     * @param c Indice do canal (padrao 0).
     * @return Intensidade do pixel no intervalo [0, 255].
     * @throws std::out_of_range Se qualquer coordenada ou canal estiver fora dos limites.
     */
    uint8_t at(int x, int y, int c = 0) const {
        if (x < 0 || x >= width || y < 0 || y >= height ||
            c < 0 || c >= channels) {
            throw std::out_of_range("Image::at fora dos limites");
        }
        return pixels[static_cast<size_t>((y * width + x) * channels + c)];
    }

    /**
     * @brief Escreve o valor de um componente do pixel (x, y) no canal c.
     * @param x Coordenada horizontal (coluna, 0 <= x < width).
     * @param y Coordenada vertical (linha, 0 <= y < height).
     * @param c Indice do canal.
     * @param value Nova intensidade (0 a 255).
     * @throws std::out_of_range Se qualquer coordenada ou canal estiver fora dos limites.
     */
    void set(int x, int y, int c, uint8_t value) {
        if (x < 0 || x >= width || y < 0 || y >= height ||
            c < 0 || c >= channels) {
            throw std::out_of_range("Image::set fora dos limites");
        }
        pixels[static_cast<size_t>((y * width + x) * channels + c)] = value;
    }
};

/**
 * @brief Carrega uma imagem do disco (PNG, JPG, PGM, PPM, BMP) via stb_image.
 * @param filepath Caminho do arquivo de entrada.
 * @return Estrutura Image preenchida com os canais originais do arquivo.
 * @throws std::runtime_error Se o arquivo nao puder ser aberto ou decodificado.
 */
Image load_image(const std::string& filepath);

/**
 * @brief Grava uma imagem em formato PNG no disco via stb_image_write.
 * @param filepath Caminho do arquivo PNG de destino.
 * @param image Imagem de entrada (deve ter 1 ou 3 canais).
 * @throws std::runtime_error Se o numero de canais for invalido ou ocorrer erro de escrita.
 */
void save_image(const std::string& filepath, const Image& image);

/**
 * @brief Remove o canal alfa de uma imagem caso esteja presente.
 *
 * Imagens de 4 canais (RGBA) sao convertidas para 3 canais (RGB) e imagens de
 * 2 canais (Cinza+Alfa) para 1 canal (Cinza). Imagens de 1 ou 3 canais sao
 * retornadas sem alteracao.
 *
 * @param image Imagem de entrada (1, 2, 3 ou 4 canais).
 * @return Imagem resultante sem canal de transparencia.
 * @throws std::runtime_error Se a contagem de canais nao for suportada.
 */
Image strip_alpha(const Image& image);

/**
 * @brief Converte uma imagem RGB para niveis de cinza usando luminancia ITU-R BT.601.
 *
 * Aplica a ponderacao perceptual Y = 0.299 * R + 0.587 * G + 0.114 * B.
 * Caso a entrada ja possua 1 canal, retorna uma copia direta.
 *
 * @param image Imagem de entrada (1 ou 3 canais).
 * @return Nova imagem de 1 canal em tons de cinza.
 * @throws std::runtime_error Se a imagem nao tiver 1 ou 3 canais.
 */
Image to_grayscale(const Image& image);

/**
 * @brief Gera uma imagem RGB colorizada a partir de um mapa de rotulos de segmentacao.
 *
 * Cada rotulo distinto recebe uma cor pseudoaleatoria consistente (usando semente
 * fixa para reprodutibilidade entre execucoes).
 *
 * @param labels Vetor de rotulos (um inteiro por pixel, tamanho = width * height).
 * @param width Largura da imagem resultante.
 * @param height Altura da imagem resultante.
 * @return Imagem RGB (3 canais) representando visualmente as regioes segmentadas.
 * @throws std::runtime_error Se labels.size() != width * height.
 */
Image colorize_segmentation(const std::vector<int>& labels, int width, int height);

#endif // IMAGE_BUFFER_HPP
