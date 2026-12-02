#include "adapters/FileMapAdapter.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace pac {

namespace {

// Acrescenta a `out` os .txt de uma pasta (nao recursivo), ordenados para que a ordem seja
// deterministica (o sistema de arquivos nao garante ordem na iteracao).
void addDirectory(const fs::path& dir, std::vector<std::string>& out) {
    std::vector<std::string> found;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.is_regular_file() && e.path().extension() == ".txt") found.push_back(e.path().string());
    std::sort(found.begin(), found.end());
    out.insert(out.end(), found.begin(), found.end());
}

} // namespace

std::vector<MapSource> FileMapAdapter::loadAll() {
    std::vector<std::string> files;
    for (const std::string& p : paths_) {
        if (fs::is_directory(p)) addDirectory(p, files);
        else files.push_back(p);
    }

    std::vector<MapSource> result;
    for (const std::string& path : files) {
        std::ifstream f(path, std::ios::binary);
        if (!f) {
            std::fprintf(stderr, "Aviso - nao foi possivel abrir '%s'\n", path.c_str());
            continue;
        }
        result.push_back({path, std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>())});
    }
    return result;
}

} // namespace pac
