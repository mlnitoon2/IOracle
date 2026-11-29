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
                                     float scale, float priority, bool hflip, bool vflip,
                                     unsigned char alpha, std::array<unsigned char, 3> tint) const {
        auto cell = sheet.findSpriteByName(name);
        if (!cell)
            throw std::runtime_error("Missing sprite: " + name);
        GfxSprite sprite;
        sprite.image = image;
        sprite.cell = *cell;
        sprite.SetPos(x, y);
        sprite.SetScale(scale, scale);
        sprite.SetPriority(priority);
        sprite.SetColor(tint[0], tint[1], tint[2], alpha);
        sprite.setHFlip(hflip);
        sprite.setVFlip(vflip);
        manager.submit(std::move(sprite));
    }
    size_t WorldPreview::plantAnimationCount() const {
        return std::count_if(plantAnimations_.begin(), plantAnimations_.end(),
                             [](const auto& anim) { return anim.has_value(); });
    }
    size_t WorldPreview::animatedPlantCount() const {
        return std::count_if(
            plantAnimations_.begin(), plantAnimations_.end(),
            [](const auto& anim) { return anim && anim->animation.frames.size() > 1; });
    }
    bool WorldPreview::submitPlant(int type, float x, float y, float scale, float priority,
                                   float seconds, unsigned char alpha) {
        if (type < 0 || type >= 12)
            return false;
        if (const auto& entry = plantAnimations_[type]) {
            if (const auto* frame = entry->animation.at(seconds)) {
                const auto* cell = entry->atlas->sheet.findSpriteByName(frame->sprite);
                if (cell) {
                    entry->atlas->submit(
                        graphics_, frame->sprite,
                        viewX_ + (x - (cell->ox + cell->w * .5f) * scale + frame->xOffset * scale) *
                                     viewScale_,
                        viewY_ + (y - (cell->oy + cell->h) * scale + frame->yOffset * scale) *
                                     viewScale_,
                        scale * viewScale_, priority, frame->hFlip, frame->vFlip, alpha);
                    return true;
                }
            }
        }
        const auto name =
            "plant" + std::string(type + 1 < 10 ? "0" : "") + std::to_string(type + 1);
        if (const auto* cell = plants_.sheet.findSpriteByName(name)) {
            plants_.submit(graphics_, name,
                           viewX_ + (x - (cell->ox + cell->w * .5f) * scale) * viewScale_,
                           viewY_ + (y - (cell->oy + cell->h) * scale) * viewScale_,
                           scale * viewScale_, priority, false, false, alpha);
            return true;
        }
        return false;
    }
    void WorldPreview::load(const std::filesystem::path& root) {
        root_ = root;
        setLinearSpriteSampling(true);
        hud_.reset();
        hudImage_.reset();
        hudDirty_ = true;
        modalDirty_ = true;
        menuImageDirty_ = false;
        frameChanged_ = true;
        menu_.reset();
        menuImage_.reset();
        menuQuestion_ = -1;
        clouds_ = std::make_shared<Image>(loadAssetImage(root / "gfx/bg/cloud_tile.png"));
        backdrop_ = Image();
        islandLayer_ = Image();
        islandDirty_ = true;
        islandDensity_ = 0;
        camera_ = EyeInSky(320, 480, 0);
        gridBlack_ = std::make_shared<Image>(loadAssetImage(root / "gfx/bg/grid_black.png"));
        gridRed_ = std::make_shared<Image>(loadAssetImage(root / "gfx/bg/grid_red.png"));
        placementType_ = -1;
        editorMode_ = -1;
        ground_.load(root, "sprite_sheets/bg.xml");
        people_.load(root, "sprite_sheets/spritesheet.xml");
        plants_.load(root, "sprite_sheets/plants_0_13.xml");
        tree_.load(root, "sprite_sheets/plants.xml");
        buttons_.load(root, "sprite_sheets/buttons.xml");
        plantAnimations_ = {};
        plantAnimationAtlases_.clear();
        plantAnimationTime_ = 0;
        for (int type = 0; type < 12; ++type) {
            try {
                auto anim = sys::res::LegacySpriteAnimation::load(
                    root / "sprite_sheet_anim/Plants" /
                    ("plant" + std::to_string(type + 1) + ".xml"));
                std::filesystem::path sheet(anim.sheetPath);
                if (sheet.is_absolute())
                    continue;
                bool safe = true;
                for (const auto& part : sheet)
                    if (part == "..")
                        safe = false;
                if (!safe)
                    continue;
                const Atlas* atlas = &plants_;
                if (sheet.generic_string() != "sprite_sheets/plants_0_13.xml") {
                    auto key = sheet.generic_string();
                    auto it = plantAnimationAtlases_.find(key);
                    if (it == plantAnimationAtlases_.end()) {
                        Atlas loaded;
                        loaded.load(root, key.c_str());
                        it = plantAnimationAtlases_.emplace(key, std::move(loaded)).first;
                    }
                    atlas = &it->second;
                }
                if (std::all_of(anim.frames.begin(), anim.frames.end(), [&](const auto& frame) {
                        return atlas->sheet.findSpriteByName(frame.sprite) != nullptr;
                    }))
                    plantAnimations_[type] = PlantAnimation{std::move(anim), atlas};
            } catch (const std::exception&) {
                // Missing original animation or sheet: keep the surviving static atlas.
            }
        }
        animations_ = sys::res::LegacySpriteAnimationList::load(
            root, root / "sprite_sheet_anim/animlist.xml");
        level2_ = sys::res::LegacySpriteAnimationList::load(
            root, root / "sprite_sheet_anim/player_02_animlist.xml");
        level3_ = sys::res::LegacySpriteAnimationList::load(
            root, root / "sprite_sheet_anim/player_03_animlist.xml");
        // No standalone heart artwork survived in the IPA. Draw a small
        // equivalent marker until its original particle resource is identified.
        heart_ = std::make_shared<Image>(24, 24, Color{0, 0, 0, 0});
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 24; ++x) {
                float a = (x - 11.5f) / 10.f, b = (11.f - y) / 10.f;
                float q = a * a + b * b - 1;
                if (q * q * q - a * a * b * b * b <= 0)
                    heart_->at(x, y) = {240, 40, 77, 255};
            }
        liveFollowers_ = false;
        followers_.clear();
        land_.clear();
        occupied_.clear();
        worldPlants_.clear();
        std::set<std::pair<int, int>> initial;
        for (int x = 0; x < 5; ++x)
            for (int y = 0; y < 5; ++y)
                initial.emplace(x, y);
        updateWorld(initial, {});
        terrain_ = Image();
        resize(640, 960);
        time_ = 0;
    }
    void WorldPreview::updateWorld(const std::set<std::pair<int, int>>& land,
                                   const std::vector<PersistentData::PlantState>& plants,
                                   const std::set<std::pair<int, int>>& paths) {
        if (land.empty())
            return;
        std::set<std::pair<int, int>> occupied;
        for (const auto& p : plants)
            for (int dx = 0; dx < p.footprint; ++dx)
                for (int dy = 0; dy < p.footprint; ++dy)
                    occupied.emplace(p.x + dx, p.y + dy);
        bool changed = land != land_ || occupied != occupied_ || paths != paths_;
        worldPlants_ = plants;
        if (!changed)
            return;
        terrainDirty_ = true;
        if (land != land_ || paths != paths_)
            islandDirty_ = true;
        land_ = land;
        paths_ = paths;
        occupied_ = std::move(occupied);
        int minX = 0, maxX = 0, maxY = 0;
        for (auto [x, y] : land_) {
            minX = std::min(minX, x - y);
            maxX = std::max(maxX, x - y);
            maxY = std::max(maxY, x + y);
        }
        baseLandScale_ = std::min(1.22f, 390.f / ((maxX - minX) * 32.f + 64.f));
        baseLandX_ = 160 - (minX + maxX) * 16 * baseLandScale_ - 32 * baseLandScale_;
        baseLandY_ = 330 - (maxY * 16 + 32) * baseLandScale_ * .5f;
        Pathfinder2D::PathWorld path(32, 32);
        path.setArea(static_cast<Pathfinder2D::TILE_TYPE>(3), 0, 0, 32, 32);
        std::vector<std::pair<int, int>> walkable;
        for (auto xy : land_)
            if (!occupied_.count(xy)) {
                path.setArea(static_cast<Pathfinder2D::TILE_TYPE>(1), xy.first, xy.second, 1, 1);
                walkable.push_back(xy);
            }
        walkingPath_.clear();
        if (walkable.size() >= 2) {
            auto first = walkable.front();
            for (auto it = walkable.rbegin(); it != walkable.rend(); ++it) {
                if (*it == first)
                    continue;
                std::list<Pathfinder2D::Pos> route;
                if (path.getPath(first.first, first.second, it->first, it->second, route, false)) {
                    walkingPath_.push_back({float(first.first), float(first.second)});
                    walkingPath_.insert(walkingPath_.end(), route.begin(), route.end());
                    break;
                }
            }
        }
    }
    void WorldPreview::resize(int surfaceWidth, int surfaceHeight) {
        if (surfaceWidth <= 0 || surfaceHeight <= 0)
            return;
        // Match device ratio while capping CPU texture size. Retain the
        // original 320x480 minimum design region on normal phone/tablet ratios.
        const double scale = std::max(std::min(surfaceWidth / 640.0, surfaceHeight / 960.0),
                                      std::max(surfaceWidth, surfaceHeight) / 1920.0);
        const int width = std::clamp(int(std::lround(surfaceWidth / scale)), 1, 1920);
        const int height = std::clamp(int(std::lround(surfaceHeight / scale)), 1, 1920);
        if (!terrainDirty_ && terrain_.width == width && terrain_.height == height)
            return;
        viewScale_ = std::min(width / 320.f, height / 480.f);
        viewX_ = (width - 320 * viewScale_) * .5f;
        viewY_ = (height - 480 * viewScale_) * .5f;
        const bool resized = backdrop_.width != width || backdrop_.height != height;
        if (resized) {
            backdrop_ = Image(width, height, {143, 197, 220, 255});
            if (clouds_ && clouds_->width && clouds_->height) {
                for (int y = 0; y < height; ++y)
                    for (int x = 0; x < width; ++x)
                        backdrop_.pixels[size_t(y) * width + x] =
                            clouds_->pixels[size_t(y % clouds_->height) * clouds_->width +
                                            x % clouds_->width];
            }
            hudDirty_ = true;
        }
        terrain_ = backdrop_;
        const float z = camera_.zoom() / .75f;
        const auto center = camera_.position();
        landScale_ = baseLandScale_ * z;
        landX_ = 160 + (baseLandX_ - center.x) * z;
        landY_ = 240 + (baseLandY_ - center.y) * z;
        // Rasterize static world geometry into a camera-independent layer.
        // Camera changes only resample this layer; no repeated filtered atlas
        // rendering, tree rasterization, or path generation during a pan.
        constexpr float originX = -160.f, originY = -120.f;
        const float density = std::min(2.5f, viewScale_ * 1.3333333f);
        if (islandDirty_ || std::abs(density - islandDensity_) > .001f) {
            islandDensity_ = density;
            islandLayer_ = Image(int(std::ceil(640 * density)), int(std::ceil(720 * density)),
                                 Color{0, 0, 0, 0});
            auto submitTile = [&](int col, int row, const std::string& sprite, float priority) {
                float x = baseLandX_ + (col - row) * 32 * baseLandScale_;
                float y = baseLandY_ + (col + row) * 16 * baseLandScale_;
                ground_.submit(graphics_, sprite, (x - originX) * density, (y - originY) * density,
                               .5f * density * baseLandScale_, priority);
            };
            // Draw the boundary on a dual grid: the four sample points
            // correspond to the top, right, bottom and left corners of
            // each atlas diamond. Partial cells must not replace entire grass tiles.
            std::set<std::pair<int, int>> cells;
            for (auto [x, y] : land_)
                for (int dx = -1; dx <= 0; ++dx)
                    for (int dy = -1; dy <= 0; ++dy)
                        cells.emplace(x + dx, y + dy);
            auto drawCell = [&](int col, int row, const std::string& name) {
                float x = baseLandX_ + (col - row) * 32 * baseLandScale_;
                float y = baseLandY_ + ((col + row) * 16 + 16) * baseLandScale_;
                ground_.submit(graphics_, name, (x - originX) * density, (y - originY) * density,
                               .5f * density * baseLandScale_, float(col + row));
            };
            // Bit order: north=1,east=2,south=4,west=8.
            static const char* masks[16] = {nullptr,
                                            "cliff_southcorner",
                                            "cliff_westcorner",
                                            "cliff_southwest",
                                            "cliff_northcorner",
                                            nullptr,
                                            "cliff_northwest",
                                            "cliff_westbend",
                                            "cliff_eastcorner",
                                            "cliff_southeast",
                                            nullptr,
                                            "cliff_southbend",
                                            "cliff_northeast",
                                            "cliff_eastbend",
                                            "cliff_northbend",
                                            nullptr};
            for (auto [col, row] : cells) {
                int mask = (land_.count({col, row}) ? 1 : 0) |
                           (land_.count({col + 1, row}) ? 2 : 0) |
                           (land_.count({col + 1, row + 1}) ? 4 : 0) |
                           (land_.count({col, row + 1}) ? 8 : 0);
                if (mask == 15) {
                    drawCell(col, row,
                             "grass_tile_0" + std::to_string(1 + (unsigned(row) * 2654435761u ^
                                                                  unsigned(col) * 2246822519u) %
                                                                     8));
                } else if (mask == 5) {
                    drawCell(col, row, "cliff_southcorner");
                    drawCell(col, row, "cliff_northcorner");
                } else if (mask == 10) {
                    drawCell(col, row, "cliff_westcorner");
                    drawCell(col, row, "cliff_eastcorner");
                } else if (masks[mask])
                    drawCell(col, row, masks[mask]);
            }
            graphics_.RenderScreen(islandLayer_);
            for (auto [col, row] : land_)
                if ((col == 0 && row == 0) || paths_.count({col, row}))
                    submitTile(col, row,
                               col == 0 && row == 0
                                   ? "roots"
                                   : ((col + row) % 2 ? "rock_path_01" : "rock_path_02"),
                               40);
            graphics_.RenderScreen(islandLayer_);
            if (const auto* cell = tree_.sheet.findSpriteByName("wtree")) {
                float scale = .28f;
                float x = baseLandX_ + 32 * baseLandScale_, y = baseLandY_ + 24 * baseLandScale_;
                tree_.submit(graphics_, "wtree",
                             (x - (cell->ox + cell->w * .5f) * scale - originX) * density,
                             (y - (cell->oy + cell->h) * scale - originY) * density,
                             scale * density, 1.9f);
                graphics_.RenderScreen(islandLayer_);
            }
            islandDirty_ = false;
            ++islandRevision_;
        }
        // Compute source columns once, then use a tight nearest-texel
        // source-over loop. The layer is oversampled to preserve detail.
        // The camera's cloud background remains screen-fixed.
        std::vector<int> columns(width);
        const float step = islandDensity_ / (viewScale_ * z);
        const float sx0 =
            (center.x - originX - 160.f / z - viewX_ / (viewScale_ * z)) * islandDensity_;
        const float sy0 =
            (center.y - originY - 240.f / z - viewY_ / (viewScale_ * z)) * islandDensity_;
        for (int x = 0; x < width; ++x)
            columns[x] = int(std::floor(sx0 + (x + .5f) * step));
        for (int y = 0; y < height; ++y) {
            const int sy = int(std::floor(sy0 + (y + .5f) * step));
            if (sy < 0 || sy >= islandLayer_.height)
                continue;
            auto* dst = terrain_.pixels.data() + size_t(y) * width;
            const auto* src = islandLayer_.pixels.data() + size_t(sy) * islandLayer_.width;
            for (int x = 0; x < width; ++x) {
                int sx = columns[x];
                if (sx < 0 || sx >= islandLayer_.width)
                    continue;
                const auto p = src[sx];
                if (!p.a)
                    continue;
                if (p.a == 255) {
                    dst[x] = p;
                    continue;
                }
                const unsigned a = p.a, b = 255 - a;
                dst[x] = {static_cast<unsigned char>((p.r * a + dst[x].r * b + 127) / 255),
                          static_cast<unsigned char>((p.g * a + dst[x].g * b + 127) / 255),
                          static_cast<unsigned char>((p.b * a + dst[x].b * b + 127) / 255), 255};
            }
        }
        terrainDirty_ = false;
        modalDirty_ = true;
        frame_ = terrain_;
        if (resized && menu_)
            menu_->touchCancel();
    }
    void WorldPreview::updateFollowers(std::vector<objects::PersonObject::Visual> followers) {
        followers_ = std::move(followers);
        liveFollowers_ = true;
    }
    void WorldPreview::updateHUD(int population, int rubies, const std::vector<int>& questionIDs,
                                 const std::vector<int>& resultIDs, int capacity) {
        if (population_ != population || rubies_ != rubies || capacity_ != capacity ||
            questionIDs_.empty() != questionIDs.empty())
            hudDirty_ = true;
        population_ = population;
        capacity_ = capacity;
        rubies_ = rubies;
        questionIDs_ = questionIDs;
        resultIDs_ = resultIDs;
        if (questionIDs_.size() > 12)
            questionIDs_.resize(12);
        if (resultIDs_.size() > 12)
            resultIDs_.resize(12);
        for (auto it = questionAge_.begin(); it != questionAge_.end();) {
            if (std::find(questionIDs_.begin(), questionIDs_.end(), it->first) ==
                questionIDs_.end())
                it = questionAge_.erase(it);
            else
                ++it;
        }
        for (int id : questionIDs_)
            questionAge_.emplace(id, 0);
    }
    void WorldPreview::focusWorldPoint(float x, float y) {
        const auto center = camera_.position();
        float z = camera_.zoom() / .75f;
        if (z > 0)
            camera_.centerCam({center.x + (x - 160) / z, center.y + (y - 240) / z});
    }
    void WorldPreview::resolveAnimation(int id, bool correct) {
        auto it = std::find(resultIDs_.begin(), resultIDs_.end(), id);
        if (it == resultIDs_.end())
            return;
        auto index = size_t(it - resultIDs_.begin());
        if (index >= resultLocations_.size())
            return;
        auto [x, y] = resultLocations_[index];
        auto center = camera_.position();
        float z = camera_.zoom() / .75f;
        resolutionPosition_ = {center.x + (x - 160) / z,
                               center.y + (y + 25 * landScale_ - 240) / z};
        resolutionCorrect_ = correct;
        auto delay = animations_.animations.find("DELAY");
        resolutionDelay_ = delay == animations_.animations.end() ? 0.f : delay->second.duration();
        resolutionTime_ = 0;
    }
    bool WorldPreview::firstQuestionVisible() const {
        const auto duration = animations_.animations.at("SPROUT").duration();
        for (size_t i = 0; i < questionIDs_.size() && i < questionLocations_.size(); ++i) {
            auto age = questionAge_.find(questionIDs_[i]);
            if (age != questionAge_.end() && age->second >= duration &&
                questionLocations_[i].first > -9999)
                return true;
        }
        return false;
    }
    bool WorldPreview::placementValid() const {
        if (placementType_ < 0)
            return false;
        for (int dx = 0; dx < 2; ++dx)
            for (int dy = 0; dy < 2; ++dy) {
                std::pair<int, int> cell{placementCell_.first + dx, placementCell_.second + dy};
                if (cell == std::pair<int, int>{0, 0} || !land_.count(cell) ||
                    occupied_.count(cell) || paths_.count(cell))
                    return false;
            }
        return true;
    }
    void WorldPreview::setEditor(int mode) {
        editorMode_ = std::clamp(mode, -1, 3);
        if (editorMode_ >= 0) {
            placementType_ = -1;
            dismissPanel();
        }
        worldTouch_ = false;
        dragging_ = false;
        hudPressed_ = -1;
    }
    void WorldPreview::setPlacement(int type) {
        placementType_ = type >= 0 && type < 12 ? type : -1;
        placementCell_ = {2, 2};
        if (placementType_ >= 0 && !placementValid())
            for (auto p : land_) {
                placementCell_ = p;
                if (placementValid())
                    break;
            }
        modalDirty_ = true;
    }
    void WorldPreview::setMainMenuScale(float scale) {
        if (!mainMenuActive() || !std::isfinite(scale))
            return;
        scale = std::clamp(scale, 0.f, 1.25f);
        if (scale != mainMenuScale_) {
            mainMenuScale_ = scale;
            modalDirty_ = true;
        }
    }
    void WorldPreview::dismissPanel() {
        menu_.reset();
        menuImage_.reset();
        menuQuestion_ = -1;
        menuAnswer_ = -1;
        modalDirty_ = true;
        menuImageDirty_ = false;
        panelArt_.clear();
        mainMenuScale_ = 1;
        lifelineState_ = 0;
        chartBars_.clear();
    }
    void WorldPreview::zoom(float factor) {
        if (menu_)
            return;
        auto before = camera_.zoom();
        camera_.zoomCamDeltaPerc(factor);
        if (before != camera_.zoom())
            terrainDirty_ = true;
        worldTouch_ = false;
        dragging_ = true;
    }
    void WorldPreview::tick(float seconds) {
        if (std::isfinite(seconds) && seconds > 0)
            time_ = std::fmod(time_ + seconds, 16.f);
        if (std::isfinite(seconds) && seconds > 0) {
            plantAnimationTime_ += seconds;
            const auto before = camera_.position();
            camera_.tick(seconds);
            const auto after = camera_.position();
            if (before.x != after.x || before.y != after.y)
                terrainDirty_ = true;
            for (auto& entry : questionAge_)
                entry.second = std::min(60.f, entry.second + seconds);
            if (resolutionTime_ >= 0)
                resolutionTime_ += seconds;
        }
    }
    const Image& WorldPreview::frame(const Question* question, int answer, int followerSprites) {
        frameChanged_ = true;
        if (question && menuImage_ && menuQuestion_ == question->id && menuAnswer_ == answer &&
            !modalDirty_ && !menuImageDirty_) {
            frameChanged_ = false;
            return frame_;
        }
        ++frameRevision_;
        frame_ = terrain_;
        for (const auto& p : worldPlants_) {
            float x = landX_ + (p.x - p.y) * 32 * landScale_ + 32 * landScale_;
            float y = landY_ + (p.x + p.y + p.footprint) * 16 * landScale_;
            float scale = .38f * landScale_;
            submitPlant(p.type, x, y, scale, 2.f + (p.x + p.y + p.footprint - 1) * .1f,
                        plantAnimationTime_ + p.x * .17f + p.y * .31f);
            if (p.rubyVisible)
                buttons_.submit(graphics_, "rubies", viewX_ + (x - 8 * landScale_) * viewScale_,
                                viewY_ + (y - 45 * landScale_) * viewScale_,
                                .6f * landScale_ * viewScale_, 20, false, false,
                                std::max<unsigned char>(90, p.alpha));
        }
        if (placementType_ >= 0) {
            auto [col, row] = placementCell_;
            float x = landX_ + ((col - row) * 32 + 32) * landScale_;
            float y = landY_ + ((col + row) * 16 + 16) * landScale_;
            auto grid = placementValid() ? gridBlack_ : gridRed_;
            if (grid)
                for (int dx = 0; dx < 2; ++dx)
                    for (int dy = 0; dy < 2; ++dy) {
                        GfxSprite cursor;
                        cursor.init(grid);
                        cursor.SetPos(viewX_ + (x + (dx - dy - 1) * 32 * landScale_) * viewScale_,
                                      viewY_ + (y + (dx + dy - 1) * 16 * landScale_) * viewScale_);
                        cursor.SetScale(landScale_ * viewScale_, landScale_ * viewScale_);
                        cursor.SetPriority(1.99f);
                        graphics_.submit(cursor);
                    }
            y += 16 * landScale_;
            submitPlant(placementType_, x, y, .38f * landScale_, 2.f + (col + row + 1) * .1f,
                        plantAnimationTime_, 180);
        }
        if (editorMode_ >= 0 && gridBlack_) {
            std::set<std::pair<int, int>> cells = land_;
            for (auto [x, y] : land_)
                for (auto [dx, dy] :
                     std::array<std::pair<int, int>, 4>{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}})
                    if (x + dx >= 0 && y + dy >= 0 && x + dx < 32 && y + dy < 32)
                        cells.emplace(x + dx, y + dy);
            for (auto [x, y] : cells) {
                float px = landX_ + (x - y) * 32 * landScale_,
                      py = landY_ + (x + y) * 16 * landScale_;
                GfxSprite cursor;
                cursor.init((occupied_.count({x, y}) || (x == 0 && y == 0)) ? gridRed_
                                                                            : gridBlack_);
                cursor.SetPos(viewX_ + px * viewScale_, viewY_ + py * viewScale_);
                cursor.SetScale(landScale_ * viewScale_, landScale_ * viewScale_);
                cursor.SetPriority(1.99f);
                graphics_.submit(cursor);
            }
        }
        // Stagger followers on a path through the temporary world grid.
        for (int i = 0; !liveFollowers_ && i < std::clamp(followerSprites, 0, 24); ++i) {
            if (walkingPath_.size() < 2)
                break;
            float walk = std::fmod(time_ + i * 1.17f, 16.f);
            bool forward = walk < 8;
            float travel = (forward ? walk / 8.f : (16.f - walk) / 8.f) * (walkingPath_.size() - 1);
            size_t segment = std::min(size_t(travel), walkingPath_.size() - 2);
            float part = travel - segment;
            auto start = walkingPath_[segment], end = walkingPath_[segment + 1];
            float dx = end.x - start.x, dy = end.y - start.y;
            float px = start.x + dx * part, py = start.y + dy * part;
            if (!forward) {
                dx = -dx;
                dy = -dy;
            }
            const char* animation = dx > 0   ? "WALK_DOWNRIGHT"
                                    : dx < 0 ? "WALK_UPLEFT"
                                    : dy > 0 ? "WALK_DOWNLEFT"
                                             : "WALK_UPRIGHT";
            const auto* sprite = animations_.animations.at(animation).at(walk);
            if (sprite) {
                float x = landX_ + ((px - py) * 32 + 16 + sprite->xOffset * .5f) * landScale_;
                float y = landY_ + ((px + py) * 16 + sprite->yOffset * .5f) * landScale_;
                people_.submit(graphics_, sprite->sprite, viewX_ + x * viewScale_,
                               viewY_ + y * viewScale_, .5f * viewScale_ * landScale_,
                               2.f + (px + py) * .1f, sprite->hFlip, sprite->vFlip);
            }
        }
        // Questioners are separate from the settled population, as in questioner.lua.
        // Each stands on an unoccupied tile and waves with a visible question mark.
        questionLocations_.clear();
        resultLocations_.clear();
        size_t slot = 0;
        if (!liveFollowers_)
            for (auto [col, row] : land_) {
                if (slot >= resultIDs_.size() + questionIDs_.size())
                    break;
                if (occupied_.count({col, row}) || (col == 0 && row == 0))
                    continue;
                // Prefer showing resolved followers before unanswered ones.
                const bool ready = slot < resultIDs_.size();
                const int qid = ready ? resultIDs_[slot] : questionIDs_[slot - resultIDs_.size()];
                float x = landX_ + ((col - row) * 32 + 32) * landScale_;
                float y = landY_ + ((col + row) * 16 + 16) * landScale_;
                const auto& sprout = animations_.animations.at("SPROUT");
                const float age = ready ? 100.f : questionAge_[qid];
                const bool sprouting = age < sprout.duration();
                const auto& anim = animations_.animations.at(ready       ? "SIT"
                                                             : sprouting ? "SPROUT"
                                                                         : "WAVE");
                const auto* sprite =
                    anim.at(sprouting ? age : std::fmod(time_, std::max(.01f, anim.duration())),
                            !sprouting);
                if (sprite) {
                    const auto* cell = people_.sheet.findSpriteByName(sprite->sprite);
                    if (cell)
                        people_.submit(graphics_, sprite->sprite,
                                       viewX_ + (x - cell->ow * .25f * landScale_) * viewScale_,
                                       viewY_ + (y - cell->oh * .5f * landScale_) * viewScale_,
                                       .5f * landScale_ * viewScale_, 3.f + (col + row) * .1f,
                                       sprite->hFlip, sprite->vFlip);
                }
                if (!sprouting)
                    people_.submit(graphics_, ready ? "exclamationmark" : "questionmark",
                                   viewX_ + (x - 8 * landScale_) * viewScale_,
                                   viewY_ + (y - 65 * landScale_) * viewScale_,
                                   .5f * landScale_ * viewScale_, 30);
                (ready ? resultLocations_ : questionLocations_)
                    .emplace_back(x, y - 25 * landScale_);
                ++slot;
            }
        storyHits_.clear();
        if (liveFollowers_) {
            // Render actual simulation positions and category colors. Question
            // marker hit arrays use the same ID ordering as the HUD.
            questionLocations_.assign(questionIDs_.size(), {-10000, -10000});
            resultLocations_.assign(resultIDs_.size(), {-10000, -10000});
            for (const auto& p : followers_) {
                bool question = p.state == 1, ready = p.state == 4;
                const auto& list = p.denomination >= 100  ? level3_
                                   : p.denomination >= 10 ? level2_
                                                          : animations_;
                const char* name = "STAND";
                if (p.luaQuestionPose >= 1 && p.luaQuestionPose <= 4 && !p.storyPose) {
                    static constexpr const char* poses[] = {"SPROUT", "WAVE", "STAND", "SIT"};
                    name = poses[p.luaQuestionPose - 1];
                } else if (ready)
                    name = "SIT";
                else if (!question && p.newbornAge >= 0 &&
                         p.newbornAge < list.animations.at("SPROUT").duration())
                    name = "SPROUT";
                else if (question)
                    name = questionAge_[p.question] < list.animations.at("SPROUT").duration()
                               ? "SPROUT"
                               : "WAVE";
                else if (p.storyPose)
                    name = "STAND";
                else if (p.dx > .001f)
                    name = "WALK_DOWNRIGHT";
                else if (p.dx < -.001f)
                    name = "WALK_UPLEFT";
                else if (p.dy > .001f)
                    name = "WALK_DOWNLEFT";
                else if (p.dy < -.001f)
                    name = "WALK_UPRIGHT";
                const auto& anim = list.animations.at(name);
                bool sprout = std::string(name) == "SPROUT";
                float t = sprout ? (question ? (p.luaQuestionPose ? p.animationAge
                                                                  : questionAge_[p.question])
                                             : p.newbornAge)
                                 : std::fmod(p.animationAge >= 0 ? p.animationAge : time_,
                                             std::max(.01f, anim.duration()));
                auto* sprite = anim.at(t, !sprout);
                if (!sprite)
                    continue;
                auto* cell = people_.sheet.findSpriteByName(sprite->sprite);
                if (!cell)
                    continue;
                float x = landX_ + ((p.x - p.y) * 32 + 32) * landScale_;
                float y = landY_ + ((p.x + p.y) * 16 + 16) * landScale_;
                float scale = .31f * landScale_ * (p.denomination >= 10 ? 1.4f : 1.f);
                float priority = 2.f + (p.x + p.y) * .1f;
                people_.submit(
                    graphics_, sprite->sprite,
                    viewX_ + (x - (cell->ox + cell->w * .5f) * scale + sprite->xOffset * scale) *
                                 viewScale_,
                    viewY_ +
                        (y - (cell->oy + cell->h) * scale + sprite->yOffset * scale) * viewScale_,
                    scale * viewScale_, priority, sprite->hFlip, sprite->vFlip, 255, p.color);
                float top = y - cell->h * scale - 9 * landScale_;
                if (!question && !ready && !sprout) {
                    storyHits_.push_back({p, x, y, std::max(7.f, cell->w * scale * .5f),
                                          std::max(15.f, cell->h * scale)});
                }
                if ((question || ready) && !sprout) {
                    people_.submit(graphics_, ready ? "exclamationmark" : "questionmark",
                                   viewX_ + (x - 5 * landScale_) * viewScale_,
                                   viewY_ + (top - 14 * landScale_) * viewScale_,
                                   .32f * landScale_ * viewScale_, 30);
                }
                if (question || ready) {
                    auto& ids = ready ? resultIDs_ : questionIDs_;
                    auto& locations = ready ? resultLocations_ : questionLocations_;
                    auto it = std::find(ids.begin(), ids.end(), p.question);
                    if (it != ids.end() && !sprout)
                        locations[size_t(it - ids.begin())] = {x, (y + top) * .5f};
                } else if (p.coupled && heart_) {
                    GfxSprite icon;
                    icon.init(heart_);
                    icon.SetPos(viewX_ + (x - 6 * landScale_) * viewScale_,
                                viewY_ + (top - 5 * landScale_) * viewScale_);
                    icon.SetScale(.5f * viewScale_ * landScale_, .5f * viewScale_ * landScale_);
                    icon.SetPriority(30);
                    graphics_.submit(icon);
                }
            }
        }
        if (resolutionTime_ >= 0) {
            const bool delaying = resolutionTime_ < resolutionDelay_;
            const auto& anim = animations_.animations.at(delaying             ? "DELAY"
                                                         : resolutionCorrect_ ? "BURST"
                                                                              : "EXPLODE");
            const float elapsed = delaying ? resolutionTime_ : resolutionTime_ - resolutionDelay_;
            if (elapsed >= anim.duration())
                resolutionTime_ = -1;
            else if (auto* sprite = anim.at(elapsed, false)) {
                auto center = camera_.position();
                float z = camera_.zoom() / .75f;
                float x = 160 + (resolutionPosition_.x - center.x) * z,
                      y = 240 + (resolutionPosition_.y - center.y) * z;
                auto* cell = people_.sheet.findSpriteByName(sprite->sprite);
                if (cell)
                    people_.submit(graphics_, sprite->sprite,
                                   viewX_ + (x - cell->ow * .25f * landScale_) * viewScale_,
                                   viewY_ + (y - cell->oh * .5f * landScale_) * viewScale_,
                                   .5f * landScale_ * viewScale_, 32, sprite->hFlip, sprite->vFlip);
            }
        }
        graphics_.RenderScreen(frame_);
        // Original HUD uses smallgreen followbox and star counts, Store at
        // bottom left and Menu at bottom center. Render at device canvas scale.
        if (!question && (hudDirty_ || !hudImage_)) {
            const int hw = frame_.width, hh = frame_.height;
            const float u = viewScale_ * .5f;
            std::ostringstream xml;
            xml << "<menu name='hud'>";
            auto box = [&](const char* name, float x, float y, float width, float height,
                           const char* file) {
                xml << "<boxComponent name='" << name << "_box' boxName='" << file
                    << "' absoluteX='" << x << "' absoluteY='" << y << "' width='" << width
                    << "' height='" << height << "' priority='20'/>" << "<textComponent name='"
                    << name << "' font='iOracle_font' size='" << u * .9f
                    << "' alignment='1' verticalCenter='1' autoScale='1' absoluteX='" << x + 8 * u
                    << "' absoluteY='" << y + 4 * u << "' width='" << width - 16 * u << "' height='"
                    << height - 8 * u << "' priority='0'/>";
            };
            // The reference screenshot has compact icon counters, purple
            // bottom corner buttons, and a separate central round control.
            box("followers", 24 * u, 10 * u, 166 * u, 46 * u, "boxes/textbox_smallgreen.xml");
            xml << "<spriteSheetComponent name='followerIcon' "
                   "sheetName='sprite_sheets/buttons.xml' spriteName='followers' absoluteX='"
                << 28 * u << "' absoluteY='" << 14 * u << "' width='" << 36 * u << "' height='"
                << 38 * u << "' priority='0'/>";
            // The ruby count is unboxed, with the original ruby glyph.
            xml << "<spriteSheetComponent name='rubyIcon' sheetName='sprite_sheets/buttons.xml' "
                   "spriteName='rubies' absoluteX='"
                << hw - 136 * u << "' absoluteY='" << 14 * u << "' width='" << 32 * u
                << "' height='" << 32 * u << "' priority='0'/>"
                << "<textComponent name='rubies' font='iOracle_font' size='" << u * .85f
                << "' alignment='1' verticalCenter='1' autoScale='1' absoluteX='" << hw - 105 * u
                << "' absoluteY='" << 7 * u << "' width='" << 90 * u << "' height='" << 48 * u
                << "' priority='0'/>";
            box("store", 24 * u, hh - 108 * u, 114 * u, 82 * u, "boxes/textbox_purple_oneline.xml");
            box("options", hw - 138 * u, hh - 108 * u, 114 * u, 82 * u,
                "boxes/textbox_purple_oneline.xml");
            xml << "<spriteSheetComponent name='centerButton' "
                   "sheetName='sprite_sheets/buttons.xml' spriteName='menubutton_idle' absoluteX='"
                << hw * .5f - 44 * u << "' absoluteY='" << hh - 76 * u << "' width='" << 88 * u
                << "' height='" << 88 * u << "' priority='0'/>";
            xml << "</menu>";
            // Keep the same asset cache and solved layout for counter changes.
            if (!hud_ || !hudImage_ || hudImage_->width != hw || hudImage_->height != hh) {
                hud_ = std::make_unique<sys::menu_redux::MenuRuntime>(root_);
                hud_->resize(hw, hh);
                hud_->load(sys::res::parseXML(xml.str()));
                hud_->initialize();
                hudImage_ = std::make_shared<Image>(hw, hh, Color{0, 0, 0, 0});
            }
            auto& runtime = hud_;
            runtime->node(runtime->find(1, "followers"))
                .set("text",
                     "    " + std::to_string(population_) + "/" + std::to_string(capacity_));
            runtime->node(runtime->find(1, "rubies")).set("text", std::to_string(rubies_));
            runtime->node(runtime->find(1, "store")).set("text", std::string("Store"));

            runtime->node(runtime->find(1, "options")).set("text", std::string("Menu"));
            std::fill(hudImage_->pixels.begin(), hudImage_->pixels.end(), Color{0, 0, 0, 0});
            runtime->submit(graphics_);
            graphics_.RenderScreen(*hudImage_);
            if (!runtime->diagnostics.empty())
                throw std::runtime_error(runtime->diagnostics.front());
            hudDirty_ = false;
        }
        if (!question) {
            // Composite only the four HUD rectangles, not a full-screen transparent sprite.
            const int hw = frame_.width, hh = frame_.height;
            const float u = viewScale_ * .5f;
            auto overlay = [&](int x, int y, int width, int height) {
                x = std::max(0, x);
                y = std::max(0, y);
                width = std::min(width, hw - x);
                height = std::min(height, hh - y);
                if (width <= 0 || height <= 0)
                    return;
                GfxSprite sprite;
                sprite.image = hudImage_;
                sprite.cell.x = x;
                sprite.cell.y = y;
                sprite.cell.w = sprite.cell.ow = width;
                sprite.cell.h = sprite.cell.oh = height;
                sprite.SetPos(float(x), float(y));
                graphics_.submit(sprite);
            };
            overlay(0, 0, int(200 * u) + 2, int(65 * u) + 2);
            overlay(hw - int(150 * u) - 2, 0, int(150 * u) + 2, int(65 * u) + 2);
            if (editorMode_ >= 0) {
                // Android supplies the editor toolbar.
            } else if (placementType_ < 0) {
                overlay(0, hh - int(115 * u) - 2, int(150 * u) + 2, int(115 * u) + 2);
                overlay(hw - int(150 * u) - 2, hh - int(115 * u) - 2, int(150 * u) + 2,
                        int(115 * u) + 2);
                overlay(int(hw * .5f - 48 * u) - 2, hh - int(85 * u) - 2, int(96 * u) + 4,
                        int(85 * u) + 2);
            } else {
                // Original placeObjects.xml uses confirm at bottom-left
                // and cancel at bottom-right; invalid placements dim confirm.
                buttons_.submit(graphics_, "confirm", 10 * u, hh - 110 * u, 2 * u, 100, false,
                                false, placementValid() ? 255 : 64);
                buttons_.submit(graphics_, "cancel", hw - 110 * u, hh - 110 * u, 2 * u, 100);
            }
            graphics_.RenderScreen(frame_);
        }
        if (!question) {
            dismissPanel();
            return frame_;
        }
        if (!menuImage_ || menuQuestion_ != question->id || menuAnswer_ != answer) {
            // Adapt the recovered question.xml / template_question_archive
            // layout to the existing portable runtime. Full Lua is not yet bound.
            const bool storePanel = answer < 0 && question->id < 0 && panelArt_ == "store";
            const bool mainPanel = answer < 0 && question->id < 0 && mainMenuActive();
            if (question->answers.empty() || question->answers.size() > (storePanel  ? 10
                                                                         : mainPanel ? 5
                                                                                     : 4))
                throw std::runtime_error("Unsupported question answer count");
            const bool storyPanel = answer < 0 && question->id < 0 && panelArt_ == "story";
            const bool plantPanel =
                answer < 0 && question->id < 0 && panelArt_.rfind("plantstat:", 0) == 0;
            std::vector<std::string> detailLines;
            if (storyPanel || plantPanel) {
                std::istringstream lines(question->text);
                std::string line;
                while (std::getline(lines, line))
                    detailLines.push_back(line);
                if (detailLines.size() > 6)
                    detailLines.resize(6);
            }
            std::ostringstream xml;
            xml << "<menu name='" << (answer < 0 ? "question" : "wager") << "'>";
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
            if (mainPanel) {
                // Mainmenu.xml specifies a blue enclosing box, centered title,
                // five confirm-icon option buttons and a larger gap before Back.
                xml << "<boxComponent name='main_box' boxName='boxes/textbox_blue.xml' "
                       "absoluteX='44' absoluteY='105' width='552' height='650' priority='25'/>"
                       "<textComponent name='contents' font='iOracle_font' alignment='1' "
                       "size='1' verticalCenter='1' absoluteX='64' absoluteY='125' width='512' "
                       "height='52' priority='0'/>";
                for (size_t i = 0; i < question->answers.size(); ++i) {
                    const int y = 180 + int(i) * 110 + (i == 4 ? 10 : 0);
                    const auto name = "answer" + std::to_string(i);
                    panel(name, y, 100, "boxes/textbox_purple_oneline.xml", true);
                    xml << "<spriteSheetComponent name='" << name
                        << "_icon' sheetName='sprite_sheets/buttons.xml' "
                           "spriteName='confirm' absoluteX='76' absoluteY='"
                        << y + 20 << "' width='60' height='60' priority='-1'/>";
                }
            } else if (storePanel) {
                xml << "<boxComponent name='storeOuter' boxName='boxes/textbox_blue.xml' "
                       "absoluteX='60' absoluteY='112' width='520' height='698' priority='25'/>"
                    << "<boxComponent name='storeInner' boxName='boxes/textbox_grey.xml' "
                       "absoluteX='100' absoluteY='227' width='440' height='510' priority='24'/>"
                    << "<textComponent name='contents' font='title_berlin' alignment='1' "
                       "size='0.85' autoScale='1' verticalCenter='1' absoluteX='100' "
                       "absoluteY='138' width='440' height='84' priority='0'/>";
                int slot = 0;
                for (size_t i = 0; i < question->answers.size(); ++i) {
                    const auto& entry = question->answers[i];
                    const auto name = "answer" + std::to_string(i);
                    if (entry.id == 120) {
                        panel(name, 752, 56, "boxes/textbox_purple_oneline.xml", true);
                        continue;
                    }
                    if (entry.id < 200 || entry.id >= 212)
                        throw std::runtime_error("Invalid plant item");
                    int x = 129 + (slot % 3) * 130, y = 242 + (slot / 3) * 160;
                    int plant = entry.id - 199;
                    xml << "<spriteSheetComponent name='" << name
                        << "_plant' sheetName='sprite_sheets/button_plants.xml' "
                           "spriteName='button_plant"
                        << (plant < 10 ? "0" : "") << plant << "' absoluteX='" << x
                        << "' absoluteY='" << y << "' width='122' height='152' priority='10'/>"
                        << "<spriteSheetComponent name='" << name
                        << "_ruby' sheetName='sprite_sheets/buttons.xml' spriteName='rubies' "
                           "absoluteX='"
                        << x + 14 << "' absoluteY='" << y + 118
                        << "' width='23' height='25' priority='0'/>" << "<textComponent name='"
                        << name
                        << "' font='iOracle_font' alignment='1' size='0.75' autoScale='1' "
                           "verticalCenter='1' absoluteX='"
                        << x + 38 << "' absoluteY='" << y + 114
                        << "' width='80' height='33' priority='0'/>" << "<touchComponent name='"
                        << name << "_touch' absoluteX='" << x << "' absoluteY='" << y
                        << "' width='122' height='152' priority='-10'><event "
                           "name='onTouchDown'>press</event><event "
                           "name='onTouchRelease'>release</event><event "
                           "name='onTouchUp'>select</event></touchComponent>";
                    ++slot;
                }
                panel("back", 830, 100, "boxes/textbox_blue.xml", true);
            } else if (answer < 0 && question->id < 0 && panelArt_ == "chart") {
                panel("contents", 50, 175, "boxes/textbox_green.xml", false);
                for (size_t i = 0; i < chartBars_.size(); ++i) {
                    int y = 250 + int(i) * 128;
                    xml << "<boxComponent name='chart_bg" << i
                        << "' boxName='boxes/textbox_grey_oneline.xml' absoluteX='40' absoluteY='"
                        << y << "' width='560' height='110' priority='20'/>";
                    if (chartBars_[i].second > 0)
                        xml << "<boxComponent name='chart_fill" << i
                            << "' boxName='boxes/textbox_purple_oneline.xml' absoluteX='40' "
                               "absoluteY='"
                            << y << "' width='" << std::max(30, 560 * chartBars_[i].second / 1000)
                            << "' height='110' priority='19'/>";
                    xml << "<textComponent name='chart_label" << i
                        << "' font='iOracle_font' alignment='1' size='0.8' autoScale='1' "
                           "verticalCenter='1' absoluteX='70' absoluteY='"
                        << y + 10 << "' width='500' height='90' priority='0'/>";
                }
                panel("answer0", 780, 75, "boxes/textbox_purple_oneline.xml", true);
                panel("back", 865, 75, "boxes/textbox_blue.xml", true);
            } else if (storyPanel || plantPanel) {
                // Preserve the original story/couplestory and plantstat2 hierarchy:
                // separate fields, green box, plant art and a single Continue action.
                const int first = plantPanel ? 360 : 115, step = 65;
                const int end = first + int(detailLines.size()) * step + 20;
                xml << "<boxComponent name='detail_box' boxName='boxes/textbox_green.xml' "
                       "absoluteX='35' absoluteY='70' width='570' height='"
                    << end - 70 << "' priority='20'/>";
                if (plantPanel) {
                    int type = std::stoi(panelArt_.substr(10));
                    if (type < 0 || type >= 12)
                        throw std::runtime_error("Invalid plant artwork");
                    const auto sprite =
                        "plant" + std::string(type + 1 < 10 ? "0" : "") + std::to_string(type + 1);
                    if (const auto* cell = plants_.sheet.findSpriteByName(sprite)) {
                        float scale =
                            std::min(250.f / std::max(1, cell->ow), 240.f / std::max(1, cell->oh));
                        int w = int(cell->ow * scale), h = int(cell->oh * scale);
                        xml << "<spriteSheetComponent name='plant_image' "
                               "sheetName='sprite_sheets/plants_0_13.xml' "
                               "spriteName='"
                            << sprite << "' absoluteX='" << (640 - w) / 2
                            << "' absoluteY='100' width='" << w << "' height='" << h
                            << "' priority='0'/>";
                    }
                } else {
                    xml << "<spriteComponent name='speechhook' "
                           "spriteName='gfx/box/textbox_green/speechhook' "
                           "absoluteX='338' absoluteY='"
                        << end - 24 << "' width='64' height='77' priority='10'/>";
                }
                for (size_t i = 0; i < detailLines.size(); ++i)
                    xml << "<textComponent name='detail" << i << "' font='iOracle_font' alignment='"
                        << (plantPanel ? 1 : 0)
                        << "' size='0.85' autoScale='1' verticalCenter='1' absoluteX='70' "
                           "absoluteY='"
                        << first + int(i) * step << "' width='500' height='58' priority='0'/>";
                const int y = plantPanel ? 810 : 740;
                panel("answer0", y, 110, "boxes/textbox_purple_oneline.xml", true);
                xml << "<spriteSheetComponent name='continue_icon' "
                       "sheetName='sprite_sheets/buttons.xml' "
                       "spriteName='confirm' absoluteX='80' absoluteY='"
                    << y + 22 << "' width='66' height='66' priority='-1'/>";
            } else if (answer < 0 && question->id < 0 && !panelArt_.empty()) {
                const bool title = panelArt_ == "gfx/menus/title";
                panel("contents", 60, 170, "boxes/textbox_green.xml", false);
                const int height = title ? 207 : 530, width = title ? 560 : 501;
                xml << "<spriteComponent name='tutorialArt' spriteName='" << panelArt_
                    << "' absoluteX='" << (640 - width) / 2 << "' absoluteY='"
                    << (title ? 265 : 230) << "' width='" << width << "' height='" << height
                    << "' priority='0'/>";
                panel("answer0", title ? 620 : 765, title ? 116 : 60,
                      "boxes/textbox_purple_oneline.xml", true);
                panel("back", 840, 90, "boxes/textbox_blue.xml", true);
            } else if (answer < 0) {
                panel("contents", 70, 180, "boxes/textbox_green.xml", false);
                if (question->id >= 0)
                    xml << "<spriteComponent name='speechhook' "
                           "spriteName='gfx/box/textbox_green/speechhook' absoluteX='338' "
                           "absoluteY='226' "
                           "width='64' height='77' priority='10'/>";
                for (size_t i = 0; i < question->answers.size(); ++i)
                    panel("answer" + std::to_string(i), 308 + int(i) * 126, 116,
                          "boxes/textbox_purple_oneline.xml", true);
                if (question->id >= 0 && (question->type == 0 || lifelineState_ == 2)) {
                    auto small = [&](const char* name, int x, int width) {
                        xml << "<boxComponent name='" << name
                            << "_box' boxName='boxes/textbox_blue.xml' absoluteX='" << x
                            << "' absoluteY='830' width='" << width
                            << "' height='100' priority='20'/>" << "<textComponent name='" << name
                            << "' font='iOracle_font' alignment='1' size='0.7' autoScale='1' "
                               "verticalCenter='1' absoluteX='"
                            << x + 8 << "' absoluteY='840' width='" << width - 16
                            << "' height='80' priority='0'/>" << "<touchComponent name='" << name
                            << "_touch' absoluteX='" << x << "' absoluteY='830' width='" << width
                            << "' height='100' priority='-10'><event "
                               "name='onTouchUp'>select</event></touchComponent>";
                    };
                    small("masters", 20, 240);
                    small("back", 266, 108);
                    small("audience", 380, 240);
                } else
                    panel("back", 830, 100, "boxes/textbox_blue.xml", true);

            } else {
                // Original wager.xml/template_gamblebutton.xml assets and default level.
                gambleLevel_ = 1;
                panel("contents", 70, 180, "boxes/textbox_green.xml", false);
                panel("wageredAmount", 294, 110, "boxes/textbox_green.xml", false);
                for (int i = 1; i <= 5; ++i) {
                    const int x = 40 + (i - 1) * 112;
                    xml << "<spriteSheetComponent name='gamble_" << i
                        << "' sheetName='sprite_sheets/buttons.xml' spriteName='"
                        << (i == 1 ? "level1_stand_down" : "wager_empty") << "' absoluteX='" << x
                        << "' absoluteY='438' width='104' height='124' priority='0'/>"
                        << "<touchComponent name='gamble_" << i << "_touch' absoluteX='" << x
                        << "' absoluteY='428' width='104' height='144' priority='-10'>"
                        << "<event name='onTouchDown'>select</event><event "
                           "name='onTouchUp'>select</event></touchComponent>";
                }
                xml << "<spriteSheetComponent name='accept_button' "
                       "sheetName='sprite_sheets/buttons.xml' spriteName='button_idle' "
                       "absoluteX='250' absoluteY='650' width='140' height='140' priority='10'/>"
                    << "<spriteSheetComponent name='check' sheetName='sprite_sheets/buttons.xml' "
                       "spriteName='confirm' absoluteX='275' absoluteY='675' width='90' "
                       "height='90' priority='0'/>"
                    << "<touchComponent name='accept_touch' absoluteX='250' absoluteY='650' "
                       "width='140' height='140' priority='-10'><event "
                       "name='onTouchUp'>accept</event></touchComponent>";
                panel("back", 830, 100, "boxes/textbox_blue.xml", true);
            }
            xml << "</menu>";
            auto runtime = std::make_unique<sys::menu_redux::MenuRuntime>(root_);
            runtime->resize(640, 960);
            runtime->load(sys::res::parseXML(xml.str()));
            if (auto contents = runtime->find(1, "contents"))
                runtime->node(contents).set(
                    "text",
                    answer < 0 ? question->text : std::string("What would you like to wager?"));
            if (auto back = runtime->find(1, "back"))
                runtime->node(back).set(
                    "text", std::string(panelArt_.empty() || storePanel ? "Back" : "Skip"));
            for (size_t i = 0; i < detailLines.size(); ++i)
                runtime->node(runtime->find(1, "detail" + std::to_string(i)))
                    .set("text", detailLines[i]);
            if (panelArt_ == "chart")
                for (size_t i = 0; i < chartBars_.size(); ++i)
                    runtime->node(runtime->find(1, "chart_label" + std::to_string(i)))
                        .set("text", chartBars_[i].first);
            if (auto master = runtime->find(1, "masters"); master) {
                runtime->node(master).set(
                    "text", std::string(lifelineState_ == 2 ? "Remove Lowest 1" : "Ask Masters"));
                runtime->node(runtime->find(1, "audience"))
                    .set("text",
                         std::string(lifelineState_ == 2 ? "Remove Lowest 2" : "Ask Audience"));
            }
            if (answer < 0) {
                for (size_t i = 0; i < question->answers.size(); ++i)
                    runtime->node(runtime->find(1, "answer" + std::to_string(i)))
                        .set("text", question->answers[i].text);
            } else
                runtime->node(runtime->find(1, "wageredAmount"))
                    .set("text", std::string("1 follower"));
            std::vector<int> ids;
            for (const auto& a : question->answers)
                ids.push_back(a.id);
            runtime->nativeEvent = [this, ids](auto& m, unsigned id, const std::string& event) {
                const auto& name = m.node(id).name;
                if (name.rfind("gamble_", 0) == 0 &&
                    (event == "onTouchDown" || event == "onTouchUp")) {
                    gambleLevel_ = name[7] - '0';
                    for (int i = 1; i <= 5; ++i)
                        m.node(m.find(1, "gamble_" + std::to_string(i)))
                            .set("spriteName", std::string(i <= gambleLevel_ ? "level1_stand_down"
                                                                             : "wager_empty"));
                    m.node(m.find(1, "wageredAmount"))
                        .set("text", std::to_string(gambleLevel_) +
                                         (gambleLevel_ == 1 ? " follower" : " followers"));
                    return true;
                }
                if (name == "accept_touch" && event == "onTouchUp") {
                    menuAction_ = -10 - gambleLevel_;
                    return true;
                }
                if (event == "onTouchDown" || event == "onTouchRelease" ||
                    event == "onTouchCancel") {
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
                if (name == "masters_touch")
                    menuAction_ = -20;
                else if (name == "audience_touch")
                    menuAction_ = -21;
                else if (name == "back_touch")
                    menuAction_ = -2;
                else
                    for (size_t i = 0; i < ids.size(); ++i)
                        if (name == "answer" + std::to_string(i) + "_touch")
                            menuAction_ = ids[i];
                return true;
            };
            runtime->initialize();
            auto image = std::make_shared<Image>(
                640, 960, Color{0, 0, 0, static_cast<unsigned char>(mainPanel ? 0 : 105)});
            runtime->submit(graphics_);
            graphics_.RenderScreen(*image);
            if (!runtime->diagnostics.empty())
                throw std::runtime_error(runtime->diagnostics.front());
            menu_ = std::move(runtime);
            menuImage_ = std::move(image);
            menuQuestion_ = question->id;
            menuAnswer_ = answer;
            menuImageDirty_ = false;
        }
        if (menuImageDirty_) {
            std::fill(menuImage_->pixels.begin(), menuImage_->pixels.end(),
                      Color{0, 0, 0, static_cast<unsigned char>(mainMenuActive() ? 0 : 105)});
            menu_->submit(graphics_);
            graphics_.RenderScreen(*menuImage_);
            menuImageDirty_ = false;
        }
        modalDirty_ = false;
        GfxSprite overlay;
        overlay.init(menuImage_);
        // Dim the exposed canvas outside the centered original modal too.
        for (int y = 0; y < frame_.height; ++y)
            for (int x = 0; x < frame_.width; ++x) {
                if (!mainMenuActive() && x >= viewX_ && x < viewX_ + 320 * viewScale_ &&
                    y >= viewY_ && y < viewY_ + 480 * viewScale_)
                    continue;
                auto& pixel = frame_.at(x, y);
                pixel.r = static_cast<unsigned char>(pixel.r * 150 / 255);
                pixel.g = static_cast<unsigned char>(pixel.g * 150 / 255);
                pixel.b = static_cast<unsigned char>(pixel.b * 150 / 255);
            }
        const float scale = mainMenuActive() ? mainMenuScale_ : 1.f;
        overlay.SetScale(.5f * viewScale_ * scale, .5f * viewScale_ * scale);
        overlay.SetPos(viewX_ + 160 * viewScale_ * (1 - scale),
                       viewY_ + 240 * viewScale_ * (1 - scale));
        if (scale > .001f)
            graphics_.submit(overlay);
        graphics_.RenderScreen(frame_);
        return frame_;
    }
    int WorldPreview::touch(float x, float y, int phase, int surfaceWidth, int surfaceHeight,
                            bool placing) {
        if (surfaceWidth > 0 && surfaceHeight > 0) {
            resize(surfaceWidth, surfaceHeight);
            const float scale = std::min(float(surfaceWidth) / terrain_.width,
                                         float(surfaceHeight) / terrain_.height);
            x = ((x - (surfaceWidth - terrain_.width * scale) * .5f) / scale - viewX_) * 2 /
                viewScale_;
            y = ((y - (surfaceHeight - terrain_.height * scale) * .5f) / scale - viewY_) * 2 /
                viewScale_;
        }
        if (!menu_) {
            const float wx = x * .5f, wy = y * .5f;
            const float fx = viewX_ + wx * viewScale_, fy = viewY_ + wy * viewScale_,
                        u = viewScale_ * .5f;
            auto hudHit = [&]() {
                if (editorMode_ >= 0)
                    return -1;
                if (fy < terrain_.height - 125 * u || fy > terrain_.height + 4 * u)
                    return -1;
                if (placementType_ >= 0) {
                    if (fx >= 0 && fx <= 150 * u)
                        return -8;
                    if (fx >= terrain_.width - 150 * u && fx <= terrain_.width)
                        return -7;
                    return -1;
                }
                if (placing)
                    return -1;
                if (fx >= 0 && fx <= 164 * u)
                    return -4;
                if (fx >= terrain_.width - 164 * u && fx <= terrain_.width)
                    return -3;
                if (std::abs(fx - terrain_.width * .5f) <= 55 * u)
                    return -5;
                return -1;
            };
            auto placeAt = [&]() {
                float a = (wx - landX_ - 32 * landScale_) / (32 * landScale_);
                float b = (wy - landY_ - 16 * landScale_) / (16 * landScale_);
                placementCell_ = {std::clamp(int(std::lround((a + b) * .5f)), 0, 31),
                                  std::clamp(int(std::lround((b - a) * .5f)), 0, 31)};
            };
            if (editorMode_ > 0) {
                if (phase == 0) {
                    touchX_ = wx;
                    touchY_ = wy;
                    worldTouch_ = true;
                    return -1;
                }
                if (phase == 2) {
                    worldTouch_ = false;
                    return -1;
                }
                if (phase != 1 || !worldTouch_)
                    return -1;
                worldTouch_ = false;
                if (std::hypot(wx - touchX_, wy - touchY_) > 12)
                    return -1;
                float a = (wx - landX_ - 32 * landScale_) / (32 * landScale_);
                float b = (wy - landY_ - 16 * landScale_) / (16 * landScale_);
                int col = int(std::lround((a + b) * .5f)), row = int(std::lround((b - a) * .5f));
                if (col < 0 || row < 0 || col >= 32 || row >= 32)
                    return -1;
                return -7000 - col * 32 - row;
            }
            if (phase == 0) {
                hudPressed_ = hudHit();
                if (placementType_ >= 0 && hudPressed_ == -1)
                    placeAt();
                worldTouch_ = true;
                dragging_ = false;
                touchX_ = lastTouchX_ = wx;
                touchY_ = lastTouchY_ = wy;
                return -1;
            }
            if (phase == 2) {
                hudPressed_ = -1;
                worldTouch_ = false;
                dragging_ = false;
                return -1;
            }
            if (phase == 3) {
                if (!worldTouch_ || hudPressed_ != -1)
                    return -1;
                if (placementType_ >= 0) {
                    placeAt();
                    return -1;
                }
                if (!dragging_ && std::hypot(wx - touchX_, wy - touchY_) > 5)
                    dragging_ = true;
                if (dragging_) {
                    camera_.moveCam((lastTouchX_ - wx) * .75f, (lastTouchY_ - wy) * .75f, 0, true);
                    terrainDirty_ = true;
                    lastTouchX_ = wx;
                    lastTouchY_ = wy;
                }
                return -1;
            }
            if (phase != 1)
                return -1;
            worldTouch_ = false;
            int pressed = hudPressed_;
            hudPressed_ = -1;
            if (pressed != -1) {
                if (hudHit() != pressed)
                    return -1;
                if (pressed == -8)
                    return placementValid()
                               ? -1000 - placementCell_.first * 32 - placementCell_.second
                               : -1;
                return pressed;
            }
            if (placementType_ >= 0) {
                placeAt();
                return -1;
            }
            if (dragging_) {
                dragging_ = false;
                return -1;
            }
            if (editorMode_ >= 0)
                return -1;
            if (!placing) {
                // HUD always wins over overlapping moving followers.
                if (int button = hudHit(); button != -1)
                    return button;
                for (size_t i = 0; i < resultLocations_.size(); ++i) {
                    auto [px, py] = resultLocations_[i];
                    if (std::abs(wx - px) < 22 && std::abs(wy - py) < 34)
                        return -5000 - static_cast<int>(i);
                }
                for (size_t i = 0; i < questionLocations_.size(); ++i) {
                    auto [px, py] = questionLocations_[i];
                    if (std::abs(wx - px) < 22 && std::abs(wy - py) < 34)
                        return -4000 - static_cast<int>(i);
                }
            }
            if (!placing) {
                for (size_t i = 0; i < worldPlants_.size(); ++i) {
                    const auto& p = worldPlants_[i];
                    float px = landX_ + (p.x - p.y) * 32 * landScale_ + 32 * landScale_;
                    float py =
                        landY_ + (p.x + p.y + p.footprint) * 16 * landScale_ - 35 * landScale_;
                    if (p.rubyVisible && std::abs(wx - px) < 15 * landScale_ &&
                        std::abs(wy - py) < 16 * landScale_)
                        return -3000 - static_cast<int>(i);
                }
            } else {
                for (auto [col, row] : land_) {
                    float px = landX_ + (col - row) * 32 * landScale_ + 32 * landScale_;
                    float py = landY_ + (col + row) * 16 * landScale_ + 16 * landScale_;
                    if (!occupied_.count({col, row}) &&
                        std::abs(wx - px) / (32 * landScale_) +
                                std::abs(wy - py) / (16 * landScale_) <=
                            1.f)
                        return -1000 - col * 32 - row;
                }
            }
            if (!placing) {
                // Frontmost visible follower wins. Capture the rendered
                // snapshot, not a mutable ObjectContainer index.
                const StoryHit* best = nullptr;
                float distance = 0;
                for (const auto& hit : storyHits_) {
                    if (std::abs(wx - hit.x) > hit.w + 4 || wy < hit.y - hit.h - 4 ||
                        wy > hit.y + 5)
                        continue;
                    float d = std::hypot(wx - hit.x, wy - (hit.y - hit.h * .5f));
                    if (!best || d < distance) {
                        best = &hit;
                        distance = d;
                    }
                }
                if (best) {
                    selectedStory_ = best->person;
                    focusWorldPoint(best->x, best->y - best->h * .5f);
                    return -6;
                }
                // Non-temporary plants open plantstat2, rather than moving.
                for (size_t i = worldPlants_.size(); i > 0; --i) {
                    const auto& p = worldPlants_[i - 1];
                    auto name = "plant" + std::string(p.type + 1 < 10 ? "0" : "") +
                                std::to_string(p.type + 1);
                    auto* cell = plants_.sheet.findSpriteByName(name);
                    if (!cell)
                        continue;
                    float scale = .38f * landScale_;
                    float px = landX_ + ((p.x - p.y) * 32 + 32) * landScale_;
                    float py = landY_ + (p.x + p.y + p.footprint) * 16 * landScale_;
                    if (std::abs(wx - px) <= std::max(8.f, cell->w * scale * .5f) &&
                        wy >= py - cell->oh * scale && wy <= py + 5 * landScale_)
                        return -6000 - static_cast<int>(i - 1);
                }
            }
            return placing ? -3 : -1;
        }
        if (mainMenuActive()) {
            if (mainMenuScale_ < .2f)
                return -1;
            x = 320 + (x - 320) / mainMenuScale_;
            y = 480 + (y - 480) / mainMenuScale_;
        }
        menuAction_ = -1;
        // A MOVE event must not rerasterize the whole modal. This adapter has
        // no scrolling controls, so only press/release/cancel can change art.
        if (phase == 3)
            return -1;
        if (phase == 0) {
            menu_->touchCancel();
            menu_->touchDown(x, y);
        } else if (phase == 1)
            menu_->touchUp(x, y);
        else if (phase == 2)
            menu_->touchCancel();
        else
            return -1;
        menuImageDirty_ = true;
        modalDirty_ = true;
        return menuAction_;
    }
} // namespace game
