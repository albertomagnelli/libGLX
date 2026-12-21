#include "GimpGold.hpp"

#include "FontGenerator.hpp"

#include <GLX/Image.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#if defined(_WIN32)
#include <process.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fontgen {
namespace {

struct ManifestGlyph {
    u32 codepoint{0};
    i32 cellX{0};
    i32 cellY{0};
    i32 cellWidth{0};
    i32 cellHeight{0};
    i32 bodyX{0};
    i32 bodyY{0};
};

struct Manifest {
    i32 width{0};
    i32 height{0};
    f32 size{0.0f};
    std::vector<ManifestGlyph> glyphs;
};

[[noreturn]] void Throw(const std::string& message) {
    throw std::runtime_error(message);
}

std::string FormatFloat(const f32 value) {
    std::ostringstream stream;
    stream.precision(6);
    stream << value;
    return stream.str();
}

std::string ReadTextFile(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    if (!input) return {};
    return std::string((std::istreambuf_iterator<char>(input)),
                       std::istreambuf_iterator<char>());
}

Manifest ReadManifest(const std::filesystem::path& file) {
    std::ifstream input(file);
    if (!input) {
        Throw("GIMP-Manifest konnte nicht gelesen werden: " + file.string());
    }

    Manifest manifest;
    bool headerSeen = false;
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty() || line.front() == '#') continue;
        std::istringstream stream(line);
        std::string keyword;
        stream >> keyword;
        if (!headerSeen) {
            if (keyword != "sglfont-atlas") {
                Throw("Ungueltige Manifest-Kopfzeile: " + file.string());
            }
            i32 version = 0;
            stream >> version;
            if (stream.fail() || version != 1) {
                Throw("Unbekannte Manifest-Version: " + file.string());
            }
            headerSeen = true;
            continue;
        }
        if (keyword == "image") {
            stream >> manifest.width >> manifest.height;
            if (stream.fail() || manifest.width <= 0 || manifest.height <= 0) {
                Throw("Ungueltige Atlasgroesse im Manifest: " + file.string());
            }
        } else if (keyword == "size") {
            stream >> manifest.size;
            if (stream.fail() || manifest.size <= 0.0f ||
                !std::isfinite(manifest.size)) {
                Throw("Ungueltige Schriftgroesse im Manifest: " + file.string());
            }
        } else if (keyword == "glyph") {
            ManifestGlyph glyph;
            stream >> glyph.codepoint >> glyph.cellX >> glyph.cellY >>
                glyph.cellWidth >> glyph.cellHeight >> glyph.bodyX >>
                glyph.bodyY;
            if (stream.fail() || glyph.cellWidth <= 0 || glyph.cellHeight <= 0) {
                Throw("Ungueltiger Glypheneintrag im Manifest: " + file.string());
            }
            manifest.glyphs.push_back(glyph);
        } else {
            Throw("Unbekannter Manifest-Schluessel '" + keyword + "': " +
                  file.string());
        }
    }

    if (!headerSeen || manifest.width <= 0 || manifest.height <= 0 ||
        manifest.glyphs.empty()) {
        Throw("Unvollstaendiges GIMP-Manifest: " + file.string());
    }
    return manifest;
}

class TempDirectory {
public:
    TempDirectory() {
        const auto base = std::filesystem::temp_directory_path();
        const auto stamp = static_cast<u64>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        for (u32 attempt = 0; attempt < 100; ++attempt) {
            auto candidate =
                base / ("glx-fontgen-" + std::to_string(stamp) + "-" +
                        std::to_string(attempt));
            std::error_code error;
            if (std::filesystem::create_directory(candidate, error)) {
                m_path = std::move(candidate);
                return;
            }
        }
        Throw("Temporaeres Verzeichnis fuer den GIMP-Lauf konnte nicht "
              "angelegt werden.");
    }

    ~TempDirectory() {
        if (!m_path.empty()) {
            std::error_code error;
            std::filesystem::remove_all(m_path, error);
        }
    }

    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& Get() const noexcept {
        return m_path;
    }

private:
    std::filesystem::path m_path;
};

struct ProcessResult {
    int exitCode{1};
    std::string output;
};

ProcessResult RunProcess(
    const std::string& executable, const std::vector<std::string>& arguments,
    const std::vector<std::pair<std::string, std::string>>& environment,
    const std::filesystem::path& logFile) {
    ProcessResult result;

#if defined(_WIN32)
    std::vector<std::string> saved;
    std::vector<bool> existed;
    saved.reserve(environment.size());
    existed.reserve(environment.size());
    for (const auto& [name, value] : environment) {
        (void)value;
        const char* old = std::getenv(name.c_str());
        existed.push_back(old != nullptr);
        saved.push_back(old != nullptr ? std::string(old) : std::string());
    }
    for (const auto& [name, value] : environment) {
        _putenv_s(name.c_str(), value.c_str());
    }

    std::vector<const char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const std::string& argument : arguments) {
        argv.push_back(argument.c_str());
    }
    argv.push_back(nullptr);

    const intptr_t code =
        _spawnvp(_P_WAIT, executable.c_str(), argv.data());

    for (std::size_t index = 0; index < environment.size(); ++index) {
        if (existed[index]) {
            _putenv_s(environment[index].first.c_str(), saved[index].c_str());
        } else {
            _putenv_s(environment[index].first.c_str(), "");
        }
    }
#else
    const pid_t pid = fork();
    if (pid < 0) {
        Throw(std::string("GIMP-Prozess konnte nicht gestartet werden: ") +
              std::strerror(errno));
    }
    if (pid == 0) {
        const int fd = open(logFile.c_str(),
                            O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) {
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
        for (const auto& [name, value] : environment) {
            setenv(name.c_str(), value.c_str(), 1);
        }
        const char* existingPath = std::getenv("PATH");
        std::string path = "/usr/bin:/bin:/usr/local/bin";
        if (existingPath != nullptr && existingPath[0] != '\0') {
            path += ':';
            path += existingPath;
        }
        setenv("PATH", path.c_str(), 1);

        std::vector<char*> argv;
        argv.reserve(arguments.size() + 1);
        for (const std::string& argument : arguments) {
            argv.push_back(const_cast<char*>(argument.c_str()));
        }
        argv.push_back(nullptr);
        execvp(executable.c_str(), argv.data());
        _exit(127);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            Throw(std::string("Warten auf GIMP fehlgeschlagen: ") +
                  std::strerror(errno));
        }
    }
    if (WIFEXITED(status)) {
        result.exitCode = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        result.exitCode = 128 + WTERMSIG(status);
    } else {
        result.exitCode = 1;
    }
#endif

    result.output = ReadTextFile(logFile);
    if (result.output.size() > 8192) {
        result.output = result.output.substr(result.output.size() - 8192);
    }
    return result;
}

void AppendUtf8(std::string& out, const u32 codepoint) {
    if (codepoint < 0x80u) {
        out.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else if (codepoint < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
}

std::vector<u32> PrintableCodepoints(const glx::FontBinaryData& font) {
    std::vector<u32> result;
    result.reserve(font.glyphs.size());
    for (const glx::FontBinaryGlyph& glyph : font.glyphs) {
        const u32 codepoint = glyph.codepoint;
        if (codepoint < 0x20u ||
            (codepoint >= 0x7Fu && codepoint <= 0x9Fu)) {
            continue;
        }
        result.push_back(codepoint);
    }
    return result;
}

}  // namespace

std::filesystem::path DefaultGimpScriptPath() {
    for (const char* name :
         {"GLX_GIMP_ATLAS_SCRIPT", "SGL_GIMP_ATLAS_SCRIPT"}) {
        if (const char* fromEnvironment = std::getenv(name);
            fromEnvironment != nullptr && fromEnvironment[0] != '\0') {
            return fromEnvironment;
        }
    }
#ifdef GLX_FONTGEN_GIMP_SCRIPT
    return GLX_FONTGEN_GIMP_SCRIPT;
#elif defined(SGL_FONTGEN_GIMP_SCRIPT)
    return SGL_FONTGEN_GIMP_SCRIPT;
#else
    return {};
#endif
}

GimpGoldResult LoadGimpGoldFont(const GimpGoldRequest& request,
                                const std::span<const u32> codepoints) {
    if (request.input.empty()) {
        Throw("Eingabeschrift fehlt.");
    }
    if (!std::filesystem::exists(request.input)) {
        Throw("Eingabeschrift nicht gefunden: " + request.input.string());
    }
    if (request.script.empty() || !std::filesystem::exists(request.script)) {
        Throw("GIMP-Skript nicht gefunden: " +
              (request.script.empty() ? std::string("<nicht gesetzt>")
                                      : request.script.string()));
    }
    if (request.size <= 0.0f || !std::isfinite(request.size)) {
        Throw("Ungueltige Schriftgroesse fuer den Farbfont.");
    }

    // Metriken, Advances, Kerning und Fallback aus dem normalen Bitmap-Face.
    const GeneratedAtlasFont source =
        GenerateBitmapFace(request.input, request.size, codepoints);
    const glx::FontBinaryData& sourceBinary = source.binary;
    const std::vector<u32> actualCodepoints =
        PrintableCodepoints(sourceBinary);
    if (actualCodepoints.empty()) {
        Throw("Die Schrift enthaelt keine darstellbaren Glyphen.");
    }

    std::string characters;
    for (const u32 codepoint : actualCodepoints) {
        AppendUtf8(characters, codepoint);
    }

    TempDirectory temp;
    const auto atlasFile = temp.Get() / "atlas.png";
    const auto manifestFile = temp.Get() / "atlas.manifest";
    const auto logFile = temp.Get() / "gimp.log";

    std::vector<std::pair<std::string, std::string>> environment =
        request.environment;
    const auto setEnvironment = [&environment](const std::string& name,
                                               const std::string& value) {
        for (auto& [existingName, existingValue] : environment) {
            if (existingName == name) {
                existingValue = value;
                return;
            }
        }
        environment.emplace_back(name, value);
    };
    setEnvironment("ATLAS_SCRIPT",
                   std::filesystem::absolute(request.script).string());
    setEnvironment("ATLAS_FONT",
                   std::filesystem::absolute(request.input).string());
    setEnvironment("ATLAS_OUT", std::filesystem::absolute(atlasFile).string());
    setEnvironment("ATLAS_MANIFEST",
                   std::filesystem::absolute(manifestFile).string());
    setEnvironment("ATLAS_SGL", "1");
    setEnvironment("ATLAS_CHARS", characters);
    setEnvironment("ATLAS_SIZE", FormatFloat(request.size));

    const std::string executable =
        request.gimp.empty() ? std::string("gimp") : request.gimp.string();
    const std::vector<std::string> arguments = {
        executable,
        "-n",
        "-i",
        "-c",
        "--no-splash",
        "--batch-interpreter=python-fu-eval",
        "-b",
        "exec(open(__import__(\"os\").environ[\"ATLAS_SCRIPT\"], "
        "encoding=\"utf-8\").read())",
        "--quit",
    };
    const ProcessResult process =
        RunProcess(executable, arguments, environment, logFile);
    if (process.exitCode != 0) {
        Throw("GIMP-Batchlauf fehlgeschlagen (Exit-Code " +
              std::to_string(process.exitCode) + ")." +
              (process.output.empty() ? std::string()
                                      : "\n" + process.output));
    }
    if (!std::filesystem::exists(atlasFile) ||
        !std::filesystem::exists(manifestFile)) {
        Throw("GIMP hat keinen vollstaendigen Atlas erzeugt." +
              (process.output.empty() ? std::string()
                                      : "\n" + process.output));
    }

    const Manifest manifest = ReadManifest(manifestFile);
    glx::LoadOptions loadOptions;
    loadOptions.forceFormat = glx::ImageFormat::Rgba;
    glx::Image atlas = glx::ImageIO::Load(atlasFile, loadOptions);
    if (atlas.getWidth() != manifest.width ||
        atlas.getHeight() != manifest.height) {
        Throw("GIMP-Atlas und Manifest haben unterschiedliche Groessen.");
    }

    std::unordered_map<u32, const ManifestGlyph*> entries;
    entries.reserve(manifest.glyphs.size());
    for (const ManifestGlyph& glyph : manifest.glyphs) {
        entries[glyph.codepoint] = &glyph;
    }
    std::unordered_map<u32, const glx::FontBinaryGlyph*> sourceGlyphs;
    sourceGlyphs.reserve(sourceBinary.glyphs.size());
    for (const glx::FontBinaryGlyph& glyph : sourceBinary.glyphs) {
        sourceGlyphs[glyph.codepoint] = &glyph;
    }

    struct CroppedGlyph {
        glx::FontBinaryGlyph glyph;
        i32 sourceX{0};
        i32 sourceY{0};
        i32 width{0};
        i32 height{0};
        i32 packedX{0};
        i32 packedY{0};
    };

    GimpGoldResult result;
    glx::FontBinaryData& color = result.binary;
    color.family = sourceBinary.family;
    color.header.kind = static_cast<u32>(glx::FontBinaryKind::Color);
    color.header.flags = 0;
    color.header.fallback = sourceBinary.header.fallback;
    color.header.unitsPerEm = sourceBinary.header.unitsPerEm;
    color.header.emSize = sourceBinary.header.emSize;
    color.header.ascent = sourceBinary.header.ascent;
    color.header.descent = sourceBinary.header.descent;
    color.header.lineHeight = sourceBinary.header.lineHeight;
    color.header.spread = 0.f;
    color.header.faceCount = 1;

    const i32 atlasWidth = atlas.getWidth();
    const i32 atlasHeight = atlas.getHeight();
    std::vector<CroppedGlyph> croppedGlyphs;
    croppedGlyphs.reserve(actualCodepoints.size());
    for (const u32 codepoint : actualCodepoints) {
        const auto found = entries.find(codepoint);
        if (found == entries.end()) {
            std::ostringstream code;
            code << std::uppercase << std::hex << codepoint;
            Throw("Glyphe U+" + code.str() + " fehlt im GIMP-Manifest.");
        }
        const auto sourceFound = sourceGlyphs.find(codepoint);
        if (sourceFound == sourceGlyphs.end()) continue;
        const glx::FontBinaryGlyph& sourceGlyph = *sourceFound->second;
        const ManifestGlyph& placement = *found->second;

        CroppedGlyph cropped;
        cropped.glyph.codepoint = codepoint;
        cropped.glyph.advance = sourceGlyph.advance;

        const i32 minX = std::clamp(placement.cellX, 0, atlasWidth);
        const i32 minY = std::clamp(placement.cellY, 0, atlasHeight);
        const i32 maxX = std::clamp(
            placement.cellX + placement.cellWidth, 0, atlasWidth);
        const i32 maxY = std::clamp(
            placement.cellY + placement.cellHeight, 0, atlasHeight);

        i32 left = maxX;
        i32 top = maxY;
        i32 right = minX - 1;
        i32 bottom = minY - 1;
        for (i32 y = minY; y < maxY; ++y) {
            for (i32 x = minX; x < maxX; ++x) {
                if (atlas.getChannel(x, y, 3) == 0) continue;
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x);
                bottom = std::max(bottom, y);
            }
        }

        if (right >= left && bottom >= top) {
            cropped.sourceX = left;
            cropped.sourceY = top;
            cropped.width = right - left + 1;
            cropped.height = bottom - top + 1;
            cropped.glyph.bearing.x =
                sourceGlyph.bearing.x +
                static_cast<f32>(left - placement.bodyX);
            cropped.glyph.bearing.y =
                sourceBinary.header.ascent +
                static_cast<f32>(placement.bodyY - top);
        }
        croppedGlyphs.push_back(cropped);
    }

    // Die GIMP-Zellen enthalten grossen transparenten Rand. Die sichtbaren
    // Glyphen kompakt in einen eigenen Atlas packen, damit Vorschau und
    // .sglfont-Atlas kompakt und massstabsgleich zum Bitmap-Atlas sind.
    constexpr i32 kPackedWidth = 1024;
    constexpr i32 kPackedPadding = 4;
    i32 penX = kPackedPadding;
    i32 penY = kPackedPadding;
    i32 rowHeight = 0;
    for (CroppedGlyph& cropped : croppedGlyphs) {
        if (cropped.width <= 0 || cropped.height <= 0) continue;
        if (cropped.width > kPackedWidth - 2 * kPackedPadding) {
            Throw("GIMP-Glyphe ist zu breit fuer den Farb-Atlas.");
        }
        if (penX + cropped.width + kPackedPadding > kPackedWidth) {
            penX = kPackedPadding;
            penY += rowHeight + kPackedPadding;
            rowHeight = 0;
        }
        cropped.packedX = penX;
        cropped.packedY = penY;
        penX += cropped.width + kPackedPadding;
        rowHeight = std::max(rowHeight, cropped.height);
    }
    const i32 packedHeight = penY + rowHeight + kPackedPadding;
    if (packedHeight <= 0 || packedHeight > 8192) {
        Throw("GIMP-Farbatlas passt nicht in die maximale Atlasgroesse.");
    }
    glx::Image packedAtlas(kPackedWidth, packedHeight, glx::ImageFormat::Rgba, 0);
    for (CroppedGlyph& cropped : croppedGlyphs) {
        if (cropped.width > 0 && cropped.height > 0) {
            cropped.glyph.atlas = glx::FontGlyphRect{
                static_cast<f32>(cropped.packedX),
                static_cast<f32>(cropped.packedY),
                static_cast<f32>(cropped.width),
                static_cast<f32>(cropped.height)};
            for (i32 row = 0; row < cropped.height; ++row) {
                const u8* const sourceRow =
                    atlas.getData() +
                    (static_cast<std::size_t>(cropped.sourceY + row) *
                         static_cast<std::size_t>(atlasWidth) +
                     static_cast<std::size_t>(cropped.sourceX)) *
                        4;
                u8* const targetRow =
                    packedAtlas.getScanline(cropped.packedY + row) +
                    static_cast<std::size_t>(cropped.packedX) * 4;
                std::memcpy(targetRow, sourceRow,
                            static_cast<std::size_t>(cropped.width) * 4);
            }
        }
        color.glyphs.push_back(cropped.glyph);
    }

    color.kerning = sourceBinary.kerning;
    color.atlasPng =
        glx::ImageIO::Encode(packedAtlas, glx::ImageFileFormat::Png);
    color.header.glyphCount = static_cast<u32>(color.glyphs.size());
    color.header.kerningCount = static_cast<u32>(color.kerning.size());
    color.header.payloadBytes = static_cast<u32>(color.atlasPng.size());
    if (color.glyphs.empty()) {
        Throw("GIMP-Farbfont enthaelt keine Glyphen.");
    }
    result.atlas = std::move(packedAtlas);
    return result;
}

}  // namespace fontgen
