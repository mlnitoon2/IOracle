#pragma once
#include "sys/gfx/Gfx.h"
#include "sys/res/LegacySpriteAnimation.h"
#include <filesystem>

namespace game {
    // Asset-based rendering harness while the original world layout is reconstructed.
    class WorldPreview {
      public:
        void load(const std::filesystem::path& root);
        void tick(float seconds);
        const sys::gfx::Image& frame();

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
        float time_ = 0;
    };
} // namespace game
