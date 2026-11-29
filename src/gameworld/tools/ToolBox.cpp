#include "game/gameworld/tools/ToolBox.h"
#include <ctime>
#include <cstdlib>
#include <array>
#include <stdexcept>
#include <utility>

namespace game::tools {
    namespace {
        // Exact original tables, duplicates and spelling preserved.
        constexpr std::array<const char*, 115> firstNames{
            "Benita",    "Tyrone",    "Hugh",    "Jami",     "Mathew",  "Guy",      "Tameka",
            "Karina",    "Cody",      "Lance",   "Julio",    "Lonnie",  "Darcy",    "Jeanie",
            "Malinda",   "Hugh",      "Malinda", "Noreen",   "Pearlie", "Clinton",  "Ted",
            "Lonnie",    "Darren",    "Lilia",   "Julio",    "Allie",   "Edwina",   "Marcie",
            "Esmeralda", "Charlotte", "Jeffrey", "Gregory",  "Nora",    "Eunice",   "Candace",
            "Victoria",  "Iris",      "Marie",   "Steven",   "George",  "Norman",   "Sarah",
            "Jeremy",    "Willie",    "Marlene", "Theresa",  "Jane",    "Louis",    "Eva",
            "Jason",     "Albert",    "Albert",  "Tamara",   "James",   "Claudia",  "Harry",
            "Leona",     "Fred",      "Glenna",  "Pedro",    "Derrick", "Maurice",  "Paige",
            "Corinne",   "Roberto",   "Lewis",   "Bette",    "Cecile",  "Jillian",  "Trudy",
            "Jenifer",   "Vernon",    "Clyde",   "Dean",     "Lorna",   "Janine",   "Herman",
            "Petra",     "Jolene",    "Elise",   "Maude",    "Lewis",   "Consuelo", "Greg",
            "Elva",      "Dan",       "Cecile",  "Dorothea", "Tim",     "Cherie",   "Ricardo",
            "Debora",    "Ola",       "Gordon",  "Rick",     "Cherie",  "Wesley",   "Tim",
            "Dean",      "Consuelo",  "Roberto", "Jenifer",  "Jillian", "Maurice",  "Therese",
            "Lewis",     "Elva",      "Jocelyn", "Dan",      "Lewis",   "Zachary",  "Trudy",
            "Consuelo",  "Graciela",  "Herman"};
        constexpr std::array<const char*, 115> lastNames{
            "Rosecrans",    "Grullon",  "Soderquist",   "Laforest",   "Leachman",   "Talkington",
            "Gaetano",      "Olden",    "Sauseda",      "Klimek",     "Netherton",  "Preas",
            "Simonelli",    "Nell",     "Crose",        "Barriere",   "Heitman",    "Atkin",
            "Schippers",    "Hoskin",   "Motyka",       "Rosecrans",  "Watlington", "Nale",
            "Ficklin",      "Stair",    "Mucha",        "Laurel",     "Lasko",      "Womble",
            "Henley",       "Struck",   "Neville",      "Wilkes",     "Martini",    "Alessi",
            "Christianson", "Killough", "Apodaca",      "Rivera",     "Griffiths",  "Valverde",
            "Mcbroom",      "Murphree", "Lunt",         "Stafford",   "Valencia",   "Babb",
            "Duque",        "Oxley",    "Duff",         "Lehmann",    "Quintana",   "Boden",
            "Osuna",        "Klotz",    "Sallee",       "Siegel",     "Swaim",      "Valenzula",
            "Madril",       "Buckles",  "Bevins",       "Mayse",      "Suzuki",     "Vizcarrondo",
            "Levell",       "Pare",     "Garn",         "Victorine",  "Fryar",      "Mccleery",
            "Wetzler",      "Kendra",   "Shugart",      "Macarthur",  "Goldie",     "Okane",
            "Chiasson",     "Atchley",  "Rickenbacker", "Leno",       "Cooter",     "Daum",
            "Postel",       "Mulcahy",  "Creek",        "Caylor",     "Crochet",    "Guion",
            "Hyndman",      "Falco",    "Tieu",         "Strauch",    "Mcbryde",    "Giannone",
            "Swearingen",   "Pawlik",   "Ruark",        "Whitehouse", "Hasson",     "Briganti",
            "Mcphee",       "Hosler",   "Lamontagne",   "Welling",    "Pai",        "Lightford",
            "Asmussen",     "Fuselier", "Meisel",       "Rana",       "Peppers",    "Dimitri",
            "Richman"};
    } // namespace
    std::string ToolBox::getRandomName() {
        const auto first = std::rand() % 115;
        const auto last = std::rand() % 115;
        return std::string(firstNames[first]) + " " + lastNames[last];
    }
    std::string ToolBox::getRandomName(std::uint32_t seed) {
        // Portable deterministic selection for reconstructed history. The
        // original saved the generated strings rather than regenerating them.
        seed = seed * 1664525u + 1013904223u;
        const auto first = seed % 115;
        seed = seed * 1664525u + 1013904223u;
        return std::string(firstNames[first]) + " " + lastNames[seed % 115];
    }
    ToolBox::ToolBox() : ToolBox([] { return static_cast<std::int64_t>(std::time(nullptr)); }) {}
    ToolBox::ToolBox(Clock clock) : clock_(std::move(clock)) {
        if (!clock_)
            throw std::invalid_argument("Missing clock");
    }
    void ToolBox::setCameraTopLeft(float x, float y) {
        cameraX_ = x;
        cameraY_ = y;
    }
    void ToolBox::calibrateTime(int serverTime) {
        localAtCalibration_ = getLocalTime();
        serverAtCalibration_ = serverTime;
    }
    std::int64_t ToolBox::getLocalTime() { return clock_(); }
    std::int64_t ToolBox::getServerTime() {
        return getLocalTime() - localAtCalibration_ + serverAtCalibration_;
    }
    void ToolBox::setStoryLock(bool locked) {
        storyLocked_ = locked;
        if (storyLockListener_)
            storyLockListener_();
    }
    void ToolBox::setStoryLockListener(std::function<void()> callback) {
        storyLockListener_ = std::move(callback);
    }
} // namespace game::tools
