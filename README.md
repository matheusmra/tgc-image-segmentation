# Segmentacao de Imagens Baseada em Grafos

Implementacao em C++17 de tres metodologias de segmentacao de imagens baseadas em grafos para imagens em tons de cinza (1 canal) e coloridas RGB (3 canais):

1. **Felzenszwalb & Huttenlocher (2004)**: particionamento guloso via MST e criterio adaptativo de heterogeneidade interna (`k`, `min_size`, `sigma`).
2. **Cousty et al. (2018)**: segmentacao hierarquica via MST, zonas quase-planas (Binary Partition Tree), corte em nivel `lambda` ou por numero exato de regioes `K`, e mapa de saliencia via LCA com Binary Lifting.
3. **Falcao, Stolfi & Lotufo (2004)**: Transformada Imagem-Floresta (IFT) por caminho minimo sobre o gradiente morfologico da imagem, previamente simplificado por reconstrucao morfologica superior (`--ift-h`), cujos minimos regionais viram as sementes.

## Estrutura do Projeto

```text
.
├── data/                   # Conjunto de imagens de entrada (cinza e RGB)
├── include/
│   ├── image/              # ImageBuffer, MorphologicalGradient
│   ├── graph/              # DisjointSets, PixelGraph, PartitionTree
│   └── methods/            # SegmentationTypes, Felzenszwalb, Cousty, ForestingTransform
├── src/
│   ├── app/main.cpp        # Interface interativa e CLI
│   ├── image/              # I/O de imagem, BT.601, gradiente e marcadores
│   ├── graph/              # Union-Find, grafo de pixels, Kruskal, BPT e saliencia
│   └── methods/            # Implementacao dos tres algoritmos
├── third_party/stb/        # stb_image.h e stb_image_write.h
└── Makefile
```

## Compilacao e Execucao

### Fluxo Rapido

```bash
# Compilar o projeto (gera build/segmentador)
make

# Compilar e executar o menu interativo
make run

# Remover arquivos gerados na pasta build/
make clean
```

### Compilar

```bash
make
```

O executavel sera gerado em `build/segmentador`.

### Modo Interativo

```bash
make run
```

ou diretamente `./build/segmentador`. Os arquivos gerados sao salvos na pasta `output/` como `<prefixo>_seg.png` (e `<prefixo>_sal.png` quando aplicavel).

### Modo Linha de Comando (CLI)

```bash
./build/segmentador --help
./build/segmentador --image data/objects_rgb.png --method felzenszwalb --param 300 --sigma 0.8 --min-size 150 --conn 8 --prefix obj_fz
./build/segmentador --image data/objects_rgb.png --method cousty --param 6 --conn 8 --prefix obj_cousty
./build/segmentador --image data/objects_rgb.png --method cousty --segments 12 --conn 8 --prefix obj_k12
./build/segmentador --image data/cat_rgb.png --method ift --min-region 5 --ift-h 10 --conn 4 --gray --prefix cat_ift_gray
```

### Limpeza

```bash
make clean
```
