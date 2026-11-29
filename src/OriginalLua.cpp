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
            if (node.name == "event" && node.attr("name") == "onTouchUp") {
                const std::regex pattern(R"((game\s*[:.]\s*)?setEditor\s*\(\s*(-1|[123])\s*\))");
                for (std::sregex_iterator it(node.text.begin(), node.text.end(), pattern), end;
                     it != end; ++it)
                    commands.emplace(std::stoi((*it)[2].str()), node.text);
                const std::regex lock(R"((game\s*[:.]\s*)?setEditorLock\s*\(\s*\))");
                std::smatch match;
                if (std::regex_search(node.text, match, lock))
                    commands.emplace(0, node.text);
            }
            for (const auto& child : node.children)
                findEditorCalls(child, commands);
        }
        // Run the recovered scripts in an isolated, short-lived game facade.
        // The original message IDs are represented by local distinct tokens;
        // no network, economy or persistent writes take place inside this VM.
        constexpr auto entityBridge = R"LUA(
function _ioracleRunEntity(wager, correct, coupled, story)
    local e = {state=story and 0 or 4, movement=0, anim={}, count=-1, deleted=false}
    local env = setmetatable({}, {__index=_G})
    local sys = {
        FOLLOWER_DEFAULT=0, FOLLOWER_QUESTIONER_ACTIVE=1,
        FOLLOWER_QUESTIONER_ANSWER_WAIT=2, FOLLOWER_QUESTIONER_ANSWER_SIT=3,
        FOLLOWER_QUESTIONER_ANSWER_RECEIVED=4,
        ENTITY_MOVEMENT_STILL=0, ENTITY_MOVEMENT_FREE=1,
        ENTITY_MOVEMENT_SIT=2, ENTITY_MOVEMENT_WAVE=3
    }
    local messages={"PlayerAnimationDone","EntityTouchDown","PersonAnswerReceived",
        "PersonAnswerDone","PersonPathDone","QuestionExpired","WagerSet"}
    for i,name in ipairs(messages) do
        local id=i
        sys["M_Msg"..name.."_GetMsgTypeId"]=function() return id end
    end
    function sys.engineReceiver() return 2 end
    function sys.categoryByQuestionID(id) assert(id==42); return 1 end
    function sys.questionWager(id) assert(id==42); return wager end
    function sys.questionHasAnswer(id) return 1 end
    function sys.playSoundFx(path) e.sound=path end
    env.lua_sys=sys
    env.playerPrediction=1
    env.correctAnswer=correct and 1 or 2
    env.game={}
    function env.game:addPeople(id,cat,n)
        assert(id==42 and cat==1 and correct); e.count=n
    end
    function env.game:removePeople(cat,n)
        assert(cat==1 and not correct); e.count=n
    end
    function env.game:outOfStuffToDo() return false end
    function env.game:save() e.saved=true end
    function env.game:centerStoryCam(pos) e.centered=true end
    env.menu={}
    function env.menu:pushPopUp(name) e.popup=name end
    function e:GetReceiver() return 1 end
    function e:getQuestionID() return story and -1 or 42 end
    function e:setCategory(cat) self.category=cat end
    function e:getFollowerState() return self.state end
    function e:setFollowerState(state) self.state=state end
    function e:setMovementState(state) self.movement=state end
    function e:movementState() return self.movement end
    function e:resetActions() end
    function e:playAnim(name) table.insert(self.anim,name) end
    function e:setQuestionMarkVisible(value) self.questionVisible=value end
    function e:getScreenPos() return {x=0,y=0} end
    function e:getSoulMatePtr()
        if coupled then return self.mate end
        return nil
    end
    e.mate={setMovementState=function() end,playAnim=function() end}
    function e:markForDelete() self.deleted=true end
    local function resume(co)
        local ok,value=coroutine.resume(co)
        assert(ok,tostring(value))
        return value
    end
    local function dispatch(messages,id)
        assert(type(messages)=="table")
        for i=1,#messages,3 do
            if messages[i+1]==id then messages[i+2]({}); return end
        end
        error("Original coroutine missing expected message")
    end
    function e:doSharedScript(path)
        assert(path=="scripts/killFollower.lua")
        setfenv(killFollower,env)
        local co=coroutine.create(function() killFollower(self) end)
        local wait=resume(co)
        assert(self.anim[#self.anim]=="EXPLODE" and not self.deleted)
        dispatch(wait,1)
        resume(co)
        assert(self.deleted and coroutine.status(co)=="dead")
    end
    if story then
        setfenv(follower,env)
        local co=coroutine.create(function() follower(e) end)
        dispatch(resume(co),1)
        dispatch(resume(co),2)
        assert(e.centered and e.anim[#e.anim]=="STAND")
        assert(e.popup=="story" or e.popup=="couplestory")
        return e.popup=="couplestory" and 1 or 0
    end
    setfenv(questioner,env)
    local co=coroutine.create(function() questioner(e) end)
    dispatch(resume(co),4)
    local delay=resume(co)
    assert(e.anim[#e.anim]=="DELAY")
    dispatch(delay,1)
    local nextWait=resume(co)
    if correct then
        assert(e.anim[#e.anim]=="BURST")
        dispatch(nextWait,1)
        resume(co)
        assert(e.sound=="audio/sfx/grow.wav")
    else
        assert(e.deleted and e.anim[#e.anim]=="EXPLODE")
    end
    assert(e.saved and coroutine.status(co)=="dead" and e.count>=0)
    return e.count
end
)LUA";
    } // namespace
    struct OriginalLua::Impl {
        sys::menu_redux::MenuRuntime menu;
#ifdef HYDRA_HAS_LUA
        sys::script::LuaScript2 lua;
#endif
        std::string start, stop;
        std::map<int, std::string> editor;
        bool entityScriptsReady = false;
        std::vector<std::pair<std::string, std::string>> navigation;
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
            // The recovered editor exit explicitly pops the editor and pushes HUD.
            // Capture navigation so the native host can apply the equivalent once.
            menu.navigate = [this](const std::string& operation, const std::string& name) {
                navigation.emplace_back(operation, name);
            };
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
                for (const auto* name : {"questioner.lua", "follower.lua", "killFollower.lua"})
                    lua.run(readScript(root / "scripts" / name));
                lua.run(entityBridge);
                entityScriptsReady = true;
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("Original entity scripts: ") + e.what());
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
            navigation.clear();
            lua.run("_ioracleEditorCommand=-99");
            lua.run(it->second);
            auto value = lua.evaluate("_ioracleEditorCommand", menu.root());
            if (mode == -1 &&
                (navigation.size() != 2 || navigation[0].first != "popMenu" ||
                 navigation[1] != std::make_pair(std::string("pushMenu"), std::string("hud"))))
                return std::nullopt;
            if (mode != -1 && !navigation.empty())
                return std::nullopt;
            if (value == mode)
                return mode;
#else
            (void)mode;
#endif
            return std::nullopt;
        }
        std::optional<int> wagerCount(int wager, bool correct) {
#ifdef HYDRA_HAS_LUA
            if (!entityScriptsReady || wager < 1 || wager > 5)
                return std::nullopt;
            lua.run("_ioracleWagerCount=_ioracleRunEntity(" + std::to_string(wager) +
                    (correct ? ",true,false,false)" : ",false,false,false)"));
            auto value = lua.evaluate("_ioracleWagerCount", menu.root());
            if (std::isfinite(value) && value >= 0 && value <= 9 && std::floor(value) == value)
                return int(value);
#else
            (void)wager;
            (void)correct;
#endif
            return std::nullopt;
        }
        std::optional<bool> followerStory(bool coupled) {
#ifdef HYDRA_HAS_LUA
            if (!entityScriptsReady)
                return std::nullopt;
            lua.run(std::string("_ioracleStory=_ioracleRunEntity(1,true,") +
                    (coupled ? "true,true)" : "false,true)"));
            auto value = lua.evaluate("_ioracleStory", menu.root());
            if (value == 0 || value == 1)
                return value == 1;
#else
            (void)coupled;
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
    std::optional<bool> OriginalLua::followerStory(bool coupled) {
        return impl_->followerStory(coupled);
    }
    size_t OriginalLua::compiledScripts() const { return impl_->compiled; }
    const std::vector<std::string>& OriginalLua::diagnostics() const { return impl_->errors; }
} // namespace game
