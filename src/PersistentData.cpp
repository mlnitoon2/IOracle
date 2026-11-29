#include "game/PersistentData.h"
#include <algorithm>
#include <utility>
#include <stdexcept>
#include <limits>

void PersistentData::unload() {}
void PersistentData::setSelectedEntity(game::objects::PersonObject* entity) {
    selectedEntity_ = entity;
}
int PersistentData::questionSize() { return static_cast<int>(questions_.size()); }
void PersistentData::pushQuestion(int id) { questions_.push_back(id); }
void PersistentData::removeQuestionID(int id) {
    auto it = std::find(questions_.begin(), questions_.end(), id);
    if (it != questions_.end()) {
        *it = questions_.back();
        questions_.pop_back();
    }
}
int PersistentData::popQuestionID() {
    // Original reads the first element without checking size.
    if (questions_.empty())
        throw std::out_of_range("No active questions");
    int id = questions_.front();
    removeQuestionID(id);
    return id;
}
void PersistentData::pushSurveyQuestion(int id) { surveyQuestions_.push_back(id); }

void PersistentData::clearFollowers() { followers_.clear(); }
unsigned PersistentData::numFollowers() { return static_cast<unsigned>(followers_.size()); }
PersistentData::FollowerState PersistentData::followerData(unsigned index) {
    return followers_.at(index);
}
void PersistentData::pushFollower(FollowerState state) { followers_.push_back(std::move(state)); }

PersistentData::PlantStoreInfo PersistentData::getPlantStoreInfo(int id) {
    for (const auto& item : plantStoreInfo_)
        if (item.i == id)
            return item;
    return {};
}
void PersistentData::pushPlantStoreInfo(PlantStoreInfo info) { plantStoreInfo_.push_back(info); }
void PersistentData::setRubies(int amount) {
    rubies_ = amount;
    // Original sends MsgUpdateCurrency; portable UI reads the stored value.
}
void PersistentData::addRubies(int amount) {
    auto total = static_cast<long long>(rubies_) + amount;
    if (total < 0 || total > std::numeric_limits<int>::max())
        throw std::out_of_range("Ruby balance");
    setRubies(static_cast<int>(total));
}
void PersistentData::setShowAds(int value) { showAds_ = value; }
