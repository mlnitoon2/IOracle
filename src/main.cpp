#include "game/PersistentData.h"
#include <iostream>
int main() {
    PersistentData data;
    std::cout << "I, Oracle reconstruction - Pass 1 diagnostic\n"
              << "Active questions: " << data.questionSize() << '\n';
    return 0;
}
