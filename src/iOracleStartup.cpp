#include "game/iOracleStartup.h"
#include "sys/gfx/AssetImage.h"
#include "sys/File.h"
#include <cmath>
#include <algorithm>

void iOracleStartup::load(const std::filesystem::path& data) {
    sys::File::setAssetDir(data.string());
    splash_ = std::make_shared<sys::gfx::Image>(
        sys::gfx::loadAssetImage(data / "gfx/loading/iOracle_splash_01.png"));
    loading_ = sys::res::ResourceAEAnim::Create(data / "xml_bin/loading_animation.bin",
                                                sys::res::AEFormat::Rev1_5);
    bbb_ = sys::res::ResourceAEAnim::Create(data / "xml_bin/bbb_splash.bin",
                                            sys::res::AEFormat::Rev1_5);
    renderer_ = std::make_unique<sys::gfx::AnimationRenderer>(data);
    missingImages_.clear();
    menus_.clear();
    menuErrors_.clear();
    auto available = [&](const sys::res::ResourceAEAnim& anim) {
        bool all = !anim.comps.empty();
        for (const auto& image : anim.images) {
            if (!std::filesystem::is_regular_file(data / image.path)) {
                missingImages_.push_back(image.path);
                all = false;
            }
        }
        return all;
    };
    bbbAvailable_ = available(bbb_);
    loadingAvailable_ = available(loading_);
    for (const auto& entry : std::filesystem::directory_iterator(data / "menus")) {
        if (!entry.is_regular_file() || entry.path().extension() != ".xml")
            continue;
        const auto name = entry.path().stem().string();
        try {
            auto xml = sys::res::loadXML(entry.path());
            if (xml.name != "menu")
                throw std::runtime_error("Unexpected menu root");
            menus_.emplace(name, std::move(xml));
        } catch (const std::exception& e) {
            menuErrors_.emplace(name, e.what());
        }
    }
    // Portable preview sequence: absent original textures skip the corresponding stage.
    phase_ = bbbAvailable_ ? Phase::BBB : Phase::Loading;
    elapsed_ = 0;
    frame_ = sys::gfx::Image(320, 480, {0, 0, 0, 255});
}

void iOracleStartup::tick(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0 || phase_ == Phase::Ready)
        return;
    elapsed_ += seconds;
    if (phase_ == Phase::BBB && elapsed_ >= bbb_.comps.front().duration()) {
        elapsed_ -= bbb_.comps.front().duration();
        phase_ = Phase::Loading;
    }
    const float loadingTime = loadingAvailable_ ? loading_.comps.front().duration() : 0.f;
    if (phase_ == Phase::Loading && elapsed_ >= loadingTime) {
        phase_ = Phase::Ready;
        elapsed_ = 0;
    }
}

const sys::gfx::Image& iOracleStartup::frame() {
    using namespace sys::gfx;
    if (phase_ == Phase::Ready || (phase_ == Phase::Loading && !loadingAvailable_))
        return *splash_;
    std::fill(frame_.pixels.begin(), frame_.pixels.end(), Color{0, 0, 0, 255});
    if (phase_ == Phase::BBB) {
        if (!renderer_->submit(graphics_, bbb_, bbb_.comps.front(), elapsed_))
            return *splash_;
    } else {
        GfxSprite background;
        background.init(splash_);
        background.SetScale(320.f / splash_->width, 480.f / splash_->height);
        graphics_.submit(background);
        const auto& comp = loading_.comps.front();
        renderer_->submit(graphics_, loading_, comp, elapsed_,
                          Matrix::translation(160 - comp.width * .5f, 240 - comp.height * .5f), 1);
    }
    graphics_.RenderScreen(frame_);
    return frame_;
}
