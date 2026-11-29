#pragma once
#include <vector>

namespace game::objects {
    class PersonObject;
}

// Original class is in the global namespace. Portable partial layout, not ARM ABI.
class PersistentData {
  public:
    void unload();
    void setSelectedEntity(game::objects::PersonObject* entity);
    int questionSize();
    void pushQuestion(int id);
    void removeQuestionID(int id);
    int popQuestionID();
    void pushSurveyQuestion(int id);

  private:
    game::objects::PersonObject* selectedEntity_ = nullptr;
    std::vector<int> questions_;
    std::vector<int> surveyQuestions_;
};
