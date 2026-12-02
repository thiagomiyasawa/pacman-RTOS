// Ferramenta de build (roda no host): converte todos os .txt de uma pasta de mapas
// em arrays de bytes dentro de um .cpp. Uso: map_packer <pasta_maps> <saida.cpp>
// Os bytes sao emitidos como numeros (sem literais de string longos), o que evita
// limites de compiladores e problemas de escape; cada mapa termina com '\0'.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "uso: %s <pasta_maps> <saida.cpp>\n", argv[0]);
        return 1;
    }
    const fs::path root = argv[1];
    if (!fs::is_directory(root)) {
        std::fprintf(stderr, "pasta de mapas nao encontrada: %s\n", argv[1]);
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(root))
        if (e.is_regular_file() && e.path().extension() == ".txt") files.push_back(e.path());
    std::sort(files.begin(), files.end());

    std::FILE* out = std::fopen(argv[2], "w");
    if (!out) {
        std::fprintf(stderr, "nao foi possivel criar %s\n", argv[2]);
        return 1;
    }
    std::fprintf(out, "// GERADO por tools/map_packer - nao editar.\n#include \"assets/MapData.hpp\"\n\n"
                      "namespace pac {\nnamespace {\n");

    std::vector<std::string> names;
    for (size_t i = 0; i < files.size(); ++i) {
        std::ifstream f(files[i], std::ios::binary);
        if (!f) {
            std::fprintf(stderr, "falha ao ler %s\n", files[i].string().c_str());
            std::fclose(out);
            return 1;
        }
        const std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

        std::fprintf(out, "const char m%zu[] = {", i);
        for (size_t b = 0; b < text.size(); ++b) {
            if (b % 24 == 0) std::fprintf(out, "\n");
            std::fprintf(out, "%d,", static_cast<int>(static_cast<signed char>(text[b])));
        }
        std::fprintf(out, "\n0};\n"); // terminador nulo
        names.push_back(files[i].filename().generic_string());
    }

    std::fprintf(out, "} // namespace\n\nconst EmbeddedMap kEmbeddedMaps[] = {\n");
    for (size_t i = 0; i < names.size(); ++i) std::fprintf(out, "    {\"%s\", m%zu},\n", names[i].c_str(), i);
    std::fprintf(out, "};\nconst unsigned kEmbeddedMapCount = %zu;\n\n} // namespace pac\n", names.size());
    std::fclose(out);

    std::printf("map_packer: %zu mapas -> %s\n", names.size(), argv[2]);
    return 0;
}
