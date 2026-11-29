#pragma once
#include "sys/gfx/Gfx.h"
#include "sys/res/LegacySpriteAnimation.h"
#include "sys/menu_redux/MenuRuntime.h"
#include "game/XMLToSQL.h"
#include "game/gameworld/tools/pathworld.h"
#include <filesystem>

namespace game {
    // Asset-based rendering harness while the original world layout is reconstructed.
    class WorldPreview {
      public:
        void load(const std::filesystem::path& root);
        void tick(float seconds);
        void resize(int surfaceWidth, int surfaceHeight);
        const sys::gfx::Image& frame(const Question* question = nullptr, int answer = -1,
                                     int followerSprites = 1);
        int touch(float x, float y, int phase, int surfaceWidth = 0, int surfaceHeight = 0);

      private:
        struct Atlas {
            sys::gfx::ResourceSpriteSheet sheet;
            std::shared_ptr<const sys::gfx::Image> image;
            void load(const std::filesystem::path& root, const char* file);
            void submit(sys::gfx::GfxManager& manager, const std::string& name, float x, float y,
                        float scale, float priority, bool hflip = false, bool vflip = false) const;
        };
        Atlas ground_, people_, plants_, buttons_;
        sys::res::LegacySpriteAnimationList animations_;
        sys::gfx::Image frame_, terrain_;
        sys::gfx::GfxManager graphics_;
        std::vector<Pathfinder2D::Pos> walkingPath_;
        float time_ = 0;
        float viewScale_ = 1, viewX_ = 0, viewY_ = 0;
        std::filesystem::path root_;
        std::unique_ptr<sys::menu_redux::MenuRuntime> menu_;
        std::shared_ptr<sys::gfx::Image> menuImage_;
        int menuQuestion_ = -1, menuAction_ = -1, menuAnswer_ = -1, gambleLevel_ = 1;
    };
} // namespace game
