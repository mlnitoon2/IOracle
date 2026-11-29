#include "game/iOracleStartup.h"
#include "sys/res/LegacySpriteAnimation.h"
#include <iostream>
#include <cmath>
#include <array>
#include "sys/store/StoreData.h"
#include "game/WorldPreview.h"
#include "game/OriginalLua.h"

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    try {
        const std::filesystem::path root(argv[1]);
        iOracleStartup startup;
        startup.load(root);
#ifdef HYDRA_HAS_LUA
        game::OriginalLua originalLua(root);
        for (const auto& diagnostic : originalLua.diagnostics())
            std::cerr << "Original Lua: " << diagnostic << '\n';
        if (!originalLua.tutorialStart() || !originalLua.tutorialStop() ||
            originalLua.compiledScripts() == 0)
            return 123;
        int recoveredEditor = 0, recoveredWagers = 0;
        for (int mode : {-1, 0, 1, 2, 3})
            if (auto command = originalLua.editorCommand(mode)) {
                if (*command != mode)
                    return 138;
                ++recoveredEditor;
            }
        for (int wager = 1; wager <= 5; ++wager)
            for (bool correct : {false, true})
                if (auto count = originalLua.wagerCount(wager, correct)) {
                    if (*count != (correct ? 2 * wager - 1 : wager - 1))
                        return 139;
                    ++recoveredWagers;
                }
        if (recoveredEditor != 5 || recoveredWagers != 10)
            return 146;
        for (int action : {103, 197, 106, 199, 136})
            if (originalLua.mainMenuCommand(action) != action)
                return 175;
        std::cout << "Original main menu navigation callbacks 5/5 passed\n";
        for (bool coupled : {false, true}) {
            auto story = originalLua.followerStory(coupled);
            if (!story || *story != coupled)
                return 147;
        }
        game::objects::PersonObject::Visual a, b;
        a.runtimeID = 1001;
        b.runtimeID = 1002;
        a.newbornAge = 0;
        b.newbornAge = -1;
        originalLua.syncFollowers({a, b});
        if (originalLua.liveFollowerCount() != 2 ||
            originalLua.liveFollowerStory(a.runtimeID, false))
            return 150;
        auto story = originalLua.liveFollowerStory(b.runtimeID, true);
        if (!story || !*story)
            return 151;
        a.newbornAge = 60;
        originalLua.syncFollowers({a, b});
        story = originalLua.liveFollowerStory(a.runtimeID, false);
        if (!story || *story)
            return 152;
        story = originalLua.liveFollowerStory(b.runtimeID, false);
        if (!story || *story)
            return 153;
        originalLua.syncFollowers({a});
        if (originalLua.liveFollowerCount() != 1 ||
            originalLua.liveFollowerStory(b.runtimeID, true))
            return 154;
        originalLua.syncFollowers({});
        if (originalLua.liveFollowerCount() != 0)
            return 155;
        game::objects::PersonObject::Visual q1, q2, q3;
        q1.runtimeID = 2001;
        q1.question = 51;
        q1.category = 2;
        q1.state = 1;
        q1.animationAge = 0;
        q2 = q1;
        q2.runtimeID = 2002;
        q2.question = 52;
        q2.category = 5;
        q2.state = 2;
        q3 = q1;
        q3.runtimeID = 2003;
        q3.question = 53;
        originalLua.syncQuestions({q1, q2, q3});
        if (originalLua.liveQuestionCount() != 3 || originalLua.questionPose(2001) != 1 ||
            originalLua.questionPose(2002) != 3)
            return 159;
        q1.animationAge = 60;
        originalLua.syncQuestions({q1, q2});
        if (originalLua.liveQuestionCount() != 2 || originalLua.questionPose(2001) != 2)
            return 160;
        if (originalLua.questionTouch(2001, 0, 10) != 2 ||
            originalLua.questionTouch(2001, 10, 10, true) != 0 ||
            originalLua.questionTouch(2001, 10, 10) != 1 || originalLua.questionPose(2001) != 3)
            return 164;
        originalLua.closeQuestion(2001);
        if (originalLua.questionPose(2001) != 2 || originalLua.questionTouch(2002, 0, 10) != 3)
            return 165;
        originalLua.closeQuestion(2002);
        q1.state = 2;
        q2.state = 4;
        originalLua.syncQuestions({q1, q2});
        if (originalLua.questionPose(2001) != 3 || originalLua.questionPose(2002) != 4)
            return 161;
        q1.state = 4;
        originalLua.syncQuestions({q1, q2});
        if (originalLua.questionPose(2001) != 4)
            return 162;
        if (originalLua.questionTouch(2002, 0, 10, true) != 0 ||
            originalLua.questionTouch(2002, 0, 10) != 4)
            return 166;
        originalLua.closeQuestion(2002);
        if (originalLua.settleQuestion(2001, 4, true) != 7 ||
            originalLua.settleQuestion(2002, 5, false) != 4 || originalLua.liveQuestionCount() != 0)
            return 163;
        using E = game::OriginalLua::MiracleEvent;
        using P = game::OriginalLua::MiraclePhase;
        if (originalLua.miracleEvent(3001, E::Execute) ||
            originalLua.miracleEvent(3001, E::Request) != P::Request ||
            originalLua.miracleEvent(3002, E::Request) != P::Request ||
            originalLua.miracleEvent(3001, E::Accept) != P::Waiting ||
            originalLua.miracleEvent(3002, E::Cancel) != P::None ||
            originalLua.miracleEvent(3001, E::Execute) != P::Shower ||
            originalLua.miracleEvent(3001, E::Dismiss) ||
            originalLua.miraclePhase(3001) != P::Shower ||
            originalLua.miracleEvent(3001, E::ShowerDone) != P::Thanks ||
            originalLua.miracleEvent(3001, E::Dismiss) != P::None || originalLua.miraclePhase(3001))
            return 167;
        if (!originalLua.bounceInit(4001) || !originalLua.bounceInit(4002))
            return 168;
        auto bounce = originalLua.bounceTick(4001, .1f);
        if (!bounce || bounce->scale != 0 || !bounce->active)
            return 169;
        bounce = originalLua.bounceTick(4001, .1f);
        if (!bounce || bounce->scale <= 0 || bounce->scale >= 1)
            return 170;
        auto secondBounce = originalLua.bounceTick(4002, .1f);
        if (!secondBounce || secondBounce->scale != 0 || !secondBounce->active)
            return 171;
        if (!originalLua.bounceScale(4001, 250, 1.2))
            return 172;
        for (int i = 0; i < 25; ++i)
            bounce = originalLua.bounceTick(4001, .1f);
        if (!bounce || bounce->active || std::abs(bounce->scale - 1) > .01)
            return 173;
        originalLua.forgetBounce(4001);
        originalLua.forgetBounce(4002);
        if (originalLua.bounceTick(4001, .1f))
            return 174;
        std::cout << "Original miracle coroutine and independent bounce helpers passed\n";
        std::cout << "Original live questioner lifecycle and settlements passed\n";
        std::cout << "Original live follower coroutine lifecycle passed\n";
        std::cout << "Original follower story/couplestory coroutines passed\n";
        std::cout << "Original Lua editor commands: " << recoveredEditor
                  << "/5; wager evaluations: " << recoveredWagers << "/10\n";
        std::cout << originalLua.compiledScripts()
                  << " original Lua scripts compiled; tutorial start/stop callbacks passed\n";
#endif
        std::cout << startup.menus().size() << " menus parsed; " << startup.menuErrors().size()
                  << " errors\n";
        for (auto& entry : startup.menuErrors())
            std::cerr << entry.first << ": " << entry.second << '\n';
        for (auto& path : startup.missingImages())
            std::cerr << "Missing texture: " << path << '\n';
        if (!startup.menus().count("mainmenu") || !startup.menus().count("tryconnect"))
            return 5;
        startup.tick(.1f);
        if (startup.frame().pixels.empty())
            return 6;
        const std::array<const char*, 8> names = {"bbb_splash",
                                                  "checkmark",
                                                  "xmark",
                                                  "showerTest",
                                                  "level_complete_dance",
                                                  "logo_anim_horizontal",
                                                  "logo_anim_vertical",
                                                  "loading_animation"};
        size_t frames = 0;
        for (auto name : names) {
            auto path = root / "xml_bin" / (std::string(name) + ".bin");
            auto resource = sys::res::ResourceAEAnim::Create(path, sys::res::AEFormat::Rev1_5);
            if (resource.comps.empty())
                return 3;
            for (const auto& comp : resource.comps)
                for (const auto& layer : comp.layers)
                    frames += layer.frames.size();
            std::cout << name << ": " << sys::res::formatName(resource.format) << '\n';
        }
        auto atlas = sys::gfx::ResourceSpriteSheet::Create(root / "sprite_sheets/spritesheet.xml");
        auto list = sys::res::LegacySpriteAnimationList::load(
            root, root / "sprite_sheet_anim/animlist.xml");
        if (atlas.sprites.empty() || list.animations.empty())
            return 4;
        std::cout << frames << " AE keyframes; " << atlas.sprites.size() << " sprite cells; "
                  << list.animations.size() << " animations\n";
        auto store = sys::store::StoreData::load(root / "xml_bin/store_def.bin");
        auto buildings = store.GetGroup("buildings"), rubies = store.GetGroup("rubies"),
             lifeline = store.GetGroup("lifeline");
        if (store.currency.size() != 2 || !buildings || buildings->item.size() != 12 || !rubies ||
            rubies->item.size() != 6 || !lifeline || lifeline->item.size() != 4 ||
            store.GetItem("building12")->price != 5000 ||
            store.GetItem("rubies.20000")->amount != 20000)
            return 7;
        game::WorldPreview world;
        world.load(root);
        if (world.plantAnimationCount() != 12)
            return 149;
        std::cout << "Original plant animation definitions: " << world.plantAnimationCount()
                  << "/12; multi-frame: " << world.animatedPlantCount() << '\n';
        auto first = world.frame().pixels;
        world.tick(.3f);
        const auto& second = world.frame().pixels;
        if (first.empty() || first.size() != second.size())
            return 8;
        bool changed = false;
        for (size_t i = 0; i < first.size(); ++i)
            if (first[i].r != second[i].r || first[i].g != second[i].g ||
                first[i].b != second[i].b) {
                changed = true;
                break;
            }
        if (!changed)
            return 9;
        std::cout << "Original store: 22 items; world preview animates\n";
        game::Question question{
            123, 1, 0, 2000000000, "Will the original font render?", {{1, "Yes"}, {2, "No"}}};
        auto menuFrame = world.frame(&question).pixels;
        auto font = sys::gfx::ResourceSpriteFont::Create(root, "iOracle_font");
        auto title = sys::gfx::ResourceSpriteFont::Create(root, "title_berlin");
        if (font.glyphCount() < 140 || title.glyphCount() < 140 || !font.glyph(U'A'))
            return 13;
        if (menuFrame.empty())
            return 10;
        world.touch(320, 340, 0);
        const auto pressed = world.frame(&question).pixels;
        bool pressChanged = false;
        for (size_t i = 0; i < pressed.size(); ++i)
            if (pressed[i].r != menuFrame[i].r || pressed[i].g != menuFrame[i].g ||
                pressed[i].b != menuFrame[i].b) {
                pressChanged = true;
                break;
            }
        if (!pressChanged)
            return 14;
        if (world.touch(320, 340, 1) != 1)
            return 11;
        world.touch(320, 875, 0);
        if (world.touch(320, 875, 1) != -2)
            return 12;
        world.frame();
        game::Question four{124,
                            1,
                            0,
                            2000000000,
                            "Four answers?",
                            {{1, "One"}, {2, "Two"}, {3, "Three"}, {4, "Four"}}};
        world.frame(&four);
        world.touch(320, 735, 0);
        if (world.touch(320, 735, 1) != 4)
            return 15;
        world.frame();
        world.frame(&question, 1);
        world.touch(540, 490, 0);
        world.touch(540, 490, 1);
        world.touch(320, 720, 0);
        if (world.touch(320, 720, 1) != -15)
            return 16;
        world.frame();
        std::cout << "Original wager assets and native wager selection passed\n";
        std::cout << "Original bitmap-font question panel and native hit testing passed\n";
        for (const auto dims : std::array<std::array<int, 2>, 4>{
                 {{1920, 1080}, {1080, 2400}, {1280, 800}, {640, 960}}}) {
            world.resize(dims[0], dims[1]);
            const auto& rendered = world.frame(&question);
            if (std::abs(double(rendered.width) / rendered.height - double(dims[0]) / dims[1]) >
                .005)
                return 17;
            // Centered menu at uniform scale: first answer at canonical 320,340.
            float scale = std::min(dims[0] / 640.f, dims[1] / 960.f);
            float x = dims[0] * .5f, y = dims[1] * .5f + (340 - 480) * scale;
            world.touch(x, y, 0, dims[0], dims[1]);
            if (world.touch(x, y, 1, dims[0], dims[1]) != 1)
                return 18;
            world.frame();
        }
        std::cout << "Wide, tall, tablet and original-aspect viewport/hit tests passed\n";
        std::set<std::pair<int, int>> land;
        for (int x = 0; x < 5; ++x)
            for (int y = 0; y < 5; ++y)
                land.emplace(x, y);
        land.emplace(5, 2);
        world.updateWorld(land, {{0, 2, 2, 100, true, 200}});
        world.resize(640, 960);
        const auto& garden = world.frame(nullptr, -1, 2);
        if (garden.pixels.empty())
            return 19;
        // Center of the original ruby cell over the purchased plant.
        // Test placement mode on at least one rendered tile and ensure a ruby
        // can be picked independently of the menu action.
        bool picked = false, ruby = false;
        for (int y = 100; y < 800; y += 4)
            for (int x = 20; x < 620; x += 4) {
                if (!picked) {
                    int a = world.touch(float(x), float(y), 1, 640, 960, true);
                    picked = a <= -1000 && a >= -2023;
                }
                if (!ruby)
                    ruby = world.touch(float(x), float(y), 1, 640, 960, false) == -3000;
                if (picked && ruby)
                    break;
            }
        if (!picked || !ruby)
            return 20;
        std::cout << "Plant sprites, expanded land and ruby/placement picking passed\n";
        world.updateHUD(3, 100, {123, 124});
        world.resize(1080, 1920);
        const auto& high = world.frame(nullptr, -1, 3);
        if (high.width < 640 || high.height < 960)
            return 21;
        bool questionHit = false;
        for (int y = 200; y < 1500 && !questionHit; y += 8)
            for (int x = 30; x < 1050; x += 8)
                if (world.touch(float(x), float(y), 1, 1080, 1920, false) == -4000) {
                    questionHit = true;
                    break;
                }
        if (!questionHit || world.questionAt(0) != 123)
            return 22;
        if (world.touch(80, 1850, 1, 1080, 1920, false) != -4)
            return 23;
        std::cout << "High resolution HUD and world question interaction passed\n";
        world.resize(640, 960);
        auto beforePan = world.frame().pixels;
        world.touch(320, 450, 0, 640, 960);
        world.touch(420, 500, 3, 640, 960);
        if (world.touch(420, 500, 1, 640, 960) != -1)
            return 24;
        world.resize(640, 960);
        auto afterPan = world.frame().pixels;
        bool panChanged = false;
        for (size_t i = 0; i < beforePan.size(); ++i)
            if (beforePan[i].r != afterPan[i].r || beforePan[i].g != afterPan[i].g) {
                panChanged = true;
                break;
            }
        if (!panChanged)
            return 25;
        world.zoom(1.3f);
        world.resize(640, 960);
        world.frame();
        if (world.touch(80, 920, 0, 640, 960) != -1 || world.touch(80, 920, 1, 640, 960) != -4)
            return 26;
        std::cout << "Camera drag, zoom and fixed HUD hit tests passed\n";
        world.updateHUD(3, 100, {}, {123});
        world.frame(nullptr, -1, 3);
        bool resultHit = false;
        for (int y = 80; y < 850 && !resultHit; y += 8)
            for (int x = 20; x < 620; x += 8)
                if (world.touch(float(x), float(y), 1, 640, 960, false) == -5000) {
                    resultHit = true;
                    break;
                }
        if (!resultHit || world.resultAt(0) != 123)
            return 27;
        world.resolveAnimation(123, true);
        if (auto delay = list.animations.find("DELAY"); delay != list.animations.end())
            std::cout << "Recovered resolution DELAY duration: " << delay->second.duration()
                      << '\n';
        world.updateHUD(6, 101, {}, {});
        world.tick(.15f);
        world.frame(nullptr, -1, 6);
        std::cout << "Resolved follower picking and burst animation passed\n";
        game::Question tutorial{-100, 0, 0, 0, "Welcome to I, Oracle", {{128, "Continue"}}};
        world.setPanelArt("gfx/menus/help_screen_01");
        world.frame(&tutorial);
        world.touch(320, 795, 0);
        if (world.touch(320, 795, 1) != 128)
            return 28;
        world.setPanelArt({});
        world.frame();
        for (const auto* name : {"audio/music/iOTheme1test.mp3", "audio/sfx/correct.wav",
                                 "audio/sfx/wrong.wav", "audio/sfx/grow.wav"})
            if (!std::filesystem::is_regular_file(root / name))
                return 29;
        std::cout << "Tutorial artwork and original audio assets verified\n";
        world.frame();
        if (!sys::gfx::ResourceSpriteSheet::Create(root / "sprite_sheets/plants.xml")
                 .findSpriteByName("wtree"))
            return 30;
        world.resize(640, 960);
        world.frame();
        if (world.touch(580, 920, 0, 640, 960) != -1 || world.touch(580, 920, 1, 640, 960) != -3)
            return 31;
        if (world.touch(320, 940, 0, 640, 960) != -1 || world.touch(320, 940, 1, 640, 960) != -5)
            return 32;
        std::cout << "Original world tree and corner HUD controls verified\n";
        game::objects::PersonObject::Visual red, green;
        red.x = 2;
        red.y = 3;
        red.color = {244, 92, 105};
        red.coupled = true;
        green.x = 3;
        green.y = 1;
        green.color = {74, 240, 121};
        green.dx = 1;
        green.denomination = 10;
        world.updateHUD(11, 100, {});
        world.updateFollowers({red, green});
        auto colored = world.frame().pixels;
        green.x = 4;
        world.updateFollowers({red, green});
        auto moved = world.frame().pixels;
        bool motionChanged = false;
        for (size_t i = 0; i < moved.size(); ++i)
            if (moved[i].r != colored[i].r || moved[i].g != colored[i].g) {
                motionChanged = true;
                break;
            }
        if (!motionChanged)
            return 33;
        std::cout << "Live colored followers, denomination sprites and movement passed\n";
        game::Question storePanel{-200, 0, 0, 0, "STORE", {}};
        for (int i = 0; i < 9; ++i)
            storePanel.answers.push_back({200 + i, std::to_string(25 * (i + 1))});
        storePanel.answers.push_back({120, "Next page"});
        world.setPanelArt("store");
        world.frame(&storePanel);
        world.touch(190, 310, 0);
        if (world.touch(190, 310, 1) != 200)
            return 34;
        world.touch(450, 630, 0);
        if (world.touch(450, 630, 1) != 208)
            return 35;
        world.touch(320, 780, 0);
        if (world.touch(320, 780, 1) != 120)
            return 36;
        world.setPanelArt({});
        world.frame();
        std::cout << "Original nine-item illustrated plant store passed\n";
        game::Question cached{-201, 0, 0, 0, "Practice", {{140, "Continue"}}};
        world.frame(&cached);
        const auto revision = world.frameRevision();
        world.frame(&cached);
        if (world.frameChanged() || world.frameRevision() != revision)
            return 37;
        world.touch(320, 360, 3);
        world.frame(&cached);
        if (world.frameChanged())
            return 38;
        world.touch(320, 360, 0);
        world.frame(&cached);
        if (!world.frameChanged() || world.frameRevision() == revision)
            return 39;
        if (world.touch(320, 360, 1) != 140)
            return 40;
        world.frame();
        // A marker covering the HUD cannot steal a Store or Menu tap.
        game::objects::PersonObject::Visual guide;
        guide.question = 9020;
        guide.state = 1;
        guide.x = 2;
        guide.y = 2;
        world.updateHUD(1, 0, {9020});
        world.updateFollowers({guide});
        world.resize(640, 960);
        world.frame();
        if (world.touch(580, 920, 0, 640, 960) != -1 || world.touch(580, 920, 1, 640, 960) != -3)
            return 41;
        std::cout
            << "Cached modal, move-event, server question marker and HUD priority tests passed\n";
        world.updateHUD(1, 0, {9020});
        guide.question = 9020;
        guide.state = 1;
        world.updateFollowers({guide});
        world.tick(10.f);
        world.frame();
        if (!world.firstQuestionVisible())
            return 42;
        std::cout << "First real questioner visibility verified\n";
        // Panning and pinching must reuse the static island raster.
        world.dismissPanel();
        world.resize(640, 960);
        game::Question mainMenu{-222,
                                0,
                                0,
                                0,
                                "Main Menu",
                                {{103, "Options"},
                                 {197, "Store"},
                                 {106, "Get Rubies"},
                                 {199, "Level Edit"},
                                 {136, "Back"}}};
        world.setPanelArt("mainmenu");
        world.frame(&mainMenu);
        for (int i = 0; i < 5; ++i) {
            const int y = 230 + i * 110 + (i == 4 ? 10 : 0);
            world.touch(320, y, 0);
            if (world.touch(320, y, 1) != mainMenu.answers[i].id)
                return 176;
        }
        world.setMainMenuScale(.5f);
        world.frame(&mainMenu);
        world.touch(320, 355, 0);
        if (world.touch(320, 355, 1) != 103)
            return 177;
        world.dismissPanel();
        world.resize(640, 960);
        world.frame();
        auto cachedIsland = world.islandRevision();
        world.touch(320, 450, 0, 640, 960);
        world.touch(390, 500, 3, 640, 960);
        world.touch(390, 500, 1, 640, 960);
        world.resize(640, 960);
        world.frame();
        if (world.islandRevision() != cachedIsland)
            return 43;
        world.zoom(.8f);
        world.resize(640, 960);
        world.frame();
        if (world.islandRevision() != cachedIsland)
            return 44;
        std::cout << "Camera-independent terrain raster reuse passed\n";
        game::Question survey{
            990, 1, 1, 2000000000, "Which option do you prefer?", {{1, "A"}, {2, "B"}}};
        world.dismissPanel();
        world.frame(&survey);
        survey.text = "What will be the most popular answer?";
        world.dismissPanel();
        world.frame(&survey);
        world.touch(320, 360, 0);
        if (world.touch(320, 360, 1) != 1)
            return 45;
        world.frame(&survey, 1);
        world.dismissPanel();
        std::cout << "Survey second-stage question and wager panel verified\n";
        game::objects::PersonObject::Visual storyPerson;
        storyPerson.x = 2;
        storyPerson.y = 2;
        storyPerson.name = "Test follower";
        storyPerson.category = 2;
        world.updateHUD(1, 100, {});
        world.updateFollowers({storyPerson});
        world.frame();
        bool storyHit = false;
        for (int y = 80; y < 850 && !storyHit; y += 5)
            for (int x = 20; x < 620; x += 5) {
                if (world.touch(float(x), float(y), 1, 640, 960) == -6) {
                    storyHit = true;
                    break;
                }
            }
        if (!storyHit || !world.selectedStory() || world.selectedStory()->name != "Test follower")
            return 46;
        game::Question storyPanel{
            -220, 0, 0, 0, "Name: Test follower\nCategory: Movies", {{137, "Continue"}}};
        world.setPanelArt("story");
        world.frame(&storyPanel);
        world.touch(320, 760, 0);
        if (world.touch(320, 760, 1) != 137)
            return 47;
        world.dismissPanel();
        std::cout << "Follower story hit and native story panel passed\n";
        game::Question plantStats{-221,
                                  0,
                                  0,
                                  0,
                                  "Next Ruby Spawn: Ready\nRegen: +3 rubies\nPopulation Cap: +10 "
                                  "people\nLove Factor: +1 love",
                                  {{136, "Continue"}}};
        world.setPanelArt("plantstat:0");
        world.frame(&plantStats);
        world.touch(320, 860, 0);
        if (world.touch(320, 860, 1) != 136)
            return 148;
        world.dismissPanel();
        world.dismissPanel();
        world.resize(640, 960);
        world.frame();
        world.setPlacement(0);
        world.frame();
        world.touch(60, 920, 0, 640, 960, true);
        int placed = world.touch(60, 920, 1, 640, 960, true);
        if (placed > -1000 || placed < -2023)
            return 48;
        world.touch(580, 920, 0, 640, 960, true);
        if (world.touch(580, 920, 1, 640, 960, true) != -7)
            return 49;
        world.setPlacement(-1);
        world.frame();
        std::cout << "Original placement grid and confirm/cancel controls verified\n";
        if (!startup.menus().count("editor"))
            return 128;
        world.setEditor(1);
        world.frame();
        bool editorHit = false;
        for (int y = 200; y < 760 && !editorHit; y += 20)
            for (int x = 100; x < 540 && !editorHit; x += 20) {
                world.touch(float(x), float(y), 0, 640, 960);
                int cell = world.touch(float(x), float(y), 1, 640, 960);
                editorHit = cell <= -7000 && cell >= -8023;
            }
        if (!editorHit)
            return 129;
        world.setEditor(0);
        world.touch(320, 480, 0, 640, 960);
        if (world.touch(320, 480, 1, 640, 960) != -1)
            return 130;
        world.setEditor(-1);
        world.frame();
        std::cout << "Editor asset, terrain picking and lock mode verified\n";
        game::Question poll{991, 1, 0, 2000000000, "Poll", {{0, "Yes"}, {1, "No"}}};
        world.dismissPanel();
        world.frame(&poll);
        world.touch(130, 880, 0);
        if (world.touch(130, 880, 1) != -20)
            return 50;
        world.touch(500, 880, 0);
        if (world.touch(500, 880, 1) != -21)
            return 51;
        world.dismissPanel();
        world.setSurveyChart({{"Yes - 75%", 750}, {"No - 25%", 250}});
        game::Question chart{-991, 0, 0, 0, "Survey results", {{145, "Continue"}}};
        world.frame(&chart);
        world.touch(320, 810, 0);
        if (world.touch(320, 810, 1) != 145)
            return 52;
        world.dismissPanel();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
