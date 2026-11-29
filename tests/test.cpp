#include "game/PersistentData.h"
#include <stdexcept>
int main() {
    PersistentData data;
    if (data.questionSize() != 0)
        return 1;
    data.pushQuestion(10);
    data.pushQuestion(20);
    data.pushQuestion(30);
    data.pushSurveyQuestion(100);
    if (data.questionSize() != 3)
        return 2;
    data.removeQuestionID(999);
    if (data.popQuestionID() != 10 || data.popQuestionID() != 30 || data.popQuestionID() != 20 ||
        data.questionSize() != 0)
        return 3;
    data.pushQuestion(7);
    data.pushQuestion(7);
    data.removeQuestionID(7);
    if (data.questionSize() != 1 || data.popQuestionID() != 7)
        return 4;
    try {
        data.popQuestionID();
        return 5;
    } catch (const std::out_of_range&) {
    }
    data.unload();
    data.setSelectedEntity(nullptr);
    return 0;
}
