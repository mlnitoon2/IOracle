#include "game/gameworld/tools/pathworld.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>
#include <cstdint>
namespace Pathfinder2D {
    PathWorld::PathWorld(int width, int height) {
        if (width < 0 || height < 0 || width > 4000 || height > 4000 ||
            std::int64_t(width) * height > 4000000)
            throw std::invalid_argument("Invalid world size");
        width_ = width;
        height_ = height;
        tiles_.assign(size_t(width) * height, 1);
    }
    void PathWorld::ChangeSize(int width, int height) {
        if (width < 0 || height < 0 || width > 4000 || height > 4000 ||
            std::int64_t(width) * height > 4000000)
            throw std::invalid_argument("Invalid world size");
        std::vector<int> next(size_t(width) * height, 3);
        for (int x = 0; x < std::min(width, width_); ++x)
            for (int y = 0; y < std::min(height, height_); ++y)
                next[size_t(x) * height + y] = tiles_[size_t(x) * height_ + y];
        tiles_ = std::move(next);
        width_ = width;
        height_ = height;
    }
    void PathWorld::setArea(TILE_TYPE type, int x, int y, int width, int height) {
        if (width <= 0 || height <= 0)
            return;
        auto xEnd = std::min<std::int64_t>(width_, std::int64_t(x) + width);
        auto yEnd = std::min<std::int64_t>(height_, std::int64_t(y) + height);
        for (int a = std::max(x, 0); a < xEnd; ++a)
            for (int b = std::max(y, 0); b < yEnd; ++b)
                tiles_[size_t(a) * height_ + b] = static_cast<int>(type);
    }
    bool PathWorld::placeablePosition(int x, int y, bool ignoreType) const {
        if (x < 0 || y < 0 || x >= width_ || y >= height_)
            return false;
        int type = tiles_[size_t(x) * height_ + y];
        return ignoreType || type < 2 || type > 5;
    }
    bool PathWorld::movablePosition(int x, int y, bool ignoreType) const {
        if (x < 0 || y < 0 || x >= width_ || y >= height_)
            return false;
        int type = tiles_[size_t(x) * height_ + y];
        return ignoreType || type == 1 || type == 2 || type == 5;
    }
    bool PathWorld::moveValid(int x, int y, int toX, int toY, bool ignoreType) const {
        auto dx = std::abs(std::int64_t(x) - toX), dy = std::abs(std::int64_t(y) - toY);
        if (dx == 1 && dy == 1)
            return movablePosition(toX, toY, ignoreType) && movablePosition(x, toY, ignoreType) &&
                   movablePosition(toX, y, ignoreType);
        return dx + dy == 1 && movablePosition(toX, toY, ignoreType);
    }
    bool PathWorld::getPath(int x, int y, int toX, int toY, std::list<Pos>& path, bool ignoreType) {
        if (!movablePosition(x, y, ignoreType) || !movablePosition(toX, toY, ignoreType))
            return false;
        auto index = [&](int a, int b) { return a * height_ + b; };
        auto heuristic = [&](int a, int b) {
            int dx = std::abs(a - toX), dy = std::abs(b - toY);
            // The search expands cardinal neighbors only.
            return 10 * (dx + dy);
        };
        int start = index(x, y), goal = index(toX, toY);
        std::vector<int> cost(tiles_.size(), std::numeric_limits<int>::max()),
            parent(tiles_.size(), -1);
        using Entry = std::pair<int, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
        cost[start] = 0;
        open.emplace(heuristic(x, y), start);
        while (!open.empty()) {
            auto [priority, current] = open.top();
            open.pop();
            int cx = current / height_, cy = current % height_;
            if (priority != cost[current] + heuristic(cx, cy))
                continue;
            if (current == goal) {
                std::list<Pos> next;
                for (int i = goal; i != start; i = parent[i])
                    next.push_front({float(i / height_), float(i % height_)});
                path.splice(path.begin(), next);
                return true;
            }
            for (const auto& d :
                 std::array<std::array<int, 2>, 4>{{{1, 0}, {0, -1}, {-1, 0}, {0, 1}}}) {
                int nx = cx + d[0], ny = cy + d[1];
                if (!moveValid(cx, cy, nx, ny, ignoreType))
                    continue;
                int n = index(nx, ny), candidate = cost[current] + 10;
                if (candidate >= cost[n])
                    continue;
                cost[n] = candidate;
                parent[n] = current;
                open.emplace(candidate + heuristic(nx, ny), n);
            }
        }
        return false;
    }
} // namespace Pathfinder2D
