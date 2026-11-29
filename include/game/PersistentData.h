#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include <utility>

namespace game::objects {
    class PersonObject;
}

// Original class is in the global namespace. Portable partial layout, not ARM ABI.
class PersistentData {
  public:
    struct FollowerState {
        int state = 0, questionID = 0, category = 0, denomination = 0, timestamp = 0, field1dc = 0;
        std::string name, partnerName;
    };
    struct PlantState {
        int type = 0, x = 0, y = 0;
        std::int64_t nextRuby = 0;
        // Transient renderer state; not part of recovered disk format.
        bool rubyVisible = false;
        unsigned char alpha = 127;
        // Four fine-grid cells across map to two portable terrain cells.
        // Older saves used a single cell; preserve their existing placements.
        int footprint = 1;
    };
    struct PlantStoreInfo {
        int i = 0, unknown = 0, pop = 0, rr = 0, rt = 0;
        float l = 0, d = 0;
    };
    PlantStoreInfo getPlantStoreInfo(int id);
    void pushPlantStoreInfo(PlantStoreInfo info);
    void setRubies(int amount);
    void addRubies(int amount);
    void setShowAds(int value);
    int rubies() const { return rubies_; }
    int showAds() const { return showAds_; }
    // Portable replacement of a downloaded catalog, not an original export.
    void replacePlantStoreInfo(std::vector<PlantStoreInfo> info) {
        plantStoreInfo_ = std::move(info);
    }
    std::vector<PlantState> plants;
    void clearFollowers();
    unsigned numFollowers();
    FollowerState followerData(unsigned index);
    void pushFollower(FollowerState state);
    void unload();
    void setSelectedEntity(game::objects::PersonObject* entity);
    int questionSize();
    void pushQuestion(int id);
    void removeQuestionID(int id);
    int popQuestionID();
    void pushSurveyQuestion(int id);

  private:
    game::objects::PersonObject* selectedEntity_ = nullptr;
    std::vector<FollowerState> followers_;
    std::vector<PlantStoreInfo> plantStoreInfo_;
    int rubies_ = 0, showAds_ = 0;
    std::vector<int> questions_;
    std::vector<int> surveyQuestions_;
};
