#pragma once
namespace game {
    // Original camera methods, portable coordinates and viewport ownership.
    class EyeInSky {
      public:
        struct Vec2 {
            float x = 0, y = 0;
        };
        EyeInSky(int width, int height, int depth);
        void setBound(int width, int height, int depth);
        void centerCam(Vec2 point);
        void zoomCamDeltaPerc(float factor);
        void moveCam(float x, float y, float z, bool bounded);
        void tick(float delta);
        float zoom() const { return zoom_; }
        Vec2 position() const { return position_; }

      private:
        Vec2 position_, target_;
        float z_ = 0, zoom_ = .75f;
        int width_ = 0, height_ = 0, depth_ = 0;
        bool centering_ = false;
    };
} // namespace game
