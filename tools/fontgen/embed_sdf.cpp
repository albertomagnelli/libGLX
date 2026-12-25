// Erzeugt src/DefaultSdfFont.cpp aus einer TTF-Datei:
//   cmake --build build --target glx_embed_default_sdf
#include "FontGenerator.hpp"

#include <GLX/FontBinary.hpp>
#include <GLX/Logger.hpp>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>

int main(int argc, char** argv) {
    if (argc != 3) {
        LOG_ERROR("fontgen", "Aufruf: {} <font.ttf> <DefaultSdfFont.cpp>", argv[0]);
        return 2;
    }
    try {
        const auto font = fontgen::GenerateSdfFace(argv[1], 32.f);
        const std::vector<u8> bytes = glx::SaveFontBinary(font.binary);
        std::ofstream out(argv[2], std::ios::trunc);
        out << "//\n// Eingebetteter Standard-SDF-Font: " << font.binary.family
            << ", 32 px EM.\n// Generiert aus "
            << std::filesystem::path(argv[1]).filename().string()
            << " über das Target glx_embed_default_sdf; nicht von Hand ändern.\n"
            << "// Lizenz: third_party/fonts/DejaVuSans-LICENSE.txt\n//\n"
            << "#include \"GLX/DefaultSdfFont.hpp\"\n\n"
            << "namespace glx {\nnamespace {\n\nconstexpr u8 kDefaultSdfFontData[] = {\n";
        for (usize i = 0; i < bytes.size(); ++i) {
            char hex[8];
            std::snprintf(hex, sizeof(hex), "0x%02Xu,", bytes[i]);
            out << (i % 16 == 0 ? "    " : " ") << hex << (i % 16 == 15 ? "\n" : "");
        }
        out << "\n};\n\n}  // namespace\n\n"
            << "std::span<const u8> GetDefaultSdfFontData() noexcept {\n"
            << "    return {kDefaultSdfFontData, sizeof(kDefaultSdfFontData)};\n}\n\n"
            << "}  // namespace glx\n";
        if (!out) return 1;
        std::printf("%zu Bytes nach %s\n", bytes.size(), argv[2]);
    } catch (const std::exception& error) {
        LOG_ERROR("fontgen", "{}", error.what());
        return 1;
    }
    return 0;
}
