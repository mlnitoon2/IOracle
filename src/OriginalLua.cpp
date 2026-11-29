#include "game/OriginalLua.h"
#include "sys/res/Resources.h"
#include "sys/menu_redux/MenuRuntime.h"
#ifdef HYDRA_HAS_LUA
#include "sys/script/LuaScript2.h"
#endif
#include <fstream>
#include <regex>
#include <algorithm>
#include <stdexcept>

namespace game {
    namespace {
        std::string readScript(const std::filesystem::path& path) {
            if (std::filesystem::file_size(path) > 1024 * 1024)
                throw std::runtime_error("Lua source too large");
            std::ifstream stream(path, std::ios::binary);
            if (!stream)
                throw std::runtime_error("Unable to open Lua source");
            std::string source((std::istreambuf_iterator<char>(stream)), {});
            if (source.compare(0, 3, "\xef\xbb\xbf") == 0)
                source.erase(0, 3);
            return source;
        }
        std::string findCall(const std::string& source, const char* method) {
            const std::regex pattern(std::string("game\\s*:\\s*") + method + "\\s*\\(\\s*\\)");
            std::smatch match;
            return std::regex_search(source, match, pattern) ? match.str() : std::string{};
        }
        std::string findMenuCall(const sys::res::XmlNode& node, const char* method) {
            if (node.name == "event") {
                auto call = findCall(node.text, method);
                if (!call.empty())
                    return call;
            }
            for (const auto& child : node.children) {
                auto call = findMenuCall(child, method);
                if (!call.empty())
                    return call;
            }
            return {};
        }
    } // namespace
    struct OriginalLua::Impl {
        sys::menu_redux::MenuRuntime menu;
#ifdef HYDRA_HAS_LUA
        sys::script::LuaScript2 lua;
#endif
        std::string start, stop;
        size_t compiled = 0;
        std::vector<std::string> errors;

        explicit Impl(const std::filesystem::path& root)
            : menu(root)
#ifdef HYDRA_HAS_LUA
              ,
              lua(menu)
#endif
        {
#ifdef HYDRA_HAS_LUA
            menu.load(sys::res::parseXML("<menu name='ioracle_game_bridge'/>"));
            lua.run("game = {}; _ioracleSpawnCommand = 0;"
                    "function game:startSpawning() _ioracleSpawnCommand = 1 end;"
                    "function game:stopSpawning() _ioracleSpawnCommand = -1 end");
            try {
                start =
                    findMenuCall(sys::res::loadXML(root / "menus/tutorial1.xml"), "startSpawning");
                if (start.empty())
                    errors.emplace_back("tutorial1.xml: startSpawning callback not found");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("tutorial1.xml: ") + e.what());
            }
            try {
                auto source = readScript(root / "scripts/tutorial.lua");
                stop = findCall(source, "stopSpawning");
                if (stop.empty())
                    errors.emplace_back("tutorial.lua: stopSpawning callback not found");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("tutorial.lua: ") + e.what());
            }
            // Compile all original script chunks without running their unbound
            // top-level game/engine actions. No synthetic scripts are counted.
            try {
                for (const auto& entry : std::filesystem::directory_iterator(root / "scripts")) {
                    if (!entry.is_regular_file() || entry.path().extension() != ".lua")
                        continue;
                    try {
                        auto source = readScript(entry.path());
                        lua.run("local function _ioracleOriginalChunk()\n" + source + "\nend");
                        ++compiled;
                    } catch (const std::exception& e) {
                        errors.emplace_back(entry.path().filename().string() + ": " + e.what());
                    }
                }
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("scripts: ") + e.what());
            }
#else
            (void)root;
            errors.emplace_back("Hydra Lua runtime not built");
#endif
        }
        bool invoke(const std::string& call, int expected) {
#ifdef HYDRA_HAS_LUA
            if (call.empty())
                return false;
            lua.run("_ioracleSpawnCommand = 0");
            lua.run(call);
            return lua.evaluate("_ioracleSpawnCommand", menu.root()) == expected;
#else
            (void)call;
            (void)expected;
            return false;
#endif
        }
    };

    OriginalLua::OriginalLua(const std::filesystem::path& root)
        : impl_(std::make_unique<Impl>(root)) {}
    OriginalLua::~OriginalLua() = default;
    bool OriginalLua::tutorialStart() { return impl_->invoke(impl_->start, 1); }
    bool OriginalLua::tutorialStop() { return impl_->invoke(impl_->stop, -1); }
    size_t OriginalLua::compiledScripts() const { return impl_->compiled; }
    const std::vector<std::string>& OriginalLua::diagnostics() const { return impl_->errors; }
} // namespace game
