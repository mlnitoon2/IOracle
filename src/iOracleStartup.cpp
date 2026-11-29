#include "game/iOracleStartup.h"
#include "sys/gfx/AssetImage.h"
#include "sys/File.h"

void iOracleStartup::load(const std::filesystem::path& data) {
    auto splash = sys::gfx::loadAssetImage(data / "gfx/loading/iOracle_splash_01.png");
    auto loading = sys::res::ResourceAEAnim::Create(data / "xml_bin/loading_animation.bin",
                                                     sys::res::AEFormat::Rev1_5);
    auto bbb = sys::res::ResourceAEAnim::Create(data / "xml_bin/bbb_splash.bin",
                                                 sys::res::AEFormat::Rev1_5);
    sys::File::setAssetDir(data.string());
    splash_ = std::move(splash);
    loading_ = std::move(loading);
    bbb_ = std::move(bbb);
}
