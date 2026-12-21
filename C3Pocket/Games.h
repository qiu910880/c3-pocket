#pragma once
#include <Adafruit_SSD1306.h>
#include "Button.h"
#include "ExtraGames.h"

enum class GameId : uint8_t { Runner, Space, Flip, Stack, Reflex, Morse, Ricochet, Orbit, Echo, Angler, Count };
constexpr uint8_t kGameCount = static_cast<uint8_t>(GameId::Count);

struct GameInfo {
  const char* name;
  const char* recordKey;
  const uint8_t* icon;
  uint8_t iconHeight;
  const char* instruction;
};
extern const GameInfo kGames[kGameCount];

class Games {
 public:
  void start(GameId id, uint32_t now);
  void input(const ButtonEvent& event, const ButtonEvent& right = {});
  void step(bool held, bool rightHeld = false);
  void resume(uint32_t now);
  void draw(Adafruit_SSD1306& screen, uint32_t now) const;
  bool presented(uint32_t drawnAt, uint32_t presentedAt);
  bool ended() const { return usesExtra() ? extra_.ended() : ended_; }
  bool falseStart() const { return falseStart_; }
  uint32_t score() const { return usesExtra() ? extra_.score() : score_; }

 private:
  // 各横版玩法共享障碍队列。坐标为浮点数，碰撞检测映射到屏幕像素。
  struct Obstacle {
    float x;
    uint8_t w, h, y;
    bool passed;
  };
  struct Star { float x; uint8_t y, speed; };
  struct Layer { uint8_t x, width; };

  void spawn(float x);
  void stepCourse(bool held, bool rightHeld);
  void stepStack();
  void placeBlock();
  void drawCourse(Adafruit_SSD1306& screen) const;
  void drawStack(Adafruit_SSD1306& screen) const;
  void addPoint();
  bool usesExtra() const { return id_ >= GameId::Morse; }

  GameId id_ = GameId::Runner;
  ExtraGames extra_;
  bool ended_ = false;
  bool falseStart_ = false;
  uint32_t score_ = 0;
  float y_ = 0, velocity_ = 0;
  bool flipped_ = false;
  uint16_t animation_ = 0;
  uint8_t jumpBuffer_ = 0, courseFx_ = 0;
  bool thrust_ = false;
  Obstacle obstacles_[4] = {};
  uint8_t obstacleCount_ = 0;
  uint8_t gap_ = 0;
  Star stars_[13] = {};

  // 环形缓冲只保留 5 层可见的塔；镜头随最高层向上移动。
  static constexpr uint8_t kVisibleLayers = 5;
  Layer layers_[kVisibleLayers] = {};
  uint8_t top_ = 0, visible_ = 1;
  float blockX_ = 0;
  int shownBlockX_ = 0;
  int8_t direction_ = 1;
  uint8_t blockWidth_ = 0;
  uint8_t stackFx_ = 0, cutX_ = 0, cutWidth_ = 0;
  bool stackAim_ = false;

  uint32_t cueDue_ = 0, cueAt_ = 0;
  bool cueVisible_ = false;
};
