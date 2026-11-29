#include "game/OriginalLua.h"
#include "sys/res/Resources.h"
#include "sys/menu_redux/MenuRuntime.h"
#ifdef HYDRA_HAS_LUA
#include "sys/script/LuaScript2.h"
#endif
#include <fstream>
#include <map>
#include <cmath>
#include <cctype>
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
        void findEditorCalls(const sys::res::XmlNode& node, std::map<int, std::string>& commands) {
            if (node.name == "event") {
                const std::regex pattern(R"((game\s*[:.]\s*)?setEditor\s*\(\s*(-1|[123])\s*\))");
                for (std::sregex_iterator it(node.text.begin(), node.text.end(), pattern), end;
                     it != end; ++it)
                    commands.emplace(std::stoi((*it)[2].str()), it->str());
                const std::regex lock(R"((game\s*[:.]\s*)?setEditorLock\s*\(\s*\))");
                std::smatch match;
                if (std::regex_search(node.text, match, lock))
                    commands.emplace(0, match.str());
            }
            for (const auto& child : node.children)
                findEditorCalls(child, commands);
        }
        struct Formula {
            std::string expression, variable;
        };
        Formula findWagerFormula(const std::string& source, bool correct) {
            // Parse the final argument of the original game call, allowing
            // nested arguments but only a known arithmetic expression.
            const std::regex call(correct ? R"(game\s*:\s*addPeople\s*\()"
                                          : R"(game\s*:\s*removePeople\s*\()");
            std::smatch match;
            if (!std::regex_search(source, match, call))
                return {};
            size_t start = static_cast<size_t>(match.position() + match.length()), last = start;
            int depth = 1;
            for (size_t i = start; i < source.size(); ++i) {
                if (source[i] == '(')
                    ++depth;
                else if (source[i] == ',' && depth == 1)
                    last = i + 1;
                else if (source[i] == ')' && !--depth) {
                    auto expr = source.substr(last, i - last);
                    // Preserve the original expression, but validate the
                    // arithmetic grammar before evaluating in the Lua VM.
                    std::string compact;
                    for (unsigned char ch : expr)
                        if (!std::isspace(ch) && ch != '(' && ch != ')')
                            compact += char(ch);
                    std::smatch m;
                    const std::regex left(R"(2\*([A-Za-z_][A-Za-z_0-9]*)-1)");
                    const std::regex right(R"(([A-Za-z_][A-Za-z_0-9]*)\*2-1)");
                    const std::regex loss(R"(([A-Za-z_][A-Za-z_0-9]*)-1)");
                    if ((correct && (std::regex_match(compact, m, left) ||
                                     std::regex_match(compact, m, right))) ||
                        (!correct && std::regex_match(compact, m, loss)))
                        return {expr, m[1].str()};
                    return {};
                }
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
        std::map<int, std::string> editor;
        Formula correctFormula, wrongFormula;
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
                    "function game:stopSpawning() _ioracleSpawnCommand = -1 end;"
                    "_ioracleEditorCommand = -99;"
                    "function setEditor(mode) _ioracleEditorCommand=mode end;"
                    "function setEditorLock() _ioracleEditorCommand=0 end;"
                    "function game:setEditor(mode) setEditor(mode) end;"
                    "function game:setEditorLock() setEditorLock() end");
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
            try {
                findEditorCalls(sys::res::loadXML(root / "menus/editor.xml"), editor);
                if (editor.size() != 5)
                    errors.emplace_back("editor.xml: not all editor commands recovered");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("editor.xml: ") + e.what());
            }
            try {
                auto source = readScript(root / "scripts/questioner.lua");
                correctFormula = findWagerFormula(source, true);
                wrongFormula = findWagerFormula(source, false);
                if (correctFormula.expression.empty() || wrongFormula.expression.empty())
                    errors.emplace_back(
                        "questioner.lua: wager arithmetic requires additional bindings");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("questioner.lua: ") + e.what());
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
        std::optional<int> editorCommand(int mode) {
#ifdef HYDRA_HAS_LUA
            auto it = editor.find(mode);
            if (it == editor.end())
                return std::nullopt;
            lua.run("_ioracleEditorCommand=-99");
            lua.run(it->second);
            auto value = lua.evaluate("_ioracleEditorCommand", menu.root());
            if (value == mode)
                return mode;
#else
            (void)mode;
#endif
            return std::nullopt;
        }
        std::optional<int> wagerCount(int wager, bool correct) {
#ifdef HYDRA_HAS_LUA
            if (wager < 1 || wager > 5)
                return std::nullopt;
            const auto& formula = correct ? correctFormula : wrongFormula;
            if (formula.expression.empty())
                return std::nullopt;
            lua.run("local " + formula.variable + "=" + std::to_string(wager) +
                    "; _ioracleWagerCount=" + formula.expression);
            auto value = lua.evaluate("_ioracleWagerCount", menu.root());
            if (std::isfinite(value) && value >= 0 && value <= 9 && std::floor(value) == value)
                return int(value);
#else
            (void)wager;
            (void)correct;
#endif
            return std::nullopt;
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
    std::optional<int> OriginalLua::editorCommand(int mode) { return impl_->editorCommand(mode); }
    std::optional<int> OriginalLua::wagerCount(int wager, bool correct) {
        return impl_->wagerCount(wager, correct);
    }
    size_t OriginalLua::compiledScripts() const { return impl_->compiled; }
    const std::vector<std::string>& OriginalLua::diagnostics() const { return impl_->errors; }
} // namespace game
