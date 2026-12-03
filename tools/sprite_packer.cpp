// Ferramenta de build (roda no host): converte todos os PNG de uma pasta em
// arrays RGBA8 dentro de um .cpp. Uso: sprite_packer <pasta_assets> <saida.cpp>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "uso: %s <pasta_assets> <saida.cpp>\n", argv[0]);
        return 1;
    }
    const fs::path root = argv[1];

    std::vector<fs::path> files;
    // argv[3..]: trechos de caminho (ex.: "ghost_images/pinky") cujos PNGs NAO sao embutidos
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file() || e.path().extension() != ".png") continue;
        const std::string rel = fs::relative(e.path(), root).generic_string();
        bool skip = false;
        for (int i = 3; i < argc; ++i)
            if (rel.find(argv[i]) != std::string::npos) skip = true;
        if (!skip) files.push_back(e.path());
    }
    std::sort(files.begin(), files.end());

    std::FILE* out = std::fopen(argv[2], "w");
    if (!out) {
        std::fprintf(stderr, "nao foi possivel criar %s\n", argv[2]);
        return 1;
    }
    std::fprintf(out, "// GERADO por tools/sprite_packer - nao editar.\n#include \"assets/SpriteData.hpp\"\n\n"
                      "namespace pac {\nnamespace {\n");

    struct Entry { std::string name; int w, h; };
    std::vector<Entry> entries;

    for (size_t i = 0; i < files.size(); ++i) {
        int w = 0, h = 0, n = 0;
        unsigned char* px = stbi_load(files[i].string().c_str(), &w, &h, &n, 4);
        if (!px) {
            std::fprintf(stderr, "falha ao ler %s: %s\n", files[i].string().c_str(), stbi_failure_reason());
            std::fclose(out);
            return 1;
        }
        std::fprintf(out, "const std::uint8_t d%zu[] = {", i);
        const size_t total = static_cast<size_t>(w) * h * 4;
        for (size_t b = 0; b < total; ++b) {
            if (b % 24 == 0) std::fprintf(out, "\n");
            std::fprintf(out, "%u,", px[b]);
        }
        std::fprintf(out, "\n};\n");
        stbi_image_free(px);

        fs::path rel = fs::relative(files[i], root);
        rel.replace_extension();
        entries.push_back({rel.generic_string(), w, h});
    }

    std::fprintf(out, "} // namespace\n\nconst SpriteData kSprites[] = {\n");
    for (size_t i = 0; i < entries.size(); ++i)
        std::fprintf(out, "    {\"%s\", %d, %d, d%zu},\n", entries[i].name.c_str(), entries[i].w, entries[i].h, i);
    std::fprintf(out, "};\nconst int kSpriteCount = %zu;\n\n} // namespace pac\n", entries.size());
    std::fclose(out);

    std::printf("sprite_packer: %zu sprites -> %s\n", entries.size(), argv[2]);
    return 0;
}
