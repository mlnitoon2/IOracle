#include "game/WorldPreview.h"
#include "sys/gfx/AssetImage.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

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
    const Image& WorldPreview::frame() {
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
        return frame_;
    }
} // namespace game
