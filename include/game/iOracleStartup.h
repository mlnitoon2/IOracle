#pragma once
#include "sys/gfx/AnimationRenderer.h"
#include "sys/res/Resources.h"
#include <filesystem>
#include <map>
#include <vector>

class iOracleStartup {
  public:
    enum class Phase { BBB, Loading, Ready };
    void load(const std::filesystem::path& data);
    void tick(float seconds);
    const sys::gfx::Image& frame();
    const sys::gfx::Image& splash() const { return *splash_; }
    const sys::res::ResourceAEAnim& loadingAnimation() const { return loading_; }
    const sys::res::ResourceAEAnim& bbbSplash() const { return bbb_; }
    const auto& missingImages() const { return missingImages_; }
    const auto& menus() const { return menus_; }
    const auto& menuErrors() const { return menuErrors_; }
    Phase phase() const { return phase_; }

  private:
    std::shared_ptr<sys::gfx::Image> splash_;
    sys::res::ResourceAEAnim loading_, bbb_;
    std::unique_ptr<sys::gfx::AnimationRenderer> renderer_;
    sys::gfx::GfxManager graphics_;
    sys::gfx::Image frame_;
    std::map<std::string, sys::res::XmlNode> menus_;
    std::map<std::string, std::string> menuErrors_;
    std::vector<std::string> missingImages_;
    Phase phase_ = Phase::Ready;
    float elapsed_ = 0;
    bool bbbAvailable_ = false, loadingAvailable_ = false;
};
