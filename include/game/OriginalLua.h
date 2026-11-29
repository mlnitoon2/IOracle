#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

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
        size_t compiledScripts() const;
        const std::vector<std::string>& diagnostics() const;

      private:
        struct Impl;
        std::unique_ptr<Impl> impl_;
    };
} // namespace game
