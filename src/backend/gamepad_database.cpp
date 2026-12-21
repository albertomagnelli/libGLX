//
// SDL3-kompatible Gamepad-Datenbank (nur Daten, keine SDL-Runtime).
// Portiert aus der SGL-Core-Bibliothek und als C-Brücke in GLX eingebunden.
//
#include "gamepad_db.h"

#include <GLX/GamepadDatabaseData.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace GLX::detail
{
    namespace
    {
        using i32 = std::int32_t;
        using u8  = std::uint8_t;
        using u16 = std::uint16_t;
        using usize = std::size_t;

        enum class Button : i32
        {
            A = 0, B, X, Y, Back, Start, Guide,
            LeftStick, RightStick, LeftShoulder, RightShoulder,
            DPadUp, DPadRight, DPadDown, DPadLeft, Count = 16
        };

        enum class Axis : i32
        {
            LeftX = 0, LeftY, RightX, RightY, LeftTrigger, RightTrigger, Count
        };

        struct Mapping
        {
            std::string guid;
            std::string name;
            std::string platform;
            std::array<i32, static_cast<usize>(Button::Count)> buttons{};
            std::array<i32, static_cast<usize>(Axis::Count)> axes{};
            std::array<bool, static_cast<usize>(Axis::Count)> inverted{};
            std::array<u8, static_cast<usize>(Button::Count)> hatBits{};
            bool valid{false};
        };

        struct ButtonName { const char* name; Button button; };
        struct AxisName   { const char* name; Axis axis; };

        constexpr std::array<ButtonName, 11> kButtons{{
            {"a", Button::A}, {"b", Button::B}, {"x", Button::X}, {"y", Button::Y},
            {"back", Button::Back}, {"start", Button::Start}, {"guide", Button::Guide},
            {"leftstick", Button::LeftStick}, {"rightstick", Button::RightStick},
            {"leftshoulder", Button::LeftShoulder}, {"rightshoulder", Button::RightShoulder}
        }};

        constexpr std::array<ButtonName, 4> kHatButtons{{
            {"dpup", Button::DPadUp}, {"dpright", Button::DPadRight},
            {"dpdown", Button::DPadDown}, {"dpleft", Button::DPadLeft}
        }};

        constexpr std::array<AxisName, 6> kAxes{{
            {"leftx", Axis::LeftX}, {"lefty", Axis::LeftY},
            {"rightx", Axis::RightX}, {"righty", Axis::RightY},
            {"lefttrigger", Axis::LeftTrigger}, {"righttrigger", Axis::RightTrigger}
        }};

        // SGL-Buttonreihenfolge -> GLX/SDL-Gamecontroller-Reihenfolge.
        constexpr std::array<int, static_cast<usize>(Button::Count)> kGlxButton{{
            GLX_GAMEPAD_BUTTON_A, GLX_GAMEPAD_BUTTON_B,
            GLX_GAMEPAD_BUTTON_X, GLX_GAMEPAD_BUTTON_Y,
            GLX_GAMEPAD_BUTTON_BACK, GLX_GAMEPAD_BUTTON_START,
            GLX_GAMEPAD_BUTTON_GUIDE,
            GLX_GAMEPAD_BUTTON_LEFT_THUMB, GLX_GAMEPAD_BUTTON_RIGHT_THUMB,
            GLX_GAMEPAD_BUTTON_LEFT_BUMPER, GLX_GAMEPAD_BUTTON_RIGHT_BUMPER,
            GLX_GAMEPAD_BUTTON_DPAD_UP, GLX_GAMEPAD_BUTTON_DPAD_RIGHT,
            GLX_GAMEPAD_BUTTON_DPAD_DOWN, GLX_GAMEPAD_BUTTON_DPAD_LEFT, -1
        }};

        std::string trim(std::string text)
        {
            while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' '))
                text.pop_back();
            const auto first = text.find_first_not_of(' ');
            return first == std::string::npos ? std::string{} : text.substr(first);
        }

        bool parseIndexedValue(const std::string& value, char prefix, i32& index)
        {
            if (value.size() < 2 || value[0] != prefix)
                return false;
            usize cursor = 1;
            i32 number = 0;
            bool digitSeen = false;
            while (cursor < value.size() && value[cursor] >= '0' && value[cursor] <= '9')
            {
                number = number * 10 + (value[cursor] - '0');
                ++cursor;
                digitSeen = true;
            }
            if (!digitSeen)
                return false;
            index = number;
            return true;
        }

        bool loadStream(std::istream& stream, std::vector<Mapping>& target)
        {
            std::string line;
            while (std::getline(stream, line))
            {
                line = trim(std::move(line));
                if (line.empty() || line.front() == '#')
                    continue;

                std::vector<std::string> fields;
                usize start = 0;
                while (start <= line.size())
                {
                    const usize comma = line.find(',', start);
                    if (comma == std::string::npos)
                    {
                        fields.push_back(line.substr(start));
                        break;
                    }
                    fields.push_back(line.substr(start, comma - start));
                    start = comma + 1;
                }
                if (fields.size() < 3)
                    continue;

                Mapping mapping;
                mapping.guid = fields[0];
                mapping.name = fields[1];
                mapping.buttons.fill(-1);
                mapping.axes.fill(-1);
                mapping.inverted.fill(false);
                mapping.hatBits.fill(0);

                bool platformSeen = false;
                for (usize field = 2; field < fields.size(); ++field)
                {
                    const auto colon = fields[field].find(':');
                    if (colon == std::string::npos)
                        continue;
                    const std::string key = fields[field].substr(0, colon);
                    const std::string value = fields[field].substr(colon + 1);
                    if (key == "platform")
                    {
                        mapping.platform = value;
                        platformSeen = true;
                        continue;
                    }

                    i32 index = -1;
                    const bool inverted = !value.empty() && value.back() == '~';
                    if (parseIndexedValue(value, 'b', index))
                    {
                        for (const auto& entry : kButtons)
                        {
                            if (key == entry.name && index >= 0 &&
                                static_cast<usize>(index) < mapping.buttons.size())
                                mapping.buttons[static_cast<usize>(entry.button)] = index;
                        }
                    }
                    else if (parseIndexedValue(value, 'a', index))
                    {
                        for (const auto& entry : kAxes)
                        {
                            if (key == entry.name && index >= 0 &&
                                static_cast<usize>(index) < mapping.axes.size())
                            {
                                mapping.axes[static_cast<usize>(entry.axis)] = index;
                                mapping.inverted[static_cast<usize>(entry.axis)] = inverted;
                            }
                        }
                    }
                    else if (value.rfind("h0.", 0) == 0 && value.size() > 3)
                    {
                        const u8 bit = static_cast<u8>(value[3] - '0');
                        for (const auto& entry : kHatButtons)
                        {
                            if (key == entry.name && bit >= 1 && bit <= 8)
                                mapping.hatBits[static_cast<usize>(entry.button)] = bit;
                        }
                    }
                }

                if (platformSeen)
                {
                    mapping.valid = true;
                    target.push_back(std::move(mapping));
                }
            }
            return !target.empty();
        }

        bool loadFile(const char* path, std::vector<Mapping>& target)
        {
            std::ifstream stream(path);
            if (!stream.is_open())
                return false;
            return loadStream(stream, target);
        }

        class Database
        {
        public:
            bool load(const char* path)
            {
                std::vector<Mapping> loaded;
                if (path && loadFile(path, loaded))
                {
                    m_mappings = std::move(loaded);
                    return true;
                }
                for (const char* env : {"GLX_GAMECONTROLLERDB", "SDL_GAMECONTROLLERDB"})
                {
                    if (const char* fromEnv = std::getenv(env))
                    {
                        loaded.clear();
                        if (loadFile(fromEnv, loaded))
                        {
                            m_mappings = std::move(loaded);
                            return true;
                        }
                    }
                }
                loaded.clear();
                std::istringstream embedded(kEmbeddedGamepadDatabase);
                if (loadStream(embedded, loaded))
                {
                    m_mappings = std::move(loaded);
                    return true;
                }
                loaded.clear();
                if (loadFile("gamecontrollerdb.txt", loaded))
                {
                    m_mappings = std::move(loaded);
                    return true;
                }
                return false;
            }

            const Mapping* find(const char* guid, const char* platform) const
            {
                if (!guid || !platform)
                    return nullptr;
                const auto it = std::find_if(m_mappings.begin(), m_mappings.end(),
                    [guid, platform](const Mapping& entry) {
                        return entry.valid && entry.guid == guid && entry.platform == platform;
                    });
                return it == m_mappings.end() ? nullptr : &*it;
            }

            usize size() const noexcept { return m_mappings.size(); }
            const Mapping* at(usize index) const
            {
                return index < m_mappings.size() ? &m_mappings[index] : nullptr;
            }

        private:
            std::vector<Mapping> m_mappings;
        };

        Database& database()
        {
            static Database instance;
            return instance;
        }

        std::string makeGuid(u16 bus, u16 vendor, u16 product, u16 version)
        {
            const auto field = [](u16 value) {
                char text[16];
                std::snprintf(text, sizeof(text), "%02x%02x0000",
                              value & 0xffu, (value >> 8u) & 0xffu);
                return std::string(text);
            };
            return field(bus) + field(vendor) + field(product) + field(version);
        }
    }
}

extern "C"
{
    GLXAPI int glxGamepadDatabaseLoad(const char* path)
    {
        return GLX::detail::database().load(path) ? GLX_TRUE : GLX_FALSE;
    }

    GLXAPI int glxGamepadDatabaseCount(void)
    {
        return static_cast<int>(GLX::detail::database().size());
    }

    GLXAPI int glxGamepadDatabaseFind(const char* guid, const char* platform,
                                      GLXgamepadmapping* out)
    {
        if (!out)
            return GLX_FALSE;
        const auto* mapping = GLX::detail::database().find(guid, platform);
        if (!mapping)
            return GLX_FALSE;

        std::memset(out, 0, sizeof(*out));
        std::snprintf(out->guid, sizeof(out->guid), "%s", mapping->guid.c_str());
        std::snprintf(out->name, sizeof(out->name), "%s", mapping->name.c_str());
        std::snprintf(out->platform, sizeof(out->platform), "%s", mapping->platform.c_str());
        for (int i = 0; i <= GLX_GAMEPAD_BUTTON_LAST; ++i)
        {
            out->buttons[i] = -1;
            out->hatBits[i] = 0;
        }
        for (int i = 0; i <= GLX_GAMEPAD_AXIS_LAST; ++i)
            out->axes[i] = -1;

        for (std::size_t i = 0; i < GLX::detail::kButtons.size(); ++i)
        {
            const int target = GLX::detail::kGlxButton[i];
            if (target < 0)
                continue;
            out->buttons[target] = mapping->buttons[i];
            out->hatBits[target] = mapping->hatBits[i];
        }
        for (const auto& entry : GLX::detail::kHatButtons)
        {
            const auto pos = static_cast<std::size_t>(entry.button);
            const int target = GLX::detail::kGlxButton[pos];
            if (target < 0)
                continue;
            out->buttons[target] = mapping->buttons[pos];
            out->hatBits[target] = mapping->hatBits[pos];
        }
        for (std::size_t i = 0; i < GLX::detail::kAxes.size(); ++i)
        {
            out->axes[i] = mapping->axes[i];
            out->inverted[i] = mapping->inverted[i] ? 1 : 0;
        }
        return GLX_TRUE;
    }

    GLXAPI void glxGamepadMakeGuid(int busType, int vendor, int product,
                                   int version, char guid[33])
    {
        if (!guid)
            return;
        const std::string text = GLX::detail::makeGuid(
            static_cast<GLX::detail::u16>(busType),
            static_cast<GLX::detail::u16>(vendor),
            static_cast<GLX::detail::u16>(product),
            static_cast<GLX::detail::u16>(version));
        std::snprintf(guid, 33, "%s", text.c_str());
    }

    int _glxGamepadDatabaseMappingLine(int index, const char* platform,
                                       char* buffer, std::size_t size)
    {
        if (!buffer || size == 0 || !platform)
            return 0;
        const auto* mapping = GLX::detail::database().at(static_cast<std::size_t>(index));
        if (!mapping || !mapping->valid || mapping->platform != platform)
            return 0;
        // SDL-GUIDs sind 32 Zeichen; die beiden `xinput`-Sonderzeilen der DB
        // würden in parseMapping einen INVALID_VALUE auslösen.
        if (mapping->guid.size() != 32 || mapping->name.size() >= 128)
            return 0;

        std::string line = mapping->guid + "," + mapping->name + ",";
        for (const auto& entry : GLX::detail::kButtons)
        {
            const auto pos = static_cast<std::size_t>(entry.button);
            if (mapping->hatBits[pos] != 0)
            {
                char field[64];
                std::snprintf(field, sizeof(field), "%s:h0.%u,", entry.name,
                              static_cast<unsigned>(mapping->hatBits[pos]));
                line += field;
            }
            else if (mapping->buttons[pos] >= 0)
            {
                char field[64];
                std::snprintf(field, sizeof(field), "%s:b%d,", entry.name,
                              mapping->buttons[pos]);
                line += field;
            }
        }
        for (const auto& entry : GLX::detail::kAxes)
        {
            const auto pos = static_cast<std::size_t>(entry.axis);
            if (mapping->axes[pos] < 0)
                continue;
            char field[64];
            std::snprintf(field, sizeof(field), "%s:a%d%s,", entry.name,
                          mapping->axes[pos], mapping->inverted[pos] ? "~" : "");
            line += field;
        }
        line += "platform:" + mapping->platform + ",";

        if (line.size() >= size)
            return 0;
        std::memcpy(buffer, line.c_str(), line.size() + 1);
        return 1;
    }
}
