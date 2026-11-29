#include "game/OriginalLua.h"
#include "sys/res/Resources.h"
#include "sys/res/LegacySpriteAnimation.h"
#include <array>
#include <set>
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
local live = {}
local questions = {}
-- The portable message tokens below are distinct within this adapter.
-- Original script source is compiled into independent lexical closures.
function _ioracleCreateQuestion(id,qid,category,state,grown)
    local e={state=state,movement=0,anim="",visible=false,count=-1,deleted=false}
    local wager,correct,hasAnswer=1,false,state==4
    local balance,cost,locked=0,0,false
    local env=setmetatable({playerPrediction=1,correctAnswer=2},{__index=_G})
    local sys={FOLLOWER_DEFAULT=0,FOLLOWER_QUESTIONER_ACTIVE=1,
        FOLLOWER_QUESTIONER_ANSWER_WAIT=2,FOLLOWER_QUESTIONER_ANSWER_SIT=3,
        FOLLOWER_QUESTIONER_ANSWER_RECEIVED=4,ENTITY_MOVEMENT_STILL=0,
        ENTITY_MOVEMENT_FREE=1,ENTITY_MOVEMENT_SIT=2,ENTITY_MOVEMENT_WAVE=3}
    for i,name in ipairs({"PlayerAnimationDone","EntityTouchDown","PersonAnswerReceived",
        "PersonAnswerDone","PersonPathDone","QuestionExpired","WagerSet"}) do
        local token=i
        sys["M_Msg"..name.."_GetMsgTypeId"]=function() return token end
    end
    function sys.engineReceiver() return 2 end
    function sys.categoryByQuestionID(value) assert(value==qid);return category end
    function sys.questionWager(value) assert(value==qid);return wager end
    function sys.questionHasAnswer(value) assert(value==qid);return hasAnswer and 1 or 0 end
    function sys.playSoundFx(path) e.sound=path end
    function sys.getCurrency(name) assert(name=="rubies");return balance end
    function sys.addCurrency(amount) e.currency=amount end
    function sys.setSelectedEntity(entity) assert(entity==e);e.selected=true end
    function sys.setActiveQuestion(value) assert(value==qid);e.active=true end
    env.lua_sys=sys
    env.menu={}
    function env.menu:pushPopUp(name) e.popup=name end
    function env.menu:popUpLevel() return 0 end
    env.game={}
    function env.game:tutorial() return false end
    function env.game:getQuestionCost() return cost end
    function env.game:isMenuLocked() return locked end
    function env.game:setMenuLocked(value) locked=value end
    function env.game:centerStoryCam(pos) e.centered=true end
    function env.game:save() e.saved=true end
    function env.game:return2tree(entity) return 0 end
    function env.game:outOfStuffToDo() return false end
    function env.game:addPeople(value,cat,n)
        assert(value==qid and cat==category and correct);e.count=n
    end
    function env.game:removePeople(cat,n)
        assert(cat==category and not correct);e.count=n
    end
    function e:GetReceiver() return 1 end
    function e:getQuestionID() return qid end
    function e:getFollowerState() return self.state end
    function e:setFollowerState(value) self.state=value end
    function e:setCategory(value) assert(value==category) end
    function e:setMovementState(value) self.movement=value end
    function e:playAnim(name) self.anim=name end
    function e:setQuestionMarkVisible(value) self.visible=value end
    function e:setExclamationMarkVisible(value) self.exclamation=value end
    function e:clicked(value) self.clickedState=value end
    function e:getScreenPos() return {x=0,y=0} end
    function e:markForDelete() self.deleted=true end
    local function resume(co)
        local ok,value=coroutine.resume(co)
        assert(ok,tostring(value))
        return value
    end
    local function dispatch(waiting,token,msg)
        assert(type(waiting)=="table","missing original questioner wait")
        for i=1,#waiting,3 do
            if waiting[i+1]==token then
                waiting[i+2](msg or {})
                return
            end
        end
        error("questioner message not registered")
    end
    function e:doSharedScript(path)
        assert(path=="scripts/killFollower.lua")
        local original=_ioracleNewKill()
        setfenv(original,env)
        local co=coroutine.create(function() original(self) end)
        local waiting=resume(co)
        assert(self.anim=="EXPLODE")
        dispatch(waiting,1)
        resume(co)
        assert(self.deleted)
    end
    local original=_ioracleNewQuestioner()
    setfenv(original,env)
    local co=coroutine.create(function() original(e) end)
    local waiting=resume(co)
    local ready=state~=1
    local function finish()
        if not ready then
            assert(e.anim=="SPROUT")
            dispatch(waiting,1)
            waiting=resume(co)
            assert(e.anim=="WAVE" and e.visible)
            ready=true
        end
    end
    local function update(nextState,nextGrown)
        if nextGrown or nextState~=1 then finish() end
        if nextState==2 and state==1 then
            hasAnswer=false
            dispatch(waiting,7,{qID=qid})
            waiting=resume(co)
            assert(e.state==2 and e.anim=="STAND" and not e.visible)
        elseif nextState==4 and state~=4 then
            if state==1 then
                dispatch(waiting,7,{qID=qid})
                waiting=resume(co)
            end
            hasAnswer=true
            dispatch(waiting,3)
            waiting=resume(co)
            assert(e.anim=="SIT" and e.state==3)
        end
        state=nextState
    end
    local function touch(rubies,questionCost,isLocked)
        if not ready then return 0 end
        balance,cost,locked=rubies,questionCost,isLocked
        e.popup,e.currency,e.active,e.selected,e.centered=nil,nil,false,false,false
        -- The original native answer-notification stage promotes SIT to
        -- ANSWER_RECEIVED; C++ state 4 is the corresponding UI-ready state.
        if state==4 then e.state=4 end
        dispatch(waiting,2)
        waiting=resume(co)
        if e.popup=="question" then
            assert(e.selected and e.active and e.currency==-cost and locked)
            return 1
        elseif e.popup=="nostars" then
            assert(not e.currency)
            return 2
        elseif e.popup=="story" then
            assert(e.active and e.centered)
            return 3
        elseif e.popup=="answer" then
            assert(e.active and e.selected and e.exclamation==false and locked)
            return 4
        end
        assert(not e.popup and not e.currency)
        return 0
    end
    local function close()
        locked=false
        if state==1 and ready then e.anim="WAVE"
        elseif state==2 then e.anim="STAND"
        elseif state==4 then e.anim="SIT" end
    end
    local function settle(amount,won)
        wager,correct=amount,won
        env.correctAnswer=won and 1 or 2
        if state~=4 then update(4,true) end
        dispatch(waiting,4)
        waiting=resume(co)
        assert(e.anim=="DELAY")
        dispatch(waiting,1)
        waiting=resume(co)
        if won then
            assert(e.anim=="BURST")
            dispatch(waiting,1)
            waiting=resume(co)
            assert(e.sound=="audio/sfx/grow.wav")
        else
            assert(e.deleted and e.anim=="EXPLODE")
        end
        assert(e.saved and e.count>=0)
        if coroutine.status(co)=="suspended" then resume(co) end
        assert(coroutine.status(co)=="dead")
        return e.count
    end
    local function expire()
        if state==1 then
            finish()
            dispatch(waiting,6,{qID=qid})
            resume(co)
            assert(e.deleted and coroutine.status(co)=="dead")
        end
    end
    local function pose()
        return e.anim=="SPROUT" and 1 or e.anim=="WAVE" and 2 or
               e.anim=="STAND" and 3 or e.anim=="SIT" and 4 or 0
    end
    questions[id]={update=update,settle=settle,expire=expire,pose=pose,touch=touch,close=close}
    if grown then finish() end
end
function _ioracleQuestionUpdate(id,state,grown) assert(questions[id]).update(state,grown) end
function _ioracleQuestionSettle(id,wager,correct)
    local result=assert(questions[id]).settle(wager,correct)
    questions[id]=nil
    return result
end
function _ioracleQuestionDrop(id,expired)
    local q=questions[id]
    if q and expired then q.expire() end
    questions[id]=nil
end
function _ioracleQuestionPose(id) return assert(questions[id]).pose() end
function _ioracleQuestionTouch(id,rubies,cost,locked)
    return assert(questions[id]).touch(rubies,cost,locked)
end
function _ioracleQuestionClose(id)
    if questions[id] then questions[id].close() end
end
function _ioracleRunEntity(wager, correct, coupled, story, liveID, grown)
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
    function e:playAnim(name) self.anim[1]=name end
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
        -- A fresh closure prevents one entity's environment replacing
        -- another's while both original coroutines are suspended.
        local original=_ioracleNewFollower()
        setfenv(original,env)
        local co=coroutine.create(function() original(e) end)
        local waiting=resume(co)
        assert(e.anim[#e.anim]=="SPROUT")
        local ready=false
        local function finish()
            if not ready then
                dispatch(waiting,1)
                waiting=resume(co)
                ready=true
                assert(e.movement==sys.ENTITY_MOVEMENT_FREE)
            end
        end
        local function touch(isCoupled)
            assert(ready,"Follower is still sprouting")
            coupled=isCoupled
            e.popup=nil
            e.centered=false
            dispatch(waiting,2)
            waiting=resume(co)
            assert(e.centered and e.anim[#e.anim]=="STAND")
            assert(e.popup=="story" or e.popup=="couplestory")
            return e.popup=="couplestory" and 1 or 0
        end
        if liveID then
            assert(not live[liveID])
            live[liveID]={finish=finish,touch=touch}
            if grown then finish() end
            return 1
        end
        finish()
        return touch(coupled)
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
    assert(e.saved and e.count>=0,"Original settlement did not save a reward")
    -- questioner.lua checks kill at the top of its loop, but still
    -- yields its message table once after checkAnswer2 sets kill.
    if coroutine.status(co)=="suspended" then resume(co) end
    assert(coroutine.status(co)=="dead","Original questioner did not terminate")
    return e.count
end
function _ioracleLiveFinish(id) assert(live[id]).finish() end
function _ioracleLiveTouch(id,coupled) return assert(live[id]).touch(coupled) end
function _ioracleLiveDrop(id) live[id]=nil end
)LUA";
        constexpr auto helperBridge = R"LUA(
local miracles,bounces={},{}
-- The enums here are scoped adapter tokens, not original ARM enum values.
function _ioracleMiracle(id,action)
    local m=miracles[id]
    if action==0 then
        assert(not m,"duplicate miracle request")
        local e={state=0,attachment="",visible=false,locked=false}
        local env=setmetatable({print=function() end},{__index=_G})
        local sys={MIRACLE_CHICKEN=1,FOLLOWER_DEFAULT=0,
            FOLLOWER_WAIT_FOR_MIRACLE=1,FOLLOWER_MIRACLE_REQUEST=2,
            ENTITY_MOVEMENT_STILL=0,ENTITY_MOVEMENT_FREE=1,ENTITY_MOVEMENT_WAVE=3}
        function sys.M_MsgShowerAnimationDone_GetMsgTypeId() return 1 end
        function sys.setSelectedEntity(entity) assert(entity==e);e.selected=true end
        env.lua_sys=sys
        env.game={}
        function env.game:setMenuLocked(value) e.locked=value end
        function env.game:centerCam(pos) assert(pos==e.pos);e.centered=true end
        env.menu={}
        function env.menu:pushPopUp(name) e.popup=name end
        e.pos={x=0,y=0}
        function e:getScreenPos() return self.pos end
        function e:GetReceiver() return id end
        function e:startShower() self.shower=true end
        function e:setAttachment(name) self.attachment=name end
        function e:setAttachmentVisible(value) self.visible=value end
        function e:setMiracle(value) self.miracle=value end
        function e:nextMiracle() return 1 end
        function e:setMovementState(value) self.movement=value end
        function e:setFollowerState(value) self.state=value end
        function e:playAnim(name) self.anim=name end
        function e:resetActions() self.reset=true end
        local execute,setup,request,describe,cancel=_ioracleNewMiracles()
        for _,f in ipairs({execute,setup,request,describe,cancel}) do setfenv(f,env) end
        request(e)
        assert(e.state==2 and e.movement==3 and e.anim=="WAVE")
        local text={SetString=function(self,value) self.value=value end}
        describe(text,e)
        assert(text.value=="My chicken is too chickeny, can you turn him back into an egg?")
        miracles[id]={e=e,phase=1,execute=execute,setup=setup,cancel=cancel}
        return 1
    end
    assert(m,"missing miracle")
    local e=m.e
    if action==1 and m.phase==1 then
        m.setup(e,1)
        assert(e.miracle==1 and e.attachment=="attachment_before.png" and e.visible and
            e.state==1 and e.movement==0 and e.anim=="WAVE")
        m.phase=2
    elseif action==2 and m.phase==2 then
        m.co=coroutine.create(function() m.execute(e,1) end)
        local ok,wait=coroutine.resume(m.co)
        assert(ok,tostring(wait))
        assert(type(wait)=="table" and wait[1]==id and wait[2]==1 and type(wait[3])=="function")
        assert(e.shower and e.locked and e.centered and e.attachment=="attachment_after.png" and not e.popup)
        m.callback=wait[3]
        m.phase=3
    elseif action==3 and m.phase==3 then
        m.callback({})
        local ok,err=coroutine.resume(m.co)
        assert(ok,tostring(err))
        assert(coroutine.status(m.co)=="dead" and e.selected and e.popup=="miracle_thanks" and e.state==0)
        m.co,m.callback=nil,nil
        m.phase=4
    elseif (action==4 and (m.phase==1 or m.phase==2)) or (action==5 and m.phase==4) then
        m.cancel(e)
        assert(e.reset and e.state==0 and e.movement==1 and not e.visible)
        miracles[id]=nil
        return 0
    else
        error("invalid miracle transition")
    end
    return m.phase
end
function _ioracleForgetMiracle(id) miracles[id]=nil end
function _ioracleBounceInit(id)
    assert(not bounces[id])
    local env=setmetatable({lua_sys={
        sin_wrap=math.sin,
        -- Standard four-point cubic; exact native coefficients remain unverified.
        CubicInterpolate=function(y0,y1,y2,y3,t)
            local a0=y3-y2-y0+y1
            local a1=y0-y1-a0
            return ((a0*t+a1)*t+y2-y0)*t+y1
        end
    }},{__index=_G})
    local init,tick,buttons,box,element=_ioracleNewBounce()
    for _,f in ipairs({init,tick,buttons,box,element}) do setfenv(f,env) end
    local target={active=1}
    function target:GetVar(name)
        assert(name=="active")
        return {SetInt=function(_,v) target.active=v end}
    end
    init()
    bounces[id]={tick=tick,buttons=buttons,box=box,element=element,target=target}
end
function _ioracleBounceTick(id,dt)
    local b=assert(bounces[id])
    return b.tick(b.target,dt)
end
function _ioracleBounceActive(id) return assert(bounces[id]).target.active end
function _ioracleBounceScale(id,width,scale)
    local b=assert(bounces[id])
    local function make()
        local v={purple1={},purple2={},box={}}
        for _,part in ipairs({v.purple1,v.purple2,v.box}) do
            function part:setMinWidth(value) self.width=value end
        end
        function v:GetElement(name) return assert(self[name]) end
        function v:GetComponent(name) assert(name=="Box");return self.box end
        function v:setScale(value) self.scale=value end
        return v
    end
    local values={make(),make()}
    b.buttons(values,width)
    b.box(values,width)
    b.element(values,scale)
    for _,v in ipairs(values) do
        assert(v.purple1.width==width and v.purple2.width==width and v.box.width==width and v.scale==scale)
    end
    return 1
end
function _ioracleForgetBounce(id) bounces[id]=nil end
)LUA";
    } // namespace
    struct OriginalLua::Impl {
        sys::menu_redux::MenuRuntime menu;
#ifdef HYDRA_HAS_LUA
        sys::script::LuaScript2 lua;
#endif
        std::string start, stop;
        std::map<int, std::string> editor, mainMenuCallbacks;
        bool entityScriptsReady = false;
        bool helpersReady = false;
        std::map<std::uint64_t, OriginalLua::MiraclePhase> miracles;
        std::set<std::uint64_t> bounces;
        std::map<std::uint64_t, bool> liveFollowers;
        struct QuestionState {
            int qid, category, state;
            bool grown;
            int pose = 0;
        };
        std::map<std::uint64_t, QuestionState> liveQuestions;
        std::array<float, 3> sproutDuration{0, 0, 0};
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
                stop = findCall(source, "stopSpawning").empty() ? std::string{} : source;
                if (stop.empty())
                    errors.emplace_back("tutorial.lua: stopSpawning callback not found");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("tutorial.lua: ") + e.what());
            }
            try {
                const auto original = sys::res::loadXML(root / "menus/mainmenu.xml");
                const std::map<std::string, int> actions{{"options", 103},
                                                         {"store", 197},
                                                         {"rubies", 106},
                                                         {"leveledit", 199},
                                                         {"back", 136}};
                for (const auto& child : original.children) {
                    auto action = actions.find(child.attr("name"));
                    if (child.name != "template" || action == actions.end())
                        continue;
                    for (const auto& touch : child.children)
                        if (touch.name == "touchComponent")
                            for (const auto& event : touch.children)
                                if (event.name == "event" && event.attr("name") == "onTouchUp")
                                    mainMenuCallbacks.emplace(action->second, event.text);
                }
                lua.run("function onTouchUp(component,element) end");
                if (mainMenuCallbacks.size() != 5)
                    errors.emplace_back("mainmenu.xml: missing navigation callbacks");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("mainmenu.xml: ") + e.what());
            }
            try {
                findEditorCalls(sys::res::loadXML(root / "menus/editor.xml"), editor);
                if (editor.size() != 5)
                    errors.emplace_back("editor.xml: not all editor commands recovered");
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("editor.xml: ") + e.what());
            }
            try {
                for (const auto* name : {"questioner.lua", "killFollower.lua"})
                    lua.run(readScript(root / "scripts" / name));
                // Compile the original source once as a lexical factory.
                // Hydra intentionally disables runtime bytecode loading.
                lua.run("function _ioracleNewFollower()\nlocal follower\n" +
                        readScript(root / "scripts/follower.lua") + "\nreturn follower\nend");
                lua.run("function _ioracleNewQuestioner()\nlocal questioner\n" +
                        readScript(root / "scripts/questioner.lua") + "\nreturn questioner\nend");
                lua.run("function _ioracleNewKill()\nlocal killFollower\n" +
                        readScript(root / "scripts/killFollower.lua") +
                        "\nreturn killFollower\nend");
                lua.run(entityBridge);
                const std::array<const char*, 3> lists{"animlist.xml", "player_02_animlist.xml",
                                                       "player_03_animlist.xml"};
                for (size_t i = 0; i < lists.size(); ++i) {
                    auto list = sys::res::LegacySpriteAnimationList::load(
                        root, root / "sprite_sheet_anim" / lists[i]);
                    sproutDuration[i] = list.animations.at("SPROUT").duration();
                }
                entityScriptsReady = true;
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("Original entity scripts: ") + e.what());
            }
            try {
                lua.run("function _ioracleNewMiracles()\nlocal "
                        "executeMiracle,setupMiracle,setupMiracleRequest,setupMiracleText,"
                        "cancelMiracle\n" +
                        readScript(root / "scripts/miracles.lua") +
                        "\nreturn "
                        "executeMiracle,setupMiracle,setupMiracleRequest,setupMiracleText,"
                        "cancelMiracle\nend");
                lua.run("function _ioracleNewBounce()\nlocal "
                        "bounceInit,bounceTick,scaleButtons,scaleBox,scaleElement\n" +
                        readScript(root / "scripts/bounce.lua") +
                        "\nreturn bounceInit,bounceTick,scaleButtons,scaleBox,scaleElement\nend");
                lua.run(helperBridge);
                helpersReady = true;
            } catch (const std::exception& e) {
                errors.emplace_back(std::string("Original helper scripts: ") + e.what());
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
        std::optional<int> mainMenuCommand(int action) {
#ifdef HYDRA_HAS_LUA
            auto it = mainMenuCallbacks.find(action);
            if (it == mainMenuCallbacks.end())
                return std::nullopt;
            navigation.clear();
            lua.run(it->second);
            using Nav = std::pair<std::string, std::string>;
            std::vector<Nav> expected;
            if (action == 103)
                expected = {{"pushPopUp", "options"}};
            else if (action == 197)
                expected = {{"pushPopUp", "store"}};
            else if (action == 106)
                expected = {{"pushPopUp", "rubies"}};
            else if (action == 199)
                expected = {{"popMenu", ""}, {"pushMenu", "editor"}};
            else if (action == 136)
                expected = {{"popPopUp", ""}};
            if (navigation == expected)
                return action;
#else
            (void)action;
#endif
            return std::nullopt;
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
        void syncFollowers(const std::vector<objects::PersonObject::Visual>& followers) {
#ifdef HYDRA_HAS_LUA
            if (!entityScriptsReady)
                return;
            std::set<std::uint64_t> seen;
            for (const auto& p : followers) {
                if (p.runtimeID == 0 || p.question >= 0 || p.state != 0)
                    continue;
                seen.insert(p.runtimeID);
                const size_t level = p.denomination >= 100 ? 2 : p.denomination >= 10 ? 1 : 0;
                const bool grown = p.newbornAge < 0 || p.newbornAge >= sproutDuration[level];
                auto id = std::to_string(p.runtimeID);
                auto it = liveFollowers.find(p.runtimeID);
                if (it == liveFollowers.end()) {
                    lua.run("_ioracleRunEntity(1,true,false,true," + id +
                            (grown ? ",true)" : ",false)"));
                    liveFollowers.emplace(p.runtimeID, grown);
                } else if (grown && !it->second) {
                    lua.run("_ioracleLiveFinish(" + id + ")");
                    it->second = true;
                }
            }
            for (auto it = liveFollowers.begin(); it != liveFollowers.end();) {
                if (seen.count(it->first)) {
                    ++it;
                    continue;
                }
                lua.run("_ioracleLiveDrop(" + std::to_string(it->first) + ")");
                it = liveFollowers.erase(it);
            }
#else
            (void)followers;
#endif
        }
        void syncQuestions(const std::vector<objects::PersonObject::Visual>& followers) {
#ifdef HYDRA_HAS_LUA
            if (!entityScriptsReady)
                return;
            std::set<std::uint64_t> seen;
            for (const auto& p : followers) {
                if (!p.runtimeID || p.question < 0 ||
                    (p.state != 1 && p.state != 2 && p.state != 4))
                    continue;
                seen.insert(p.runtimeID);
                bool grown = p.state != 1 || p.animationAge >= sproutDuration[0];
                auto id = std::to_string(p.runtimeID);
                auto it = liveQuestions.find(p.runtimeID);
                bool changed = false;
                if (it == liveQuestions.end()) {
                    lua.run("_ioracleCreateQuestion(" + id + "," + std::to_string(p.question) +
                            "," + std::to_string(p.category) + "," + std::to_string(p.state) +
                            (grown ? ",true)" : ",false)"));
                    it = liveQuestions
                             .emplace(p.runtimeID,
                                      QuestionState{p.question, p.category, p.state, grown})
                             .first;
                    changed = true;
                } else if (it->second.state != p.state || (!it->second.grown && grown)) {
                    grown = grown || it->second.grown;
                    lua.run("_ioracleQuestionUpdate(" + id + "," + std::to_string(p.state) +
                            (grown ? ",true)" : ",false)"));
                    it->second.state = p.state;
                    it->second.grown = grown;
                    changed = true;
                }
                if (changed) {
                    double pose = lua.evaluate("_ioracleQuestionPose(" + id + ")", menu.root());
                    if (pose < 1 || pose > 4 || std::floor(pose) != pose)
                        throw std::runtime_error("Unknown original questioner pose");
                    it->second.pose = int(pose);
                }
            }
            for (auto it = liveQuestions.begin(); it != liveQuestions.end();) {
                if (seen.count(it->first)) {
                    ++it;
                    continue;
                }
                lua.run("_ioracleQuestionDrop(" + std::to_string(it->first) +
                        (it->second.state == 1 ? ",true)" : ",false)"));
                it = liveQuestions.erase(it);
            }
#else
            (void)followers;
#endif
        }
        std::optional<int> settleQuestion(std::uint64_t id, int wager, bool correct) {
#ifdef HYDRA_HAS_LUA
            auto it = liveQuestions.find(id);
            if (it == liveQuestions.end() || wager < 1 || wager > 5)
                return std::nullopt;
            try {
                lua.run("_ioracleWagerCount=_ioracleQuestionSettle(" + std::to_string(id) + "," +
                        std::to_string(wager) + (correct ? ",true)" : ",false)"));
                liveQuestions.erase(it);
                auto value = lua.evaluate("_ioracleWagerCount", menu.root());
                if (std::isfinite(value) && value >= 0 && value <= 9 && std::floor(value) == value)
                    return int(value);
            } catch (...) {
                liveQuestions.erase(id);
                lua.run("_ioracleQuestionDrop(" + std::to_string(id) + ",false)");
                throw;
            }
#else
            (void)id;
            (void)wager;
            (void)correct;
#endif
            return std::nullopt;
        }
        std::optional<int> questionPose(std::uint64_t id) {
            auto it = liveQuestions.find(id);
            if (it != liveQuestions.end() && it->second.pose > 0)
                return it->second.pose;
            return std::nullopt;
        }
        std::optional<int> questionTouch(std::uint64_t id, int rubies, int cost, bool locked) {
#ifdef HYDRA_HAS_LUA
            auto it = liveQuestions.find(id);
            if (it == liveQuestions.end())
                return std::nullopt;
            auto key = std::to_string(id);
            lua.run("_ioracleTouch=_ioracleQuestionTouch(" + key + "," + std::to_string(rubies) +
                    "," + std::to_string(cost) + (locked ? ",true)" : ",false)"));
            auto value = lua.evaluate("_ioracleTouch", menu.root());
            auto pose = lua.evaluate("_ioracleQuestionPose(" + key + ")", menu.root());
            if (pose >= 1 && pose <= 4)
                it->second.pose = int(pose);
            if (value >= 0 && value <= 4 && std::floor(value) == value)
                return int(value);
#else
            (void)id;
            (void)rubies;
            (void)cost;
            (void)locked;
#endif
            return std::nullopt;
        }
        void closeQuestion(std::uint64_t id) {
#ifdef HYDRA_HAS_LUA
            auto it = liveQuestions.find(id);
            if (it == liveQuestions.end())
                return;
            auto key = std::to_string(id);
            lua.run("_ioracleQuestionClose(" + key + ")");
            auto pose = lua.evaluate("_ioracleQuestionPose(" + key + ")", menu.root());
            if (pose >= 1 && pose <= 4)
                it->second.pose = int(pose);
#else
            (void)id;
#endif
        }
        std::optional<bool> liveFollowerStory(std::uint64_t id, bool coupled) {
#ifdef HYDRA_HAS_LUA
            auto it = liveFollowers.find(id);
            if (it == liveFollowers.end() || !it->second)
                return std::nullopt;
            lua.run("_ioracleStory=_ioracleLiveTouch(" + std::to_string(id) +
                    (coupled ? ",true)" : ",false)"));
            auto value = lua.evaluate("_ioracleStory", menu.root());
            if (value == 0 || value == 1)
                return value == 1;
#else
            (void)id;
            (void)coupled;
#endif
            return std::nullopt;
        }
        std::optional<OriginalLua::MiraclePhase> miracleEvent(std::uint64_t id,
                                                              OriginalLua::MiracleEvent event) {
#ifdef HYDRA_HAS_LUA
            using E = OriginalLua::MiracleEvent;
            using P = OriginalLua::MiraclePhase;
            if (!helpersReady || !id || id > 9007199254740991ULL)
                return std::nullopt;
            auto it = miracles.find(id);
            auto phase = it == miracles.end() ? P::None : it->second;
            P expected = P::None;
            if (event == E::Request && phase == P::None)
                expected = P::Request;
            else if (event == E::Accept && phase == P::Request)
                expected = P::Waiting;
            else if (event == E::Execute && phase == P::Waiting)
                expected = P::Shower;
            else if (event == E::ShowerDone && phase == P::Shower)
                expected = P::Thanks;
            else if (!((event == E::Cancel && (phase == P::Request || phase == P::Waiting)) ||
                       (event == E::Dismiss && phase == P::Thanks)))
                return std::nullopt;
            lua.run("_ioracleMiracleResult=_ioracleMiracle(" + std::to_string(id) + "," +
                    std::to_string(int(event)) + ")");
            if (lua.evaluate("_ioracleMiracleResult", menu.root()) != int(expected))
                throw std::runtime_error("Original miracle returned unexpected phase");
            if (expected == P::None)
                miracles.erase(id);
            else
                miracles[id] = expected;
            return expected;
#else
            (void)id;
            (void)event;
            return std::nullopt;
#endif
        }
        void forgetMiracle(std::uint64_t id) {
#ifdef HYDRA_HAS_LUA
            if (miracles.erase(id))
                lua.run("_ioracleForgetMiracle(" + std::to_string(id) + ")");
#else
            (void)id;
#endif
        }
        bool bounceInit(std::uint64_t id) {
#ifdef HYDRA_HAS_LUA
            if (!helpersReady || !id || id > 9007199254740991ULL || bounces.count(id))
                return false;
            lua.run("_ioracleBounceInit(" + std::to_string(id) + ")");
            bounces.insert(id);
            return true;
#else
            (void)id;
            return false;
#endif
        }
        std::optional<OriginalLua::BounceFrame> bounceTick(std::uint64_t id, float dt) {
#ifdef HYDRA_HAS_LUA
            if (!bounces.count(id) || !std::isfinite(dt) || dt < 0 || dt > 60)
                return std::nullopt;
            auto key = std::to_string(id);
            lua.run("_ioracleBounceValue=_ioracleBounceTick(" + key + "," + std::to_string(dt) +
                    ")");
            auto scale = lua.evaluate("_ioracleBounceValue", menu.root());
            if (!std::isfinite(scale) || scale < 0 || scale > 2)
                throw std::runtime_error("Invalid bounce scale");
            return OriginalLua::BounceFrame{
                scale, lua.evaluate("_ioracleBounceActive(" + key + ")", menu.root()) != 0};
#else
            (void)id;
            (void)dt;
            return std::nullopt;
#endif
        }
        bool bounceScale(std::uint64_t id, double width, double scale) {
#ifdef HYDRA_HAS_LUA
            if (!bounces.count(id) || !std::isfinite(width) || !std::isfinite(scale) || width < 0 ||
                scale < 0)
                return false;
            return lua.evaluate("_ioracleBounceScale(" + std::to_string(id) + "," +
                                    std::to_string(width) + "," + std::to_string(scale) + ")",
                                menu.root()) == 1;
#else
            (void)id;
            (void)width;
            (void)scale;
            return false;
#endif
        }
        void forgetBounce(std::uint64_t id) {
#ifdef HYDRA_HAS_LUA
            if (bounces.erase(id))
                lua.run("_ioracleForgetBounce(" + std::to_string(id) + ")");
#else
            (void)id;
#endif
        }
        bool invoke(const std::string& call, int expected) {
#ifdef HYDRA_HAS_LUA
            if (call.empty())
                return false;
            navigation.clear();
            lua.run("_ioracleSpawnCommand = 0");
            lua.run(call);
            if (expected == -1 && (navigation.size() != 1 ||
                                   navigation.front() != std::make_pair(std::string("pushPopUp"),
                                                                        std::string("tutorial1"))))
                return false;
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
    std::optional<int> OriginalLua::mainMenuCommand(int action) {
        return impl_->mainMenuCommand(action);
    }
    std::optional<int> OriginalLua::wagerCount(int wager, bool correct) {
        return impl_->wagerCount(wager, correct);
    }
    std::optional<bool> OriginalLua::followerStory(bool coupled) {
        return impl_->followerStory(coupled);
    }
    void OriginalLua::syncFollowers(const std::vector<objects::PersonObject::Visual>& followers) {
        impl_->syncFollowers(followers);
    }
    std::optional<bool> OriginalLua::liveFollowerStory(std::uint64_t id, bool coupled) {
        return impl_->liveFollowerStory(id, coupled);
    }
    void OriginalLua::syncQuestions(const std::vector<objects::PersonObject::Visual>& followers) {
        impl_->syncQuestions(followers);
    }
    std::optional<int> OriginalLua::settleQuestion(std::uint64_t id, int wager, bool correct) {
        return impl_->settleQuestion(id, wager, correct);
    }
    std::optional<int> OriginalLua::questionPose(std::uint64_t id) {
        return impl_->questionPose(id);
    }
    std::optional<int> OriginalLua::questionTouch(std::uint64_t id, int rubies, int cost,
                                                  bool locked) {
        return impl_->questionTouch(id, rubies, cost, locked);
    }
    void OriginalLua::closeQuestion(std::uint64_t id) { impl_->closeQuestion(id); }
    size_t OriginalLua::liveQuestionCount() const { return impl_->liveQuestions.size(); }
    size_t OriginalLua::liveFollowerCount() const { return impl_->liveFollowers.size(); }
    std::optional<OriginalLua::MiraclePhase> OriginalLua::miracleEvent(std::uint64_t id,
                                                                       MiracleEvent event) {
        return impl_->miracleEvent(id, event);
    }
    std::optional<OriginalLua::MiraclePhase> OriginalLua::miraclePhase(std::uint64_t id) const {
        auto it = impl_->miracles.find(id);
        if (it == impl_->miracles.end())
            return std::nullopt;
        return it->second;
    }
    void OriginalLua::forgetMiracle(std::uint64_t id) { impl_->forgetMiracle(id); }
    bool OriginalLua::bounceInit(std::uint64_t id) { return impl_->bounceInit(id); }
    std::optional<OriginalLua::BounceFrame> OriginalLua::bounceTick(std::uint64_t id, float dt) {
        return impl_->bounceTick(id, dt);
    }
    bool OriginalLua::bounceScale(std::uint64_t id, double width, double scale) {
        return impl_->bounceScale(id, width, scale);
    }
    void OriginalLua::forgetBounce(std::uint64_t id) { impl_->forgetBounce(id); }
    size_t OriginalLua::compiledScripts() const { return impl_->compiled; }
    const std::vector<std::string>& OriginalLua::diagnostics() const { return impl_->errors; }
} // namespace game
