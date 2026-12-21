// GLX FontGen – grafischer Font-Generator mit Dear ImGui und libGLX.
//
// Erzeugt aus einer TTF/OTF-Datei Bitmap-, SDF- und Farb-Bitmap-Schriften im
// .sglfont-Format, zeigt die drei Atlanten als Vorschau und speichert die
// Dateien im gewählten Ausgabeverzeichnis.
#include "FontGenerator.hpp"

#include <GLX/Font.hpp>
#include <GLX/FontBinary.hpp>
#include <GLX/Glx.hpp>
#include <GLX/Image.hpp>
#include <GLX/Texture.hpp>
#include <GLX/backend/glx.h>
#include <glad/gl.h>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

enum class BrowserTarget { None, FontFile, OutputDirectory };

struct BrowserEntry {
    std::string name;
    bool directory{false};
    std::uintmax_t size{0};
};

struct AppState {
    std::string inputPath;
    std::string outputDir;
    std::string bitmapSizesText{"10,13,17,25"};
    f32 fontSize{32.f};  // SDF atlas size
    f32 spread{0.f};
    fontgen::ColorStyle colorStyle;

    bool previewDirty{false};
    double dirtySince{0.0};
    bool hasGenerated{false};
    fontgen::GeneratedFontSet generated;
    std::vector<glx::Texture2d> bitmapTextures;
    std::vector<glx::Texture2d> sdfTextures;
    std::vector<glx::Texture2d> colorTextures;
    int bitmapPreviewIndex{-1};
    int colorPreviewIndex{-1};

    std::string status{
        "Select a .ttf/.otf font file to generate and preview fonts."};
    bool statusError{false};

    BrowserTarget browserTarget{BrowserTarget::None};
    bool openBrowserPopup{false};
    std::filesystem::path browserDirectory;
    std::string browserSelection;
    std::vector<BrowserEntry> browserEntries;
    bool browserError{false};
};

std::string lowercase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](const unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    return text;
}

bool isFontFile(const std::filesystem::path& file) {
    const std::string ext = lowercase(file.extension().string());
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".otc";
}

void refreshBrowser(AppState& state) {
    state.browserEntries.clear();
    state.browserSelection.clear();
    state.browserError = false;

    std::error_code error;
    std::filesystem::directory_iterator iterator(state.browserDirectory, error);
    if (error) {
        state.browserError = true;
        return;
    }

    for (const std::filesystem::directory_entry& entry : iterator) {
        std::error_code entryError;
        if (!entry.is_directory(entryError) &&
            !entry.is_regular_file(entryError)) {
            continue;
        }
        BrowserEntry item;
        item.name = entry.path().filename().string();
        item.directory = entry.is_directory(entryError);
        if (!item.directory) {
            if (state.browserTarget == BrowserTarget::FontFile &&
                !isFontFile(entry.path())) {
                continue;
            }
            std::error_code sizeError;
            item.size = entry.file_size(sizeError);
        }
        state.browserEntries.push_back(std::move(item));
    }

    std::sort(state.browserEntries.begin(), state.browserEntries.end(),
              [](const BrowserEntry& left, const BrowserEntry& right) {
                  if (left.directory != right.directory) {
                      return left.directory > right.directory;
                  }
                  return lowercase(left.name) < lowercase(right.name);
              });
}

void navigateBrowser(AppState& state,
                     const std::filesystem::path& directory) {
    std::error_code error;
    std::filesystem::path absolute = std::filesystem::weakly_canonical(directory, error);
    if (error) {
        absolute = directory;
    }
    state.browserDirectory = absolute;
    refreshBrowser(state);
}

void openBrowser(AppState& state, const BrowserTarget target) {
    std::filesystem::path start;
    if (target == BrowserTarget::FontFile) {
        const std::filesystem::path input(state.inputPath);
        if (std::filesystem::is_regular_file(input)) {
            start = input.parent_path();
        } else if (std::filesystem::is_directory(input)) {
            start = input;
        }
    } else {
        const std::filesystem::path output(state.outputDir);
        if (std::filesystem::is_directory(output)) {
            start = output;
        }
    }
    if (start.empty() || !std::filesystem::exists(start)) {
        start = std::filesystem::current_path();
    }
    state.browserTarget = target;
    navigateBrowser(state, start);
    state.openBrowserPopup = true;
}

void markPreviewDirty(AppState& state, const double now) {
    state.previewDirty = true;
    state.dirtySince = now;
}

bool parseBitmapSizes(const std::string_view text, std::vector<f32>& sizes,
                       std::string& error) {
    sizes.clear();
    std::size_t position = 0;
    const auto isSeparator = [](const char c) {
        return c == ',' || c == ';' ||
               std::isspace(static_cast<unsigned char>(c)) != 0;
    };
    while (position < text.size()) {
        while (position < text.size() && isSeparator(text[position])) {
            ++position;
        }
        if (position >= text.size()) {
            break;
        }
        const std::size_t start = position;
        while (position < text.size() && !isSeparator(text[position])) {
            ++position;
        }
        const std::string token(text.substr(start, position - start));
        char* end = nullptr;
        errno = 0;
        const f32 value = std::strtof(token.c_str(), &end);
        if (errno != 0 || end == token.c_str() || *end != '\0' ||
            !std::isfinite(value) || value < 1.f || value > 512.f) {
            error = "Invalid bitmap font size: " + token;
            return false;
        }
        sizes.push_back(value);
    }
    if (sizes.empty()) {
        error = "Enter at least one bitmap font size (for example 10,13,17,25).";
        return false;
    }
    std::sort(sizes.begin(), sizes.end());
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    return true;
}

bool colorEdit3(const char* label, glx::Color& color) {
    float rgb[3] = {static_cast<float>(color.r) / 255.f,
                    static_cast<float>(color.g) / 255.f,
                    static_cast<float>(color.b) / 255.f};
    if (!ImGui::ColorEdit3(label, rgb,
                           ImGuiColorEditFlags_DisplayRGB |
                               ImGuiColorEditFlags_InputRGB |
                               ImGuiColorEditFlags_NoAlpha)) {
        return false;
    }
    const auto toByte = [](const float value) {
        return static_cast<u8>(
            std::lround(std::clamp(value, 0.f, 1.f) * 255.f));
    };
    color.r = toByte(rgb[0]);
    color.g = toByte(rgb[1]);
    color.b = toByte(rgb[2]);
    return true;
}

std::string formatSizes(const std::vector<f32>& sizes) {
    std::string text;
    char buffer[32];
    for (const f32 size : sizes) {
        if (!text.empty()) {
            text += ", ";
        }
        std::snprintf(buffer, sizeof(buffer), "%.4g", static_cast<double>(size));
        text += buffer;
    }
    return text;
}

glx::Texture2d makePreviewTexture(const glx::Image& atlas) {
    const glx::Image display =
        atlas.getFormat() == glx::ImageFormat::Rgba
            ? atlas
            : atlas.converted(glx::ImageFormat::Rgba);
    glx::TextureOptions options;
    options.wrapS = glx::TextureWrap::ClampToEdge;
    options.wrapT = glx::TextureWrap::ClampToEdge;
    options.minFilter = glx::TextureFilter::Linear;
    options.magFilter = glx::TextureFilter::Linear;
    options.mipmaps = glx::MipmapMode::None;
    return glx::Texture2d::FromImage(display, options);
}

void rebuildPreviews(AppState& state) {
    if (state.inputPath.empty()) {
        state.hasGenerated = false;
        state.bitmapTextures.clear();
        state.sdfTextures.clear();
        state.colorTextures.clear();
        state.status = "No font file selected.";
        state.statusError = true;
        state.previewDirty = false;
        return;
    }
    try {
        std::vector<f32> bitmapSizes;
        std::string parseError;
        if (!parseBitmapSizes(state.bitmapSizesText, bitmapSizes, parseError)) {
            throw std::runtime_error(parseError);
        }
        const std::filesystem::path input(state.inputPath);
        fontgen::GeneratedFontSet generated = fontgen::GenerateFonts(
            input, bitmapSizes, state.fontSize, state.spread, state.colorStyle);
        std::vector<glx::Texture2d> bitmapTextures;
        bitmapTextures.reserve(generated.bitmap.faces.size());
        for (const fontgen::GeneratedFace& face : generated.bitmap.faces) {
            bitmapTextures.push_back(makePreviewTexture(face.atlas));
        }
        std::vector<glx::Texture2d> colorTextures;
        colorTextures.reserve(generated.color.faces.size());
        for (const fontgen::GeneratedFace& face : generated.color.faces) {
            colorTextures.push_back(makePreviewTexture(face.atlas));
        }
        std::vector<glx::Texture2d> sdfTextures;
        sdfTextures.reserve(generated.sdf.faces.size());
        for (const fontgen::GeneratedFace& face : generated.sdf.faces) {
            sdfTextures.push_back(makePreviewTexture(face.atlas));
        }

        state.generated = std::move(generated);
        state.bitmapTextures = std::move(bitmapTextures);
        state.sdfTextures = std::move(sdfTextures);
        state.colorTextures = std::move(colorTextures);
        if (state.bitmapPreviewIndex < 0) {
            state.bitmapPreviewIndex =
                static_cast<int>(state.bitmapTextures.size()) - 1;
        } else {
            state.bitmapPreviewIndex = std::clamp(
                state.bitmapPreviewIndex, 0,
                static_cast<int>(state.bitmapTextures.size()) - 1);
        }
        if (state.colorPreviewIndex < 0) {
            state.colorPreviewIndex =
                static_cast<int>(state.colorTextures.size()) - 1;
        } else {
            state.colorPreviewIndex = std::clamp(
                state.colorPreviewIndex, 0,
                static_cast<int>(state.colorTextures.size()) - 1);
        }
        state.hasGenerated = true;
        state.status = "Preview updated for '" + state.generated.family +
                       "' (bitmap sizes: " +
                       formatSizes(state.generated.bitmap.binary.availableSizes()) +
                       " px).";
        state.statusError = false;
    } catch (const std::exception& error) {
        state.hasGenerated = false;
        state.bitmapTextures.clear();
        state.sdfTextures.clear();
        state.colorTextures.clear();
        state.status = error.what();
        state.statusError = true;
    }
    state.previewDirty = false;
}

void writeBytes(const std::filesystem::path& file,
                const std::vector<u8>& bytes) {
    std::ofstream output(file, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("Could not write file: " + file.string());
    }
    if (!bytes.empty()) {
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
    }
    if (!output) {
        throw std::runtime_error("Could not write file: " + file.string());
    }
}

void saveGeneratedFonts(AppState& state) {
    if (!state.hasGenerated) {
        state.status = "Nothing to save. Generate a preview first.";
        state.statusError = true;
        return;
    }
    try {
        const std::filesystem::path input(state.inputPath);
        std::string stem = input.stem().string();
        if (stem.empty()) {
            stem = "font";
        }
        std::filesystem::path outputDir =
            state.outputDir.empty() ? std::filesystem::current_path()
                                    : std::filesystem::path(state.outputDir);
        std::filesystem::create_directories(outputDir);

        const auto saveOne = [&](const char* suffix,
                                 const fontgen::GeneratedAtlasFont& font) {
            const std::filesystem::path file =
                outputDir / (stem + suffix + ".sglfont");
            writeBytes(file, glx::SaveFontBinary(font.binary));
            return file;
        };
        const std::filesystem::path bitmapFile =
            saveOne("_bitmap", state.generated.bitmap);
        const std::filesystem::path sdfFile =
            saveOne("_sdf", state.generated.sdf);
        const std::filesystem::path colorFile =
            saveOne("_color", state.generated.color);

        state.status = "Saved " + bitmapFile.filename().string() + ", " +
                       sdfFile.filename().string() + " and " +
                       colorFile.filename().string() + " to " +
                       outputDir.string();
        state.statusError = false;
    } catch (const std::exception& error) {
        state.status = error.what();
        state.statusError = true;
    }
}

bool imGuiKeyForGlx(const int glxKey, ImGuiKey& result) {
    if (glxKey >= GLX_KEY_A && glxKey <= GLX_KEY_Z) {
        result = static_cast<ImGuiKey>(static_cast<int>(ImGuiKey_A) +
                                       (glxKey - GLX_KEY_A));
        return true;
    }
    if (glxKey >= GLX_KEY_0 && glxKey <= GLX_KEY_9) {
        result = static_cast<ImGuiKey>(static_cast<int>(ImGuiKey_0) +
                                       (glxKey - GLX_KEY_0));
        return true;
    }
    if (glxKey >= GLX_KEY_F1 && glxKey <= GLX_KEY_F12) {
        result = static_cast<ImGuiKey>(static_cast<int>(ImGuiKey_F1) +
                                       (glxKey - GLX_KEY_F1));
        return true;
    }
    if (glxKey >= GLX_KEY_KP_0 && glxKey <= GLX_KEY_KP_9) {
        result = static_cast<ImGuiKey>(static_cast<int>(ImGuiKey_Keypad0) +
                                       (glxKey - GLX_KEY_KP_0));
        return true;
    }

    switch (glxKey) {
        case GLX_KEY_SPACE: result = ImGuiKey_Space; return true;
        case GLX_KEY_APOSTROPHE: result = ImGuiKey_Apostrophe; return true;
        case GLX_KEY_COMMA: result = ImGuiKey_Comma; return true;
        case GLX_KEY_MINUS: result = ImGuiKey_Minus; return true;
        case GLX_KEY_PERIOD: result = ImGuiKey_Period; return true;
        case GLX_KEY_SLASH: result = ImGuiKey_Slash; return true;
        case GLX_KEY_SEMICOLON: result = ImGuiKey_Semicolon; return true;
        case GLX_KEY_EQUAL: result = ImGuiKey_Equal; return true;
        case GLX_KEY_LEFT_BRACKET: result = ImGuiKey_LeftBracket; return true;
        case GLX_KEY_BACKSLASH: result = ImGuiKey_Backslash; return true;
        case GLX_KEY_RIGHT_BRACKET: result = ImGuiKey_RightBracket; return true;
        case GLX_KEY_GRAVE_ACCENT: result = ImGuiKey_GraveAccent; return true;
        case GLX_KEY_ESCAPE: result = ImGuiKey_Escape; return true;
        case GLX_KEY_ENTER: result = ImGuiKey_Enter; return true;
        case GLX_KEY_TAB: result = ImGuiKey_Tab; return true;
        case GLX_KEY_BACKSPACE: result = ImGuiKey_Backspace; return true;
        case GLX_KEY_INSERT: result = ImGuiKey_Insert; return true;
        case GLX_KEY_DELETE: result = ImGuiKey_Delete; return true;
        case GLX_KEY_RIGHT: result = ImGuiKey_RightArrow; return true;
        case GLX_KEY_LEFT: result = ImGuiKey_LeftArrow; return true;
        case GLX_KEY_DOWN: result = ImGuiKey_DownArrow; return true;
        case GLX_KEY_UP: result = ImGuiKey_UpArrow; return true;
        case GLX_KEY_PAGE_UP: result = ImGuiKey_PageUp; return true;
        case GLX_KEY_PAGE_DOWN: result = ImGuiKey_PageDown; return true;
        case GLX_KEY_HOME: result = ImGuiKey_Home; return true;
        case GLX_KEY_END: result = ImGuiKey_End; return true;
        case GLX_KEY_CAPS_LOCK: result = ImGuiKey_CapsLock; return true;
        case GLX_KEY_SCROLL_LOCK: result = ImGuiKey_ScrollLock; return true;
        case GLX_KEY_NUM_LOCK: result = ImGuiKey_NumLock; return true;
        case GLX_KEY_PRINT_SCREEN: result = ImGuiKey_PrintScreen; return true;
        case GLX_KEY_PAUSE: result = ImGuiKey_Pause; return true;
        case GLX_KEY_KP_DECIMAL: result = ImGuiKey_KeypadDecimal; return true;
        case GLX_KEY_KP_DIVIDE: result = ImGuiKey_KeypadDivide; return true;
        case GLX_KEY_KP_MULTIPLY: result = ImGuiKey_KeypadMultiply; return true;
        case GLX_KEY_KP_SUBTRACT: result = ImGuiKey_KeypadSubtract; return true;
        case GLX_KEY_KP_ADD: result = ImGuiKey_KeypadAdd; return true;
        case GLX_KEY_KP_ENTER: result = ImGuiKey_KeypadEnter; return true;
        case GLX_KEY_KP_EQUAL: result = ImGuiKey_KeypadEqual; return true;
        case GLX_KEY_LEFT_SHIFT: result = ImGuiKey_LeftShift; return true;
        case GLX_KEY_LEFT_CONTROL: result = ImGuiKey_LeftCtrl; return true;
        case GLX_KEY_LEFT_ALT: result = ImGuiKey_LeftAlt; return true;
        case GLX_KEY_LEFT_SUPER: result = ImGuiKey_LeftSuper; return true;
        case GLX_KEY_RIGHT_SHIFT: result = ImGuiKey_RightShift; return true;
        case GLX_KEY_RIGHT_CONTROL: result = ImGuiKey_RightCtrl; return true;
        case GLX_KEY_RIGHT_ALT: result = ImGuiKey_RightAlt; return true;
        case GLX_KEY_RIGHT_SUPER: result = ImGuiKey_RightSuper; return true;
        case GLX_KEY_MENU: result = ImGuiKey_Menu; return true;
        default: return false;
    }
}

struct InputBridge {
    std::array<u8, glx::kKeyCount> keys{};
    std::array<u8, glx::kMouseButtonCount> mouseButtons{};

    void update(ImGuiIO& io, const glx::GlxInputState& input) {
        for (int key = 0; key <= GLX_KEY_LAST; ++key) {
            ImGuiKey imGuiKey = ImGuiKey_None;
            if (!imGuiKeyForGlx(key, imGuiKey)) {
                continue;
            }
            if (key < 0 || static_cast<std::size_t>(key) >= glx::kKeyCount) {
                continue;
            }
            const std::size_t index = static_cast<std::size_t>(key);
            if (input.keys[index] != keys[index]) {
                keys[index] = input.keys[index];
                io.AddKeyEvent(imGuiKey, keys[index] != 0);
            }
        }
        for (std::size_t button = 0;
             button < mouseButtons.size() && button < 3; ++button) {
            if (input.mouseButtons[button] != mouseButtons[button]) {
                mouseButtons[button] = input.mouseButtons[button];
                io.AddMouseButtonEvent(static_cast<int>(button),
                                       mouseButtons[button] != 0);
            }
        }
    }
};

void setClipboard(void*, const char* text) {
    if (text != nullptr) {
        glx::SetClipboardText(text);
    }
}

const char* getClipboard(void*) {
    static std::string clipboard;
    clipboard = glx::GetClipboardText();
    return clipboard.c_str();
}

int glxCursorForImGui(const ImGuiMouseCursor cursor) {
    switch (cursor) {
        case ImGuiMouseCursor_Arrow: return 1;          // arrow
        case ImGuiMouseCursor_TextInput: return 2;      // I-beam
        case ImGuiMouseCursor_ResizeAll: return 9;      // resize all
        case ImGuiMouseCursor_ResizeNS: return 6;       // resize NS
        case ImGuiMouseCursor_ResizeEW: return 5;       // resize EW
        case ImGuiMouseCursor_ResizeNESW: return 8;     // resize NESW
        case ImGuiMouseCursor_ResizeNWSE: return 7;     // resize NWSE
        case ImGuiMouseCursor_Hand: return 4;           // pointing hand
        case ImGuiMouseCursor_NotAllowed: return 10;    // not allowed
        default: return 0;                              // default
    }
}

void drawPreviewCard(const char* title, const fontgen::GeneratedAtlasFont& font,
                     const std::vector<glx::Texture2d>& textures,
                     int& selectedIndex, const ImU32 background) {
    ImGui::SeparatorText(title);
    ImGui::PushID(title);
    if (font.faces.empty() || font.binary.glyphs.empty()) {
        ImGui::TextUnformatted("No preview available.");
        ImGui::PopID();
        return;
    }

    const int faceCount = static_cast<int>(font.faces.size());
    selectedIndex = std::clamp(selectedIndex, 0, faceCount - 1);
    if (faceCount > 1) {
        ImGui::SetNextItemWidth(130.f);
        const std::string currentLabel = formatSizes({font.faces[selectedIndex].size}) + " px";
        if (ImGui::BeginCombo("Preview size", currentLabel.c_str())) {
            for (int i = 0; i < faceCount; ++i) {
                const std::string label = formatSizes({font.faces[i].size}) + " px";
                const bool selected = i == selectedIndex;
                if (ImGui::Selectable(label.c_str(), selected)) {
                    selectedIndex = i;
                }
                if (selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }
    }

    const fontgen::GeneratedFace& face = font.faces[selectedIndex];
    const std::size_t glyphCount =
        font.binary.faces.empty()
            ? font.binary.glyphs.size()
            : font.binary.faces[static_cast<std::size_t>(selectedIndex)].glyphs.size();
    ImGui::Text("%.4g px | %zu glyphs | atlas %dx%d%s",
                static_cast<double>(face.size), glyphCount,
                face.atlas.getWidth(), face.atlas.getHeight(),
                face.spread > 0.f ? " | SDF" : "");
    if (face.spread > 0.f) {
        ImGui::SameLine();
        ImGui::Text(" | spread %.1f px", static_cast<double>(face.spread));
    }
    const glx::Texture2d& texture = textures[static_cast<std::size_t>(selectedIndex)];
    if (!texture.isValid()) {
        ImGui::TextUnformatted("No preview available.");
        ImGui::PopID();
        return;
    }

    const ImVec2 available = ImGui::GetContentRegionAvail();
    const f32 maxWidth = std::max(64.f, available.x);
    const f32 maxHeight = 250.f;
    const f32 scale = std::min(maxWidth / static_cast<f32>(texture.getWidth()),
                               maxHeight / static_cast<f32>(texture.getHeight()));
    const ImVec2 size(
        std::max(1.f, static_cast<f32>(texture.getWidth()) * scale),
        std::max(1.f, static_cast<f32>(texture.getHeight()) * scale));
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* const drawList = ImGui::GetWindowDrawList();

    drawList->AddRectFilled(
        origin, ImVec2(origin.x + size.x, origin.y + size.y), background);

    const ImTextureID textureId = reinterpret_cast<ImTextureID>(
        static_cast<std::uintptr_t>(texture.getId()));
    drawList->AddImage(textureId, origin,
                       ImVec2(origin.x + size.x, origin.y + size.y));
    drawList->AddRect(origin,
                      ImVec2(origin.x + size.x, origin.y + size.y),
                      IM_COL32(90, 96, 112, 255));
    ImGui::Dummy(size);
    ImGui::PopID();
}

void renderBrowser(AppState& state) {
    if (state.openBrowserPopup) {
        ImGui::OpenPopup("##pathbrowser");
        state.openBrowserPopup = false;
    }
    if (state.browserTarget == BrowserTarget::None) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(640.f, 480.f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("##pathbrowser", nullptr,
                                ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }

    const bool selectDirectory =
        state.browserTarget == BrowserTarget::OutputDirectory;
    ImGui::TextUnformatted(selectDirectory ? "Select output directory"
                                           : "Select font file");
    ImGui::Separator();

    if (ImGui::Button("Up")) {
        const std::filesystem::path parent =
            state.browserDirectory.parent_path();
        if (!parent.empty() && parent != state.browserDirectory) {
            navigateBrowser(state, parent);
        }
    }
    ImGui::SameLine();
    ImGui::TextWrapped("%s", state.browserDirectory.string().c_str());
    ImGui::Separator();

    ImGui::BeginChild("##browserentries", ImVec2(0.f, -ImGui::GetFrameHeightWithSpacing() * 2.f), true);
    if (state.browserError) {
        ImGui::TextUnformatted("Directory cannot be read.");
    } else if (state.browserEntries.empty()) {
        ImGui::TextUnformatted("No matching entries.");
    } else {
        for (const BrowserEntry& entry : state.browserEntries) {
            const std::string label =
                entry.directory ? entry.name + "/" : entry.name;
            if (entry.directory) {
                if (ImGui::Selectable(label.c_str(), false,
                                      ImGuiSelectableFlags_AllowDoubleClick)) {
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        navigateBrowser(state,
                                        state.browserDirectory / entry.name);
                        break;
                    }
                }
            } else {
                const bool selected = state.browserSelection == entry.name;
                if (ImGui::Selectable(label.c_str(), selected,
                                      ImGuiSelectableFlags_AllowDoubleClick)) {
                    state.browserSelection = entry.name;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        state.inputPath =
                            (state.browserDirectory / entry.name).string();
                        markPreviewDirty(state, glxGetTime() - 1.0);
                        state.browserTarget = BrowserTarget::None;
                        ImGui::CloseCurrentPopup();
                        break;
                    }
                }
            }
        }
    }
    ImGui::EndChild();

    bool close = false;
    if (selectDirectory) {
        if (ImGui::Button("Select this folder")) {
            state.outputDir = state.browserDirectory.string();
            close = true;
        }
    } else {
        if (ImGui::Button("Open")) {
            if (!state.browserSelection.empty()) {
                state.inputPath =
                    (state.browserDirectory / state.browserSelection).string();
                markPreviewDirty(state, glxGetTime() - 1.0);
                close = true;
            }
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        close = true;
    }

    if (close) {
        state.browserTarget = BrowserTarget::None;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void renderApp(AppState& state, const double now) {
    const ImGuiViewport* const viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("##fontgen", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoNavFocus);

    ImGui::TextUnformatted("GLX FontGen");
    ImGui::SameLine();
    ImGui::TextDisabled("TTF/OTF -> Bitmap, SDF, Color Bitmap");
    ImGui::Separator();

    ImGui::BeginChild("##controls", ImVec2(390.f, 0.f), true);
    ImGui::SeparatorText("Input");
    ImGui::TextUnformatted("Font file (.ttf/.otf)");
    ImGui::SetNextItemWidth(-88.f);
    if (ImGui::InputTextWithHint("##fontpath", "font.ttf", &state.inputPath)) {
        markPreviewDirty(state, now);
    }
    ImGui::SameLine();
    if (ImGui::Button("Browse##font")) {
        openBrowser(state, BrowserTarget::FontFile);
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("Output directory");
    ImGui::SetNextItemWidth(-88.f);
    ImGui::InputTextWithHint("##outputdir", "output directory",
                             &state.outputDir);
    ImGui::SameLine();
    if (ImGui::Button("Browse##out")) {
        openBrowser(state, BrowserTarget::OutputDirectory);
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Generation");
    ImGui::TextUnformatted("Bitmap sizes (comma separated)");
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::InputTextWithHint("##bitmapsizes", "10,13,17,25",
                                 &state.bitmapSizesText)) {
        markPreviewDirty(state, now);
    }
    ImGui::TextUnformatted("SDF size");
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::SliderFloat("##fontsize", &state.fontSize, 8.f, 256.f,
                           "%.0f px", ImGuiSliderFlags_AlwaysClamp)) {
        markPreviewDirty(state, now);
    }
    ImGui::TextUnformatted("SDF spread (0 = auto)");
    ImGui::SetNextItemWidth(-1.f);
    if (ImGui::SliderFloat("##spread", &state.spread, 0.f, 32.f, "%.1f px",
                           ImGuiSliderFlags_AlwaysClamp)) {
        markPreviewDirty(state, now);
    }

    const auto markChanged = [&](const bool changed) {
        if (changed) {
            markPreviewDirty(state, now);
        }
    };

    ImGui::Spacing();
    ImGui::SeparatorText("Color Bitmap (GIMP Python script)");
    ImGui::TextDisabled("Uses gimp_gold_font_atlas.py (GIMP 3, Python-Fu).");
    if (ImGui::Button("Reset color style", ImVec2(-1.f, 0.f))) {
        state.colorStyle = fontgen::ColorStyle{};
        markPreviewDirty(state, now);
    }

    if (ImGui::CollapsingHeader("Characters & Background")) {
        ImGui::TextUnformatted("Characters (empty = standard)");
        markChanged(ImGui::InputTextWithHint(
            "##colorchars", "ASCII + Latin-1 + €",
            &state.colorStyle.characters));
        markChanged(colorEdit3("Preview background",
                               state.colorStyle.background));
    }
    if (ImGui::CollapsingHeader("Gold & Outline",
                                ImGuiTreeNodeFlags_DefaultOpen)) {
        markChanged(colorEdit3("Gold light", state.colorStyle.goldLight));
        markChanged(colorEdit3("Gold dark", state.colorStyle.goldDark));
        markChanged(colorEdit3("Outline color", state.colorStyle.outline));
        markChanged(ImGui::SliderInt("Outline px", &state.colorStyle.outlinePx,
                                     0, 24));
    }
    if (ImGui::CollapsingHeader("Bevel & Rim")) {
        markChanged(ImGui::SliderInt("Bevel px", &state.colorStyle.bevelPx, 0,
                                     24));
        markChanged(colorEdit3("Bevel dark", state.colorStyle.bevelDark));
        markChanged(ImGui::SliderFloat("Bevel dark opacity",
                                       &state.colorStyle.bevelDarkOpacity, 0.f,
                                       100.f, "%.0f%%"));
        markChanged(colorEdit3("Bevel light", state.colorStyle.bevelLight));
        markChanged(ImGui::SliderFloat("Bevel light opacity",
                                       &state.colorStyle.bevelLightOpacity, 0.f,
                                       100.f, "%.0f%%"));
        markChanged(ImGui::SliderInt("Rim px", &state.colorStyle.rimPx, 0, 24));
        markChanged(colorEdit3("Rim color", state.colorStyle.rim));
        markChanged(ImGui::SliderFloat("Rim opacity",
                                       &state.colorStyle.rimOpacity, 0.f,
                                       100.f, "%.0f%%"));
    }
    if (ImGui::CollapsingHeader("Shadow")) {
        markChanged(colorEdit3("Shadow color", state.colorStyle.shadow));
        markChanged(ImGui::SliderFloat("Shadow opacity",
                                       &state.colorStyle.shadowOpacity, 0.f,
                                       100.f, "%.0f%%"));
        markChanged(ImGui::SliderInt("Shadow dx", &state.colorStyle.shadowDx,
                                     -64, 64));
        markChanged(ImGui::SliderInt("Shadow dy", &state.colorStyle.shadowDy,
                                     -64, 64));
        markChanged(ImGui::SliderFloat("Shadow blur",
                                       &state.colorStyle.shadowBlur, 0.f, 32.f,
                                       "%.1f px"));
    }

    ImGui::Spacing();
    if (ImGui::Button("Refresh preview", ImVec2(-1.f, 0.f))) {
        rebuildPreviews(state);
    }
    ImGui::Spacing();
    if (ImGui::Button("Generate .sglfont files", ImVec2(-1.f, 0.f))) {
        if (state.previewDirty || !state.hasGenerated) {
            rebuildPreviews(state);
        }
        if (state.hasGenerated) {
            saveGeneratedFonts(state);
        }
    }

    ImGui::Spacing();
    ImGui::SeparatorText("Status");
    if (state.statusError) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 125, 125, 255));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(145, 225, 165, 255));
    }
    ImGui::TextWrapped("%s", state.status.c_str());
    ImGui::PopStyleColor();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##previews", ImVec2(0.f, 0.f), true);

    if (state.previewDirty && !ImGui::IsAnyItemActive() &&
        (now - state.dirtySince) > 0.15) {
        rebuildPreviews(state);
    }

    if (!state.hasGenerated) {
        ImGui::TextUnformatted("Atlas previews");
        ImGui::Spacing();
        ImGui::TextWrapped(
            "Choose a TTF/OTF font file on the left to generate and preview "
            "the normal bitmap, SDF bitmap and color bitmap atlases.");
    } else {
        ImGui::Text("Preview: %s  |  sizes: %s px  |  SDF: %.0f px",
                    state.generated.family.c_str(),
                    formatSizes(
                        state.generated.bitmap.binary.availableSizes())
                        .c_str(),
                    static_cast<double>(state.fontSize));
        int sdfPreviewIndex = 0;
        const ImU32 darkBackdrop = IM_COL32(20, 22, 28, 255);
        const glx::Color& bg = state.colorStyle.background;
        const ImU32 colorBackdrop =
            IM_COL32(bg.r, bg.g, bg.b, 255);
        drawPreviewCard("Normal Bitmap", state.generated.bitmap,
                        state.bitmapTextures, state.bitmapPreviewIndex,
                        darkBackdrop);
        drawPreviewCard("SDF Bitmap", state.generated.sdf,
                        state.sdfTextures, sdfPreviewIndex, darkBackdrop);
        drawPreviewCard("Color Bitmap", state.generated.color,
                        state.colorTextures, state.colorPreviewIndex,
                        colorBackdrop);
    }
    ImGui::EndChild();

    renderBrowser(state);

    ImGui::End();
}

void printUsage(const char* executable) {
    std::printf(
        "usage: %s [font-file] [output-directory]\n"
        "  Graphical .sglfont generator (bitmap, SDF, color bitmap).\n"
        "  --help    show this help\n",
        executable);
}

}  // namespace

int main(int argc, char** argv) {
    AppState state;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "--help" || argument == "-h") {
            printUsage(argv[0]);
            return 0;
        }
        if (state.inputPath.empty()) {
            state.inputPath = std::string(argument);
        } else if (state.outputDir.empty()) {
            state.outputDir = std::string(argument);
        }
    }

    glx::GlxInitHints hints;
    hints.width = 1280;
    hints.height = 800;
    hints.title = "GLX FontGen";
    hints.resizable = true;
    hints.samples = 0;
    hints.redBits = 8;
    hints.greenBits = 8;
    hints.blueBits = 8;
    hints.alphaBits = 8;
    const auto init = glx::InitGLX(hints);
    if (!init) {
        std::fprintf(stderr, "InitGLX failed: %s\n", init.error().c_str());
        return 1;
    }

    glx::SetExitKey(0);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    io.SetClipboardTextFn = setClipboard;
    io.GetClipboardTextFn = getClipboard;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(8.f, 8.f);
    style.FrameRounding = 3.f;
    style.GrabRounding = 3.f;

    if (!ImGui_ImplOpenGL3_Init("#version 450 core")) {
        std::fprintf(stderr, "ImGui OpenGL3 backend initialization failed.\n");
        ImGui::DestroyContext();
        return 1;
    }

    if (!state.inputPath.empty()) {
        markPreviewDirty(state, glxGetTime() - 1.0);
    }
    if (state.outputDir.empty()) {
        state.outputDir =
            (std::filesystem::current_path() / "generated_fonts").string();
    }

    InputBridge inputBridge;
    double previousTime = glxGetTime();
    while (!glx::WindowShouldClose()) {
        glx::BeginFrame();
        const double now = glxGetTime();
        const f32 deltaTime = std::clamp(
            static_cast<f32>(now - previousTime), 0.001f, 0.1f);
        previousTime = now;

        const glx::GlxInputState& input = glx::GetInputState();
        const i32 screenWidth = std::max(1, glx::GetScreenWidth());
        const i32 screenHeight = std::max(1, glx::GetScreenHeight());
        const i32 renderWidth = std::max(1, glx::GetRenderWidth());
        const i32 renderHeight = std::max(1, glx::GetRenderHeight());

        io.DisplaySize = ImVec2(static_cast<float>(screenWidth),
                                static_cast<float>(screenHeight));
        io.DisplayFramebufferScale =
            ImVec2(static_cast<float>(renderWidth) / static_cast<float>(screenWidth),
                   static_cast<float>(renderHeight) / static_cast<float>(screenHeight));
        io.DeltaTime = deltaTime;

        const ivec2 mouse = glx::GetMousePosition();
        io.AddMousePosEvent(static_cast<float>(mouse.x),
                            static_cast<float>(mouse.y));
        const ivec2 scroll = glx::GetMouseScroll();
        if (scroll.x != 0 || scroll.y != 0) {
            io.AddMouseWheelEvent(static_cast<float>(scroll.x),
                                  static_cast<float>(scroll.y));
        }
        inputBridge.update(io, input);
        while (const i32 codepoint = glx::GetCharPressed()) {
            io.AddInputCharacter(static_cast<unsigned int>(codepoint));
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui::NewFrame();
        renderApp(state, now);
        glx::SetMouseCursor(glxCursorForImGui(ImGui::GetMouseCursor()));
        ImGui::Render();

        glViewport(0, 0, renderWidth, renderHeight);
        glClearColor(0.055f, 0.065f, 0.09f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glxSwapBuffers(glx::GetGlxWindow());
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    return 0;
}
