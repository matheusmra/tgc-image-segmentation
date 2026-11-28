# Conjunto de Imagens de Entrada (`data/`)

Esta pasta contem 10 imagens PNG (sem canal alfa) organizadas para experimentar os tres metodos de segmentacao em imagens coloridas (**RGB**, 3 canais) e em niveis de cinza (**L**, 1 canal). O menu interativo de `make run` (`./build/segmentador`) lista automaticamente os arquivos deste diretorio.

## Cenas Naturais (RGB e Tons de Cinza)

| Arquivo | Dimensoes | Canais | Objetivo Experimental |
| --- | --- | --- | --- |
| `landscape_rgb.png` | 480x360 | 3 (RGB) | Cena natural com ceu, montanhas, lago e gramado; avalia regioes amplas e textura moderada |
| `landscape_gray.png` | 480x360 | 1 (Cinza) | Versao em luminancia (ITU-R BT.601) de `landscape_rgb.png` para comparacao cinza vs. RGB |
| `objects_rgb.png` | 480x360 | 3 (RGB) | Natureza-morta com maca vermelha, caneca azul, limao amarelo e folha verde sobre madeira |
| `objects_gray.png` | 480x360 | 1 (Cinza) | Versao em tons de cinza de `objects_rgb.png` para avaliar perda de discriminacao cromatica |
| `cat_rgb.png` | 480x360 | 3 (RGB) | Retrato de gato listrado com textura de pelo contra fundo desfocado |
| `cat_gray.png` | 480x360 | 1 (Cinza) | Versao em tons de cinza de `cat_rgb.png` para avaliar textura vs. contorno |

## Benchmarks Sinteticos

| Arquivo | Dimensoes | Canais | Objetivo Experimental |
| --- | --- | --- | --- |
| `bench_isoluminant_rgb.png` | 320x240 | 3 (RGB) | Formas coloridas calibradas para luminancia BT.601 ~110; separa regioes em RGB que colapsam em cinza (`--gray`) |
| `bench_multiscale_gray.png` | 320x240 | 1 (Cinza) | Regioes aninhadas em 4 saltos de contraste (15, 45, 95, 175) para cortes multi-escala (`lambda` e `k`) e saliencia |
| `bench_shapes_noisy_rgb.png` | 320x240 | 3 (RGB) | Formas geometricas sobre gradiente com ruido gaussiano (`sigma = 8`); compara blur/min_size, marcadores e MST |
| `bench_gradient_steps_gray.png` | 320x240 | 1 (Cinza) | Degraus discretos (metade superior) e rampa continua com discos claro/escuro (metade inferior) |

## Exemplos de Execucao

Modo interativo (compila e abre o menu listando as imagens desta pasta):

```bash
make run
```

Modo linha de comando (CLI):

```bash
./build/segmentador --image data/objects_rgb.png --method felzenszwalb --param 300 --prefix obj_fz
./build/segmentador --image data/objects_rgb.png --method cousty --param 30 --conn 8 --prefix obj_cousty
./build/segmentador --image data/objects_rgb.png --method cousty --segments 12 --conn 8 --prefix obj_cousty_k12
./build/segmentador --image data/bench_isoluminant_rgb.png --method cousty --param 30 --gray --prefix iso_gray
./build/segmentador --image data/bench_gradient_steps_gray.png --method ift --conn 4 --prefix steps_ift
```
