#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include "image/ImageBuffer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <stdexcept>
#include <unordered_map>

/**
 * @brief Decodifica uma imagem do disco e copia seus bytes para um objeto Image.
 */
Image load_image(const std::string& filepath) {
    int w = 0;
    int h = 0;
    int c = 0;
    unsigned char* data = stbi_load(filepath.c_str(), &w, &h, &c, 0);
    if (!data) {
        throw std::runtime_error("Falha ao abrir \"" + filepath + "\": " +
                                 stbi_failure_reason());
    }

    Image img(w, h, c);
    std::copy(data, data + static_cast<size_t>(w) * h * c, img.pixels.begin());
    stbi_image_free(data);
    return img;
}

/**
 * @brief Escreve uma imagem de 1 ou 3 canais em arquivo PNG.
 */
void save_image(const std::string& filepath, const Image& image) {
    if (image.channels != 1 && image.channels != 3) {
        throw std::runtime_error("save_image aceita apenas 1 ou 3 canais");
    }

    const int stride = image.width * image.channels;
    const int ok = stbi_write_png(filepath.c_str(),
                                  image.width, image.height, image.channels,
                                  image.pixels.data(), stride);
    if (!ok) {
        throw std::runtime_error("Falha ao gravar \"" + filepath + "\"");
    }
}

/**
 * @brief Descarta o canal alfa mantendo apenas os canais de intensidade/cor.
 */
Image strip_alpha(const Image& image) {
    if (image.channels == 1 || image.channels == 3) {
        return image;
    }
    if (image.channels != 2 && image.channels != 4) {
        throw std::runtime_error("strip_alpha requer 1, 2, 3 ou 4 canais");
    }

    const int out_channels = (image.channels == 4) ? 3 : 1;
    Image out(image.width, image.height, out_channels);
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            for (int c = 0; c < out_channels; ++c) {
                out.set(x, y, c, image.at(x, y, c));
            }
        }
    }
    return out;
}

/**
 * @brief Converte RGB para escala de cinza usando a equacao ITU-R BT.601.
 */
Image to_grayscale(const Image& image) {
    if (image.channels == 1) {
        return image;
    }
    if (image.channels != 3) {
        throw std::runtime_error("to_grayscale requer 1 ou 3 canais");
    }

    Image gray(image.width, image.height, 1);
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            uint8_t r = image.at(x, y, 0);
            uint8_t g = image.at(x, y, 1);
            uint8_t b = image.at(x, y, 2);
            uint8_t lum = static_cast<uint8_t>(
                std::round(0.299 * r + 0.587 * g + 0.114 * b));
            gray.set(x, y, 0, lum);
        }
    }
    return gray;
}

/**
 * @brief Atribui uma cor RGB distinta a cada rotulo de regiao em O(N).
 */
Image colorize_segmentation(const std::vector<int>& labels, int width, int height) {
    if (static_cast<int>(labels.size()) != width * height) {
        throw std::runtime_error("colorize_segmentation: dimensoes incompativeis");
    }

    // Semente fixa garante cores identicas para a mesma sequencia de rotulos
    std::unordered_map<int, std::array<uint8_t, 3>> palette;
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> dist(30, 230);

    for (int lbl : labels) {
        if (palette.find(lbl) == palette.end()) {
            uint8_t r = static_cast<uint8_t>(dist(rng));
            uint8_t g = static_cast<uint8_t>(dist(rng));
            uint8_t b = static_cast<uint8_t>(dist(rng));
            palette.emplace(lbl, std::array<uint8_t, 3>{{r, g, b}});
        }
    }

    Image result(width, height, 3);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int idx = y * width + x;
            const auto& color = palette.find(labels[idx])->second;
            result.set(x, y, 0, color[0]);
            result.set(x, y, 1, color[1]);
            result.set(x, y, 2, color[2]);
        }
    }
    return result;
}
