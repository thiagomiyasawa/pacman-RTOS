#pragma once
// A tabela kEmbeddedMaps e gerada no build pelo CMake a partir de maps/*.txt.
namespace pac {
struct EmbeddedMap {
    const char* name;
    const char* text;
};
extern const EmbeddedMap kEmbeddedMaps[];
extern const unsigned kEmbeddedMapCount;
} // namespace pac
