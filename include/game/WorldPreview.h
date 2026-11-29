#pragma once
#include "sys/gfx/Gfx.h"
#include "sys/res/LegacySpriteAnimation.h"
#include "sys/menu_redux/MenuRuntime.h"
#include "game/XMLToSQL.h"
#include "game/PersistentData.h"
#include "game/EyeInSky/EyeInSky.h"
#include "game/gameworld/objects/PersonObject.h"
#include <set>
#include "game/gameworld/tools/pathworld.h"
#include <filesystem>
#include <optional>

namespace game {
    // Asset-based rendering harness while the original world layout is reconstructed.
    class WorldPreview {
      public:
        void load(const std::filesystem::path& root);
        size_t plantAnimationCount() const;
        size_t animatedPlantCount() const;
        void tick(float seconds);
        void updateHUD(int population, int rubies, const std::vector<int>& questionIDs,
                       const std::vector<int>& resultIDs = {}, int capacity = 100);
        void updateFollowers(std::vector<objects::PersonObject::Visual> followers);
        int questionAt(size_t index) const { return questionIDs_.at(index); }
        int resultAt(size_t index) const { return resultIDs_.at(index); }
        const auto& selectedStory() const { return selectedStory_; }
        void resolveAnimation(int id, bool correct);
        void resize(int surfaceWidth, int surfaceHeight);
        void zoom(float factor);
        void setPlacement(int type);
        void dismissPanel();
        bool firstQuestionVisible() const;
        std::uint64_t islandRevision() const { return islandRevision_; }
        bool frameChanged() const { return frameChanged_; }
        std::uint64_t frameRevision() const { return frameRevision_; }
        void setLifelines(int state) { lifelineState_ = state; }
        void setSurveyChart(std::vector<std::pair<std::string, int>> bars) {
            chartBars_ = std::move(bars);
            panelArt_ = "chart";
        }
        void setPanelArt(std::string art) {
            panelArt_ = std::move(art);
            mainMenuScale_ = 1;
        }
        bool mainMenuActive() const { return panelArt_ == "mainmenu"; }
        void setMainMenuScale(float scale);
        void updateWorld(const std::set<std::pair<int, int>>& land,
                         const std::vector<PersistentData::PlantState>& plants,
                         const std::set<std::pair<int, int>>& paths = {
                             {0, 1}, {0, 2}, {1, 0}, {1, 1}, {2, 0}});
        void setEditor(int mode);
        int editorMode() const { return editorMode_; }
        const sys::gfx::Image& frame(const Question* question = nullptr, int answer = -1,
                                     int followerSprites = 1);
        int touch(float x, float y, int phase, int surfaceWidth = 0, int surfaceHeight = 0,
                  bool placing = false);

      private:
        struct Atlas {
            sys::gfx::ResourceSpriteSheet sheet;
            std::shared_ptr<const sys::gfx::Image> image;
            void load(const std::filesystem::path& root, const char* file);
            void submit(sys::gfx::GfxManager& manager, const std::string& name, float x, float y,
                        float scale, float priority, bool hflip = false, bool vflip = false,
                        unsigned char alpha = 255,
                        std::array<unsigned char, 3> tint = {255, 255, 255}) const;
        };
        Atlas ground_, people_, plants_, buttons_, tree_;
        struct PlantAnimation {
            sys::res::LegacySpriteAnimation animation;
            const Atlas* atlas = nullptr;
        };
        std::array<std::optional<PlantAnimation>, 12> plantAnimations_;
        std::map<std::string, Atlas> plantAnimationAtlases_;
        bool submitPlant(int type, float x, float y, float scale, float priority, float seconds,
                         unsigned char alpha = 255);
        float plantAnimationTime_ = 0;
        sys::res::LegacySpriteAnimationList animations_, level2_, level3_;
        std::vector<objects::PersonObject::Visual> followers_;
        bool liveFollowers_ = false;
        struct StoryHit {
            objects::PersonObject::Visual person;
            float x, y, w, h;
        };
        std::vector<StoryHit> storyHits_;
        std::optional<objects::PersonObject::Visual> selectedStory_;
        std::shared_ptr<sys::gfx::Image> heart_, gridBlack_, gridRed_;
        int placementType_ = -1;
        int editorMode_ = -1;
        std::set<std::pair<int, int>> paths_;
        std::pair<int, int> placementCell_{2, 2};
        bool placementValid() const;
        sys::gfx::Image frame_, terrain_;
        sys::gfx::GfxManager graphics_;
        std::vector<Pathfinder2D::Pos> walkingPath_;
        std::set<std::pair<int, int>> land_, occupied_;
        std::vector<PersistentData::PlantState> worldPlants_;
        float landScale_ = 1, landX_ = 128, landY_ = 135;
        float baseLandScale_ = 1, baseLandX_ = 128, baseLandY_ = 135;
        EyeInSky camera_{320, 480, 0};
        float touchX_ = 0, touchY_ = 0, lastTouchX_ = 0, lastTouchY_ = 0;
        bool dragging_ = false, worldTouch_ = false;
        std::shared_ptr<sys::gfx::Image> clouds_;
        sys::gfx::Image backdrop_;
        bool terrainDirty_ = true, islandDirty_ = true;
        sys::gfx::Image islandLayer_;
        float islandDensity_ = 0;
        std::uint64_t islandRevision_ = 0;
        std::vector<int> questionIDs_, resultIDs_;
        std::vector<std::pair<float, float>> resultLocations_;
        std::map<int, float> questionAge_;
        float resolutionTime_ = -1;
        EyeInSky::Vec2 resolutionPosition_;
        bool resolutionCorrect_ = false;
        float resolutionDelay_ = 0;
        void focusWorldPoint(float x, float y);
        std::vector<std::pair<float, float>> questionLocations_;
        int population_ = 0, rubies_ = 0, capacity_ = 100;
        std::unique_ptr<sys::menu_redux::MenuRuntime> hud_;
        std::shared_ptr<sys::gfx::Image> hudImage_;
        bool hudDirty_ = true;
        bool modalDirty_ = true, menuImageDirty_ = false, frameChanged_ = true;
        int hudPressed_ = -1;
        std::uint64_t frameRevision_ = 0;
        float time_ = 0;
        float viewScale_ = 1, viewX_ = 0, viewY_ = 0;
        std::filesystem::path root_;
        std::string panelArt_;
        float mainMenuScale_ = 1;
        int lifelineState_ = 0;
        std::vector<std::pair<std::string, int>> chartBars_;
        std::unique_ptr<sys::menu_redux::MenuRuntime> menu_;
        std::shared_ptr<sys::gfx::Image> menuImage_;
        int menuQuestion_ = -1, menuAction_ = -1, menuAnswer_ = -1, gambleLevel_ = 1;
    };
} // namespace game
