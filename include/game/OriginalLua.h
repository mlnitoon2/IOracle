#pragma once
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "game/gameworld/objects/PersonObject.h"

namespace game {
    // Narrow bridge for recovered game Lua callbacks. This is not the original SWIG ABI.
    class OriginalLua {
      public:
        explicit OriginalLua(const std::filesystem::path& root);
        ~OriginalLua();
        OriginalLua(const OriginalLua&) = delete;
        OriginalLua& operator=(const OriginalLua&) = delete;
        bool tutorialStart();
        bool tutorialStop();
        std::optional<int> editorCommand(int mode);
        std::optional<int> mainMenuCommand(int action);
        std::optional<int> wagerCount(int wager, bool correct);
        std::optional<bool> followerStory(bool coupled);
        // Keep original follower coroutines alive while their native entity exists.
        void syncFollowers(const std::vector<objects::PersonObject::Visual>& followers);
        std::optional<bool> liveFollowerStory(std::uint64_t id, bool coupled);
        size_t liveFollowerCount() const;
        void syncQuestions(const std::vector<objects::PersonObject::Visual>& followers);
        std::optional<int> settleQuestion(std::uint64_t id, int wager, bool correct);
        std::optional<int> questionPose(std::uint64_t id);
        size_t liveQuestionCount() const;
        // 0 ignored, 1 question, 2 insufficient rubies, 3 story, 4 answer.
        std::optional<int> questionTouch(std::uint64_t id, int rubies, int cost,
                                         bool locked = false);
        void closeQuestion(std::uint64_t id);
        // Original helper scripts; the host supplies the actual trigger and
        // shower-completion event rather than guessing when miracles occur.
        enum class MiracleEvent { Request, Accept, Execute, ShowerDone, Cancel, Dismiss };
        enum class MiraclePhase { None, Request, Waiting, Shower, Thanks };
        std::optional<MiraclePhase> miracleEvent(std::uint64_t id, MiracleEvent event);
        std::optional<MiraclePhase> miraclePhase(std::uint64_t id) const;
        void forgetMiracle(std::uint64_t id);
        struct BounceFrame {
            double scale;
            bool active;
        };
        bool bounceInit(std::uint64_t id);
        std::optional<BounceFrame> bounceTick(std::uint64_t id, float dt);
        bool bounceScale(std::uint64_t id, double width, double scale);
        void forgetBounce(std::uint64_t id);
        size_t compiledScripts() const;
        const std::vector<std::string>& diagnostics() const;

      private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace game
