#include "game/WorldPreview.h"
#include "sys/gfx/AssetImage.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <sstream>

namespace game {
    using namespace sys::gfx;
    void WorldPreview::Atlas::load(const std::filesystem::path& root, const char* file) {
        sheet.Open(root / file);
        image = std::make_shared<Image>(loadAssetImage(root / sheet.imagePath));
    }
    void WorldPreview::Atlas::submit(GfxManager& manager, const std::string& name, float x, float y,
                                     float scale, float priority, bool hflip, bool vflip) const {
        auto cell = sheet.findSpriteByName(name);
        if (!cell)
            throw std::runtime_error("Missing sprite: " + name);
        GfxSprite sprite;
        sprite.image = image;
        sprite.cell = *cell;
        sprite.SetPos(x, y);
        sprite.SetScale(scale, scale);
        sprite.SetPriority(priority);
        sprite.setHFlip(hflip);
        sprite.setVFlip(vflip);
        manager.submit(std::move(sprite));
    }
    void WorldPreview::load(const std::filesystem::path& root) {
        root_ = root;
        menu_.reset();
        menuImage_.reset();
        menuQuestion_ = -1;
        ground_.load(root, "sprite_sheets/bg.xml");
        people_.load(root, "sprite_sheets/spritesheet.xml");
        plants_.load(root, "sprite_sheets/plants_0_13.xml");
        buttons_.load(root, "sprite_sheets/buttons.xml");
        animations_ = sys::res::LegacySpriteAnimationList::load(
            root, root / "sprite_sheet_anim/animlist.xml");
        terrain_ = Image(320, 480, {143, 197, 220, 255});
        frame_ = terrain_;
        // Original tiles are 128x64. This 5x5 grid is a temporary render fixture,
        // not the saved world or original terrain generator.
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 5; ++col) {
                float x = 128.f + (col - row) * 32.f, y = 135.f + (col + row) * 16.f;
                ground_.submit(graphics_, "grass_tile_0" + std::to_string(1 + (row + col) % 8), x,
                               y, .5f, float(row + col));
            }
        graphics_.RenderScreen(terrain_);
        time_ = 0;
    }
    void WorldPreview::tick(float seconds) {
        if (std::isfinite(seconds) && seconds > 0)
            time_ = std::fmod(time_ + seconds, 16.f);
    }
    const Image& WorldPreview::frame(const Question* question) {
        frame_ = terrain_;
        plants_.submit(graphics_, "plant01", 138, 145, .5f, 1);
        const bool right = time_ < 8;
        const auto& a = animations_.animations.at(right ? "WALK_DOWNRIGHT" : "WALK_UPLEFT");
        const auto* frame = a.at(time_);
        if (frame) {
            float travel = right ? time_ / 8.f : (16.f - time_) / 8.f;
            people_.submit(graphics_, frame->sprite, 72 + travel * 112 + frame->xOffset * .5f,
                           145 + travel * 56 + frame->yOffset * .5f, .5f, 2, frame->hFlip,
                           frame->vFlip);
        }
        buttons_.submit(graphics_, "menubutton_idle", 138, 423, .5f, 10);
        graphics_.RenderScreen(frame_);
        if (!question) {
            menu_.reset();
            menuImage_.reset();
            menuQuestion_ = -1;
            return frame_;
        }
        if (!menuImage_ || menuQuestion_ != question->id) {
            // Adapt the recovered question.xml / template_question_archive
            // layout to the existing portable runtime. Full Lua is not yet bound.
            if (question->answers.empty() || question->answers.size() > 4)
                throw std::runtime_error("Unsupported question answer count");
            std::ostringstream xml;
            xml << "<menu name='question'>";
            auto panel = [&](const std::string& name, int y, int height, const char* box,
                             bool touch) {
                xml << "<boxComponent name='" << name << "_box' boxName='" << box
                    << "' absoluteX='40' absoluteY='" << y << "' width='560' height='" << height
                    << "' priority='20'/>" << "<textComponent name='" << name
                    << "' font='iOracle_font' alignment='1' size='0.9' autoScale='1' multiline='1' "
                       "verticalCenter='1'"
                    << " absoluteX='78' absoluteY='" << y + 12 << "' width='484' height='"
                    << height - 24 << "' priority='0'/>";
                if (touch)
                    xml << "<touchComponent name='" << name << "_touch' absoluteX='40' absoluteY='"
                        << y << "' width='560' height='" << height
                        << "' priority='-10'><event name='onTouchDown'>press</event><event "
                           "name='onTouchRelease'>release</event><event name='onTouchUp' "
                           "params='component, "
                           "element'>select</event></touchComponent>";
            };
            panel("contents", 70, 180, "boxes/textbox_green.xml", false);
            xml << "<spriteComponent name='speechhook' "
                   "spriteName='gfx/box/textbox_green/speechhook' absoluteX='338' absoluteY='226' "
                   "width='64' height='77' priority='10'/>";
            for (size_t i = 0; i < question->answers.size(); ++i)
                panel("answer" + std::to_string(i), 308 + int(i) * 126, 116,
                      "boxes/textbox_purple_oneline.xml", true);
            panel("back", 830, 100, "boxes/textbox_blue.xml", true);
            xml << "</menu>";
            auto runtime = std::make_unique<sys::menu_redux::MenuRuntime>(root_);
            runtime->resize(640, 960);
            runtime->load(sys::res::parseXML(xml.str()));
            runtime->node(runtime->find(1, "contents")).set("text", question->text);
            runtime->node(runtime->find(1, "back")).set("text", std::string("Back"));
            for (size_t i = 0; i < question->answers.size(); ++i)
                runtime->node(runtime->find(1, "answer" + std::to_string(i)))
                    .set("text", question->answers[i].text);
            std::vector<int> ids;
            for (const auto& a : question->answers)
                ids.push_back(a.id);
            runtime->nativeEvent = [this, ids](auto& m, unsigned id, const std::string& event) {
                const auto& name = m.node(id).name;
                if (event == "onTouchDown" || event == "onTouchRelease") {
                    if (name.rfind("answer", 0) == 0 && name.size() > 6) {
                        auto box = m.find(1, name.substr(0, name.size() - 6) + "_box");
                        if (box)
                            m.node(box).set("boxName",
                                            std::string(event == "onTouchDown"
                                                            ? "boxes/textbox_purple_down.xml"
                                                            : "boxes/textbox_purple_oneline.xml"));
                    }
                    return true;
                }
                if (event != "onTouchUp")
                    return false;
                if (name == "back_touch")
                    menuAction_ = -2;
                else
                    for (size_t i = 0; i < ids.size(); ++i)
                        if (name == "answer" + std::to_string(i) + "_touch")
                            menuAction_ = ids[i];
                return true;
            };
            runtime->initialize();
            auto image = std::make_shared<Image>(640, 960, Color{0, 0, 0, 105});
            runtime->submit(graphics_);
            graphics_.RenderScreen(*image);
            if (!runtime->diagnostics.empty())
                throw std::runtime_error(runtime->diagnostics.front());
            menu_ = std::move(runtime);
            menuImage_ = std::move(image);
            menuQuestion_ = question->id;
        }
        GfxSprite overlay;
        overlay.init(menuImage_);
        overlay.SetScale(.5f, .5f);
        graphics_.submit(overlay);
        graphics_.RenderScreen(frame_);
        return frame_;
    }
    int WorldPreview::touch(float x, float y, int phase) {
        if (!menu_)
            return phase == 1 && x >= 0 && y >= 0 ? -3 : -1;
        menuAction_ = -1;
        if (phase == 0)
            menu_->touchDown(x, y);
        else if (phase == 1)
            menu_->touchUp(x, y);
        else if (phase == 2)
            menu_->touchCancel();
        if (menuImage_) {
            std::fill(menuImage_->pixels.begin(), menuImage_->pixels.end(), Color{0, 0, 0, 105});
            menu_->submit(graphics_);
            graphics_.RenderScreen(*menuImage_);
        }
        return menuAction_;
    }
} // namespace game
