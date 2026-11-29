#pragma once
#include "sys/gfx/Gfx.h"
#include "sys/res/ResourceAEAnim.h"
#include <filesystem>

 // Partial reconstruction of the game-specific startup resource ownership.
class iOracleStartup {
public:
    void load(const std::filesystem::path& data);
    const sys::gfx::Image& splash() const { return splash_; }
    const sys::res::ResourceAEAnim& loadingAnimation() const { return loading_; }
    const sys::res::ResourceAEAnim& bbbSplash() const { return bbb_; }
private:
    sys::gfx::Image splash_;
    sys::res::ResourceAEAnim loading_, bbb_;
};
