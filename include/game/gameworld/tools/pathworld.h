#pragma once
#include <list>
#include <vector>
namespace Pathfinder2D {
    enum TILE_TYPE : int {};
    struct Pos {
        float x = 0, y = 0;
    };
    class PathWorld {
      public:
        PathWorld(int width, int height);
        void ChangeSize(int width, int height);
        void setArea(TILE_TYPE type, int x, int y, int width, int height);
        bool placeablePosition(int x, int y, bool ignoreType) const;
        bool movablePosition(int x, int y, bool ignoreType) const;
        bool moveValid(int x, int y, int toX, int toY, bool ignoreType) const;
        bool getPath(int x, int y, int toX, int toY, std::list<Pos>& path, bool ignoreType);

      private:
        int width_ = 0, height_ = 0;
        std::vector<int> tiles_;
    };
} // namespace Pathfinder2D
