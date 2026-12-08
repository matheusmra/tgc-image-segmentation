#include "image/ImageBuffer.hpp"
#include "methods/Cousty.hpp"
#include "methods/Felzenszwalb.hpp"
#include "methods/ForestingTransform.hpp"
#include "methods/SegmentationTypes.hpp"

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#endif

namespace {

const std::vector<std::string> DATASET_DIRS = {"data"};
const std::vector<std::string> SUPPORTED_EXTS = {
    ".png", ".jpg", ".jpeg", ".pgm", ".ppm", ".bmp"
};
const std::vector<double> COUSTY_SWEEP_LAMBDAS = {
    5.0, 10.0, 20.0, 30.0, 50.0, 75.0, 100.0, 150.0, 200.0
};
const std::vector<double> FELZENSZWALB_SWEEP_KS = {
    50.0, 100.0, 200.0, 300.0, 500.0, 750.0, 1000.0
};

/**
 * @brief Configuracao consolidada de uma execucao (interativa ou via CLI).
 */
struct AppConfig {
    std::string input_path;
    SegmentationMethod method = SegmentationMethod::FELZENSZWALB_MST;
    double param_value = 300.0;
    bool param_explicit = false;
    int cousty_target_segments = 0;
    bool sweep_mode = false;
    int connectivity = 8;
    bool convert_to_gray = false;
    bool compute_saliency = true;
    int fz_min_size = 50;
    double fz_sigma = 0.8;
    int ift_min_region = 5;
    int ift_reconstruction_h = 10;
    std::string output_prefix = "resultado";
    std::string out_dir = "output";
};

/** @brief Remove espacos em branco nas extremidades de uma string. */
std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

/** @brief Converte todos os caracteres ASCII de uma string para minusculas. */
std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

/** @brief Le uma linha da entrada padrao removendo espacos nas bordas. */
bool read_trimmed_line(std::string& out) {
    if (!std::getline(std::cin, out)) {
        return false;
    }
    out = trim(out);
    return true;
}

/** @brief Verifica se a extensao esta na lista de formatos de imagem suportados. */
bool is_supported_image(const std::string& ext) {
    for (const auto& e : SUPPORTED_EXTS) {
        if (ext == e) return true;
    }
    return false;
}

/** @brief Verifica se o caminho informado corresponde a um diretorio existente. */
bool is_directory(const std::string& path) {
    struct stat info;
    if (stat(path.c_str(), &info) != 0) return false;
    return (info.st_mode & S_IFDIR) != 0;
}

/** @brief Cria o diretorio de saida caso ainda nao exista. */
void ensure_dir(const std::string& dir) {
    if (!is_directory(dir)) {
#ifdef _WIN32
        _mkdir(dir.c_str());
#else
        mkdir(dir.c_str(), 0755);
#endif
    }
}

/** @brief Lista ordenadamente todas as imagens encontradas nas pastas de entrada padrao. */
std::vector<std::string> scan_dataset_images() {
    std::vector<std::string> images;
    for (const auto& dir : DATASET_DIRS) {
        if (!is_directory(dir)) continue;

        DIR* dp = opendir(dir.c_str());
        if (!dp) continue;

        std::vector<std::string> entries;
        struct dirent* entry;
        while ((entry = readdir(dp)) != nullptr) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            std::string full = dir + "/" + name;
            if (!is_directory(full)) {
                size_t dot = name.find_last_of('.');
                if (dot != std::string::npos &&
                    is_supported_image(to_lower(name.substr(dot)))) {
                    entries.push_back(full);
                }
            }
        }
        closedir(dp);
        std::sort(entries.begin(), entries.end());
        images.insert(images.end(), entries.begin(), entries.end());
    }
    return images;
}

/** @brief Indica se o metodo selecionado utiliza parametro de escala (k ou lambda). */
bool method_uses_scale_param(SegmentationMethod method) {
    return method == SegmentationMethod::FELZENSZWALB_MST ||
           method == SegmentationMethod::COUSTY_HIERARCHICAL;
}

/** @brief Indica se o metodo selecionado gera mapa de saliencia (apenas a hierarquia de Cousty). */
bool method_produces_saliency(SegmentationMethod method) {
    return method == SegmentationMethod::COUSTY_HIERARCHICAL;
}

/** @brief Retorna o valor padrao de escala recomendado para cada metodo. */
double default_scale_for(SegmentationMethod method) {
    return (method == SegmentationMethod::FELZENSZWALB_MST) ? 300.0 : 30.0;
}

/** @brief Retorna o nome descritivo do metodo para exibicao no terminal. */
std::string method_label(SegmentationMethod method) {
    switch (method) {
        case SegmentationMethod::FELZENSZWALB_MST:
            return "Felzenszwalb-Huttenlocher (MST adaptativa)";
        case SegmentationMethod::COUSTY_HIERARCHICAL:
            return "Cousty et al. (MST hierarquica / QFZ)";
        case SegmentationMethod::FALCAO_IFT:
            return "Falcao et al. (IFT / caminho minimo)";
    }
    return "Desconhecido";
}

/** @brief Formata valor numerico para sufixo seguro em nomes de arquivo. */
std::string format_scale_tag(double val) {
    if (val == static_cast<double>(static_cast<int>(val))) {
        return std::to_string(static_cast<int>(val));
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << val;
    std::string tag = oss.str();
    std::replace(tag.begin(), tag.end(), '.', 'p');
    return tag;
}

/** @brief Encaminha a execucao para o algoritmo selecionado com os parametros configurados. */
SegmentationResult dispatch_method(const Image& image,
                                   const AppConfig& cfg,
                                   double scale_val) {
    switch (cfg.method) {
        case SegmentationMethod::FELZENSZWALB_MST: {
            FelzenszwalbParams p;
            p.k = scale_val;
            p.min_size = cfg.fz_min_size;
            p.connectivity = cfg.connectivity;
            p.sigma = cfg.fz_sigma;
            return felzenszwalb_segment(image, p);
        }
        case SegmentationMethod::COUSTY_HIERARCHICAL: {
            CoustyParams p;
            p.lambda = scale_val;
            p.connectivity = cfg.connectivity;
            p.compute_saliency = cfg.compute_saliency;
            p.target_segments = cfg.cousty_target_segments;
            return cousty_segment(image, p);
        }
        case SegmentationMethod::FALCAO_IFT: {
            IFTParams p;
            p.connectivity = cfg.connectivity;
            p.auto_seeds = true;
            p.min_region_size = cfg.ift_min_region;
            p.reconstruction_h = cfg.ift_reconstruction_h;
            return ift_segment(image, p);
        }
    }
    throw std::runtime_error("Metodo de segmentacao invalido");
}

/** @brief Executa um caso unico e grava os arquivos PNG de particao e saliencia. */
SegmentationResult execute_and_save(const Image& image,
                                    const AppConfig& cfg,
                                    double scale_val,
                                    const std::string& seg_path,
                                    const std::string& sal_path) {
    SegmentationResult res = dispatch_method(image, cfg, scale_val);

    save_image(seg_path, res.segmentation_image);
    // std::defaultfloat nao desfaz std::setprecision: guarda a precisao original
    const std::streamsize prev_precision = std::cout.precision();
    std::cout << "  -> Particao salva:   " << seg_path
              << " (" << res.num_segments << " regioes, "
              << std::fixed << std::setprecision(2) << res.elapsed_ms
              << " ms)" << std::defaultfloat << std::endl;
    std::cout.precision(prev_precision);

    if (cfg.compute_saliency && !sal_path.empty() &&
        res.saliency_image.width > 0 && res.saliency_image.height > 0 &&
        res.saliency_image.channels > 0) {
        save_image(sal_path, res.saliency_image);
        std::cout << "  -> Saliencia salva:  " << sal_path << std::endl;
    }

    return res;
}

/** @brief Exibe o cabecalho inicial do programa interativo. */
void print_header() {
    std::cout << "\n+--------------------------------------------------------------+\n"
              << "|  Segmentacao de Imagens Baseada em Grafos (C++17)            |\n"
              << "|  Metodos: Felzenszwalb-Huttenlocher | Cousty et al. | IFT    |\n"
              << "+--------------------------------------------------------------+\n"
              << std::endl;
}

/** @brief Menu [1/6]: seleciona imagem da pasta data/ ou caminho manual. */
std::string prompt_image_path() {
    const std::vector<std::string> images = scan_dataset_images();
    std::cout << "[1/6] Selecao da Imagem de Entrada\n";

    if (!images.empty()) {
        for (size_t i = 0; i < images.size(); ++i) {
            std::cout << "  [" << (i + 1) << "] " << images[i] << "\n";
        }
        std::cout << "  [" << (images.size() + 1) << "] Informar outro caminho\n";
        std::cout << "  [0] Encerrar\n";
        std::cout << "Opcao: ";

        std::string line;
        if (!read_trimmed_line(line)) return "";

        int choice = -1;
        try {
            choice = std::stoi(line);
        } catch (...) {
            std::cerr << "Entrada invalida.\n";
            return "";
        }

        if (choice == 0) return "";
        if (choice >= 1 && choice <= static_cast<int>(images.size())) {
            return images[choice - 1];
        }
        if (choice == static_cast<int>(images.size()) + 1) {
            std::cout << "Caminho do arquivo: ";
            std::string path;
            return read_trimmed_line(path) ? path : "";
        }

        std::cerr << "Opcao fora do intervalo.\n";
        return "";
    }

    std::cout << "Nenhuma imagem encontrada em 'data/'.\n";
    std::cout << "Informe o caminho da imagem (ou ENTER para sair): ";
    std::string path;
    return read_trimmed_line(path) ? path : "";
}

/** @brief Menu [2/6]: permite converter imagem RGB para tons de cinza (BT.601). */
bool prompt_grayscale() {
    std::cout << "\n[2/6] Representacao Cromatica\n"
              << "  [1] Manter imagem colorida RGB (padrao)\n"
              << "  [2] Converter para niveis de cinza (ITU-R BT.601)\n"
              << "Opcao [1]: ";

    std::string line;
    if (!read_trimmed_line(line) || line.empty() || line == "1") return false;
    if (line == "2") return true;

    std::cout << "Opcao invalida; mantendo RGB.\n";
    return false;
}

/** @brief Menu [3/6]: escolhe entre Felzenszwalb, Cousty ou IFT. */
SegmentationMethod prompt_method() {
    std::cout << "\n[3/6] Metodologia Baseada em Grafos\n"
              << "  [1] Felzenszwalb & Huttenlocher (2004) - MST com limiar adaptativo\n"
              << "  [2] Cousty et al. (2018) - MST hierarquica, zonas quase-planas e saliencia\n"
              << "  [3] Falcao et al. (2004) - Transformada Imagem-Floresta (IFT / caminho minimo)\n"
              << "Opcao [1]: ";

    std::string line;
    if (!read_trimmed_line(line) || line.empty() || line == "1") {
        return SegmentationMethod::FELZENSZWALB_MST;
    }
    if (line == "2") return SegmentationMethod::COUSTY_HIERARCHICAL;
    if (line == "3") return SegmentationMethod::FALCAO_IFT;

    std::cout << "Opcao invalida; utilizando Felzenszwalb & Huttenlocher.\n";
    return SegmentationMethod::FELZENSZWALB_MST;
}

/**
 * @brief Menu [4/6]: configura escala k (Felzenszwalb) ou lambda / regioes K (Cousty).
 */
void prompt_scale(AppConfig& cfg) {
    const double fallback = default_scale_for(cfg.method);
    cfg.sweep_mode = false;
    cfg.cousty_target_segments = 0;
    cfg.param_value = fallback;

    if (cfg.method == SegmentationMethod::FELZENSZWALB_MST) {
        std::cout << "\n[4/6] Parametro de Escala k (k > 0; maior k = regioes maiores)\n"
                  << "  [1] k = 100.0  (particao refinada)\n"
                  << "  [2] k = 300.0  (equilibrado - padrao)\n"
                  << "  [3] k = 500.0  (regioes amplas)\n"
                  << "  [4] k = 1000.0 (poucas regioes)\n"
                  << "  [5] Informar valor personalizado\n"
                  << "  [6] Executar varredura multi-escala (sweep)\n"
                  << "Opcao [2]: ";
    } else {
        std::cout << "\n[4/6] Corte da Hierarquia Cousty (pesos: 0 a 255 em cinza, 0 a 441 em RGB)\n"
                  << "  [1] lambda = 10.0  (particao refinada)\n"
                  << "  [2] lambda = 30.0  (equilibrado - padrao)\n"
                  << "  [3] lambda = 50.0  (regioes amplas)\n"
                  << "  [4] lambda = 100.0 (poucas regioes)\n"
                  << "  [5] Informar lambda personalizado (>= 0.0)\n"
                  << "  [6] Executar varredura multi-escala (sweep)\n"
                  << "  [7] Definir quantidade exata de regioes (K segmentos)\n"
                  << "Opcao [2]: ";
    }

    std::string line;
    if (!read_trimmed_line(line) || line.empty() || line == "2") {
        return;
    }

    if (cfg.method == SegmentationMethod::FELZENSZWALB_MST) {
        if (line == "1") { cfg.param_value = 100.0; return; }
        if (line == "3") { cfg.param_value = 500.0; return; }
        if (line == "4") { cfg.param_value = 1000.0; return; }
    } else {
        if (line == "1") { cfg.param_value = 10.0; return; }
        if (line == "3") { cfg.param_value = 50.0; return; }
        if (line == "4") { cfg.param_value = 100.0; return; }
        if (line == "7") {
            std::cout << "Quantidade desejada de regioes K (>= 1) [10]: ";
            std::string k_line;
            if (!read_trimmed_line(k_line) || k_line.empty()) {
                cfg.cousty_target_segments = 10;
                return;
            }
            try {
                int k = std::stoi(k_line);
                if (k < 1) {
                    std::cout << "Valor invalido (< 1); utilizando K = 10.\n";
                    cfg.cousty_target_segments = 10;
                } else {
                    cfg.cousty_target_segments = k;
                }
            } catch (...) {
                std::cout << "Valor invalido; utilizando K = 10.\n";
                cfg.cousty_target_segments = 10;
            }
            return;
        }
    }

    if (line == "5") {
        std::cout << (cfg.method == SegmentationMethod::COUSTY_HIERARCHICAL
                          ? "Valor de lambda (>= 0.0): "
                          : "Valor de k (> 0): ");
        std::string val_line;
        if (!read_trimmed_line(val_line)) return;
        try {
            double val = std::stod(val_line);
            if (val < 0.0) {
                std::cout << "Valor negativo ignorado; usando padrao (" << fallback << ").\n";
                return;
            }
            cfg.param_value = val;
        } catch (...) {
            std::cout << "Valor invalido; usando padrao (" << fallback << ").\n";
        }
        return;
    }

    if (line == "6") {
        cfg.sweep_mode = true;
        return;
    }

    try {
        double val = std::stod(line);
        if (val < 0.0) {
            std::cout << "Valor negativo ignorado; usando padrao (" << fallback << ").\n";
            return;
        }
        cfg.param_value = val;
    } catch (...) {
        std::cout << "Opcao invalida; usando padrao (" << fallback << ").\n";
    }
}

/** @brief Menu [5/6]: escolhe entre 4-adjacencia e 8-adjacencia no grafo. */
int prompt_connectivity() {
    std::cout << "\n[5/6] Relacao de Vizinhanca do Grafo\n"
              << "  [1] 4-adjacencia (ortogonal)\n"
              << "  [2] 8-adjacencia (ortogonal + diagonais - padrao)\n"
              << "Opcao [2]: ";

    std::string line;
    if (!read_trimmed_line(line) || line.empty() || line == "2") return 8;
    if (line == "1") return 4;

    std::cout << "Opcao invalida; utilizando 8-adjacencia.\n";
    return 8;
}

/** @brief Menu [6/6]: define prefixo dos arquivos PNG gerados em output/. */
std::string prompt_prefix(bool has_saliency) {
    std::cout << "\n[6/6] Identificador dos Arquivos de Saida\n"
              << "Diretorio de destino: 'output/' ("
              << (has_saliency ? "<prefixo>_seg.png e <prefixo>_sal.png"
                               : "<prefixo>_seg.png")
              << ")\n"
              << "Prefixo [resultado]: ";

    std::string line;
    if (!read_trimmed_line(line) || line.empty()) return "resultado";
    return line;
}

/** @brief Exibe as opcoes de linha de comando suportadas pelo executavel. */
void print_usage(const char* prog) {
    std::cout << "Uso:\n"
              << "  " << prog << "                          (modo interativo)\n"
              << "  " << prog << " --image <arquivo> [opcoes]\n\n"
              << "Opcoes:\n"
              << "  --image <arquivo>          Caminho da imagem de entrada\n"
              << "  --method <nome>            felzenszwalb (padrao), cousty ou ift (alias: --algo)\n"
              << "  --param <valor|sweep>      Escala k (Felzenszwalb) ou lambda >= 0 (Cousty), ou 'sweep'\n"
              << "  --segments <K>             Corta a hierarquia Cousty para exatamente K regioes (K >= 1)\n"
              << "  --conn <4|8>               Adjacencia do grafo (padrao: 8)\n"
              << "  --gray                     Converte entrada RGB para tons de cinza (BT.601)\n"
              << "  --min-size <N>             Componente minimo no Felzenszwalb (padrao: 50)\n"
              << "  --sigma <S>                Suavizacao gaussiana no Felzenszwalb (padrao: 0.8)\n"
              << "  --min-region <N>           Area minima dos marcadores da IFT (padrao: 5)\n"
              << "  --ift-h <H>                Altura da reconstrucao superior do gradiente na IFT (padrao: 10; 0 desativa)\n"              
              << "  --no-saliency              Desabilita o mapa de saliencia (Cousty)\n"
              << "  --prefix <nome>            Prefixo dos arquivos gerados (padrao: resultado)\n"
              << "  --out-dir <pasta>          Diretorio de saida (padrao: output)\n"
              << "  -h, --help                 Mostra esta ajuda\n";
}

/**
 * @brief Interpreta e valida os argumentos passados por linha de comando.
 * @throws std::invalid_argument Se algum argumento for desconhecido ou inconsistente.
 */
void parse_cli_args(int argc, char* argv[], AppConfig& cfg, bool& show_help) {
    show_help = false;
    bool saliency_disabled = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto next_val = [&](const std::string& flag) -> std::string {
            if (i + 1 >= argc) {
                throw std::invalid_argument("Valor ausente para " + flag);
            }
            return argv[++i];
        };

        if (arg == "-h" || arg == "--help") {
            show_help = true;
            return;
        } else if (arg == "--image") {
            cfg.input_path = next_val(arg);
        } else if (arg == "--method" || arg == "--algo") {
            std::string v = to_lower(next_val(arg));
            if (v == "felzenszwalb" || v == "fz") {
                cfg.method = SegmentationMethod::FELZENSZWALB_MST;
            } else if (v == "cousty") {
                cfg.method = SegmentationMethod::COUSTY_HIERARCHICAL;
            } else if (v == "ift" || v == "ift_gradient") {
                cfg.method = SegmentationMethod::FALCAO_IFT;
            } else {
                throw std::invalid_argument("Metodo desconhecido: " + v);
            }
        } else if (arg == "--param" || arg == "--lambda" || arg == "--k") {
            std::string v = to_lower(next_val(arg));
            cfg.param_explicit = true;
            if (v == "sweep") {
                cfg.sweep_mode = true;
            } else {
                cfg.sweep_mode = false;
                cfg.param_value = std::stod(v);
                if (cfg.param_value < 0.0) {
                    throw std::invalid_argument("Parametro de escala nao pode ser negativo");
                }
            }
        } else if (arg == "--segments" || arg == "--regions") {
            int k = std::stoi(next_val(arg));
            if (k < 1) {
                throw std::invalid_argument("--segments deve ser >= 1");
            }
            cfg.cousty_target_segments = k;
            cfg.sweep_mode = false;
        } else if (arg == "--conn") {
            cfg.connectivity = std::stoi(next_val(arg));
            if (cfg.connectivity != 4 && cfg.connectivity != 8) {
                throw std::invalid_argument("Conectividade deve ser 4 ou 8");
            }
        } else if (arg == "--gray") {
            cfg.convert_to_gray = true;
        } else if (arg == "--min-size") {
            cfg.fz_min_size = std::stoi(next_val(arg));
            if (cfg.fz_min_size < 1) {
                throw std::invalid_argument("--min-size deve ser >= 1");
            }
        } else if (arg == "--sigma") {
            cfg.fz_sigma = std::stod(next_val(arg));
            if (cfg.fz_sigma < 0.0) {
                throw std::invalid_argument("--sigma nao pode ser negativo");
            }
        } else if (arg == "--min-region") {
            cfg.ift_min_region = std::stoi(next_val(arg));
            if (cfg.ift_min_region < 1) {
                throw std::invalid_argument("--min-region deve ser >= 1");
            }
        } else if (arg == "--ift-h") {
            cfg.ift_reconstruction_h = std::stoi(next_val(arg));
            if (cfg.ift_reconstruction_h < 0) {
                throw std::invalid_argument("--ift-h nao pode ser negativo");
            }
        } else if (arg == "--no-saliency") {
            saliency_disabled = true;
        } else if (arg == "--prefix") {
            cfg.output_prefix = next_val(arg);
        } else if (arg == "--out-dir") {
            cfg.out_dir = next_val(arg);
        } else {
            throw std::invalid_argument("Parametro nao reconhecido: " + arg);
        }
    }

    if (cfg.input_path.empty()) {
        throw std::invalid_argument("Informe --image <arquivo>");
    }
    if (cfg.cousty_target_segments > 0 &&
        cfg.method != SegmentationMethod::COUSTY_HIERARCHICAL) {
        throw std::invalid_argument("--segments aplica-se apenas ao metodo cousty");
    }
    if (cfg.cousty_target_segments > 0 && cfg.param_explicit) {
        throw std::invalid_argument("Nao combine --segments com --param");
    }
    if (!cfg.param_explicit) {
        cfg.param_value = default_scale_for(cfg.method);
    }
    if (!method_uses_scale_param(cfg.method)) {
        cfg.sweep_mode = false;
    }
    cfg.compute_saliency = method_produces_saliency(cfg.method) && !saliency_disabled;
}

/** @brief Executa o pipeline em modo unico ou varredura multi-escala e salva as saidas. */
int run_pipeline(const Image& image, const AppConfig& cfg) {
    ensure_dir(cfg.out_dir);

    if (cfg.sweep_mode) {
        const std::vector<double>& scales =
            (cfg.method == SegmentationMethod::FELZENSZWALB_MST)
                ? FELZENSZWALB_SWEEP_KS
                : COUSTY_SWEEP_LAMBDAS;
        const std::string scale_name =
            (cfg.method == SegmentationMethod::FELZENSZWALB_MST) ? "k" : "lambda";
        const std::string tag_prefix = "_" + scale_name;

        std::cout << "\nVarredura multi-escala (" << scales.size() << " execucoes):\n";
        std::cout << std::left << std::setw(10) << scale_name
                  << std::setw(12) << "Regioes"
                  << std::setw(12) << "Tempo(ms)"
                  << "Arquivo\n"
                  << std::string(64, '-') << "\n";

        for (double val : scales) {
            std::string tag = format_scale_tag(val);
            std::string seg_path = cfg.out_dir + "/" + cfg.output_prefix +
                                   tag_prefix + tag + "_seg.png";
            std::string sal_path = cfg.compute_saliency
                                       ? (cfg.out_dir + "/" + cfg.output_prefix +
                                          tag_prefix + tag + "_sal.png")
                                       : "";

            std::cout << "\n[" << scale_name << " = " << val << "]\n";
            SegmentationResult res =
                execute_and_save(image, cfg, val, seg_path, sal_path);

            const std::streamsize prev_precision = std::cout.precision();
            std::cout << std::left << std::setw(10) << val
                      << std::setw(12) << res.num_segments
                      << std::setw(12) << std::fixed << std::setprecision(2) << res.elapsed_ms
                      << seg_path << std::defaultfloat << "\n";
            std::cout.precision(prev_precision);
        }
        return 0;
    }

    std::string seg_path = cfg.out_dir + "/" + cfg.output_prefix + "_seg.png";
    std::string sal_path = cfg.compute_saliency
                               ? (cfg.out_dir + "/" + cfg.output_prefix + "_sal.png")
                               : "";

    std::cout << "\nProcessando...\n";
    execute_and_save(image, cfg, cfg.param_value, seg_path, sal_path);
    return 0;
}

} // namespace

/**
 * @brief Ponto de entrada: executa via CLI se houver argumentos ou inicia o menu interativo.
 */
int main(int argc, char* argv[]) {
    AppConfig cfg;

    if (argc > 1) {
        bool show_help = false;
        try {
            parse_cli_args(argc, argv, cfg, show_help);
        } catch (const std::exception& e) {
            std::cerr << "Erro: " << e.what() << "\n\n";
            print_usage(argv[0]);
            return 1;
        }

        if (show_help) {
            print_usage(argv[0]);
            return 0;
        }

        Image image;
        try {
            image = load_image(cfg.input_path);
            if (image.channels == 2 || image.channels == 4) {
                image = strip_alpha(image);
            }
            if (cfg.convert_to_gray && image.channels == 3) {
                image = to_grayscale(image);
            }
        } catch (const std::exception& e) {
            std::cerr << "Erro ao carregar imagem: " << e.what() << std::endl;
            return 1;
        }

        std::cout << "Entrada: " << cfg.input_path << " (" << image.width << "x"
                  << image.height << ", " << image.channels << " ch)\n";
        try {
            return run_pipeline(image, cfg);
        } catch (const std::exception& e) {
            std::cerr << "Erro durante a segmentacao: " << e.what() << std::endl;
            return 1;
        }
    }

    print_header();

    cfg.input_path = prompt_image_path();
    if (cfg.input_path.empty()) {
        std::cout << "Execucao encerrada.\n";
        return 0;
    }

    Image image;
    try {
        image = load_image(cfg.input_path);
        if (image.channels == 2 || image.channels == 4) {
            std::cout << "Aviso: canal alfa removido automaticamente.\n";
            image = strip_alpha(image);
        }
    } catch (const std::exception& e) {
        std::cerr << "Erro ao abrir imagem: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "Imagem carregada: " << image.width << "x" << image.height
              << " (" << image.channels << " canais)\n";

    if (image.channels == 3) {
        cfg.convert_to_gray = prompt_grayscale();
        if (cfg.convert_to_gray) {
            image = to_grayscale(image);
            std::cout << "Convertida para 1 canal (tons de cinza).\n";
        }
    }

    cfg.method = prompt_method();
    if (method_uses_scale_param(cfg.method)) {
        prompt_scale(cfg);
    }
    cfg.connectivity = prompt_connectivity();
    cfg.compute_saliency = method_produces_saliency(cfg.method);
    cfg.output_prefix = prompt_prefix(cfg.compute_saliency);

    std::cout << "\n--- Resumo ---\n"
              << "  Metodo:        " << method_label(cfg.method) << "\n"
              << "  Entrada:       " << cfg.input_path << " (" << image.width << "x"
              << image.height << ", " << image.channels << " ch)\n";
    if (method_uses_scale_param(cfg.method)) {
        if (cfg.method == SegmentationMethod::COUSTY_HIERARCHICAL &&
            cfg.cousty_target_segments > 0) {
            std::cout << "  Regioes (K):   " << cfg.cousty_target_segments << "\n";
        } else if (cfg.sweep_mode) {
            std::cout << "  Escala:        varredura multi-escala (sweep)\n";
        } else {
            std::cout << "  Escala:        " << cfg.param_value << "\n";
        }
    }
    std::cout << "  Vizinhanca:    " << cfg.connectivity << "-adjacencia\n"
              << "  Saliencia:     " << (cfg.compute_saliency ? "sim" : "nao") << "\n"
              << "  Saida:         output/" << cfg.output_prefix << "_seg.png\n"
              << "\nPressione ENTER para executar...";

    std::string pause_line;
    std::getline(std::cin, pause_line);

    try {
        return run_pipeline(image, cfg);
    } catch (const std::exception& e) {
        std::cerr << "Erro durante a segmentacao: " << e.what() << std::endl;
        return 1;
    }
}
