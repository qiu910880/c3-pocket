#include "Games.h"
#include "Art.h"

const GameInfo kGames[kGameCount] = {
  {"Pixel Runner", "runner", Art::runnerA, 7, "A: Jump"},
  {"Space Escape", "space", Art::ship, 8, "A: Rise  B: Dive"},
  {"Gravity Flip", "flip", Art::flipUp, 7, "A: Flip gravity"},
  {"Block Stack", "stack", Art::stack, 8, "A: Aim then release"},
  {"Reflex", "reflex", Art::bolt, 8, "Press A on GO!"},
  {"Morse Code", nullptr, Art::morse, 7, "A: Dot  B: Dash"},
  {"Ricochet", "ricochet", Art::ricochet, 8, "A: Left  B: Right"},
  {"Orbit Hook", "orbit", Art::orbit, 8, "Hold hook / Let go"},
  {"Signal Echo", "echo", Art::echo, 7, "A: Dot  B: Dash"},
  {"Tiny Angler", "angler", Art::fish, 7, "B: Cast  A: Reel"},
};

namespace {
constexpr int kFieldTop = 9;
constexpr int kPlayerX = 15;
constexpr int kFloor = 31;
constexpr int kCeiling = 9;
constexpr int kRunnerGround = kFloor - 7;
constexpr int kFlipTop = kCeiling + 1;
constexpr int kShipBottom = 32 - 7;
constexpr int kLaneLeft = 22;
constexpr int kLaneRight = 106;  // 右边界采用半开区间，不参与堆叠。
constexpr int kBaseY = 29;

bool overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

void center(Adafruit_SSD1306& s, int y, const char* text, int size = 1) {
  s.setTextSize(size);
  s.setCursor((Config::kWidth - strlen(text) * 6 * size) / 2, y);
  s.print(text);
  s.setTextSize(1);
}
}

void Games::start(GameId id, uint32_t now) {
  id_ = id;
  ended_ = false;
  falseStart_ = false;
  if (usesExtra()) {
    extra_.start(static_cast<ExtraGame>(uint8_t(id) - uint8_t(GameId::Morse)));
    return;
  }
  score_ = 0;
  velocity_ = 0;
  animation_ = 0;
  jumpBuffer_ = courseFx_ = stackFx_ = cutWidth_ = 0;
  thrust_ = stackAim_ = false;
  flipped_ = false;
  cueVisible_ = false;
  obstacleCount_ = 0;
  if (id == GameId::Reflex) {
    cueDue_ = now + random(1400, 4301);
    return;
  }
  if (id == GameId::Stack) {
    top_ = 0;
    visible_ = 1;
    layers_[0] = {48, 32};
    blockX_ = kLaneLeft;
    shownBlockX_ = kLaneLeft;
    blockWidth_ = layers_[0].width;
    direction_ = 1;
    return;
  }

  y_ = id == GameId::Space ? 16 : kRunnerGround;
  if (id == GameId::Space) {
    for (Star& star : stars_) {
      star = {static_cast<float>(random(Config::kWidth)),
              static_cast<uint8_t>(random(kFieldTop, 32)),
              static_cast<uint8_t>(random(1, 4))};
    }
  }
  spawn(116);
}

void Games::input(const ButtonEvent& event, const ButtonEvent& right) {
  if (usesExtra()) {
    extra_.input(event, right);
    return;
  }
  if (ended_) return;
  if (id_ == GameId::Stack && event.released && stackAim_) {
    stackAim_ = false;
    placeBlock();
  }
  if (!event.pressed) return;
  switch (id_) {
    case GameId::Runner:
      if (y_ >= kRunnerGround) {
        velocity_ = -2.17f;
        courseFx_ = 12;
      } else {
        jumpBuffer_ = 7;
      }
      break;
    case GameId::Flip:
      flipped_ = !flipped_;
      courseFx_ = 15;
      break;
    case GameId::Reflex:
      // 依据消抖前的边沿判定抢跑。落在 I2C 刷新期间的按键仍算抢跑。
      falseStart_ = !cueVisible_ || !timeReached(event.pressedAt, cueAt_);
      if (!falseStart_) score_ = event.pressedAt - cueAt_;
      ended_ = true;
      break;
    case GameId::Stack:
      // 按画面上最后显示的位置锁定，避免 OLED 刷新与物理步之间的差值。
      blockX_ = shownBlockX_;
      stackAim_ = true;
      break;
    default:
      break;
  }
}

void Games::step(bool held, bool rightHeld) {
  if (usesExtra()) {
    extra_.step(held, rightHeld);
    return;
  }
  if (ended_ || id_ == GameId::Reflex) return;
  if (id_ == GameId::Stack) {
    if (stackFx_) --stackFx_;
    if (!held) stepStack();
    return;
  }
  stepCourse(held, rightHeld);
}

void Games::resume(uint32_t now) {
  // 双键暂停后重新随机等待，避免玩家利用暂停预判反应提示。
  if (id_ == GameId::Reflex) start(id_, now);
  stackAim_ = false;
}

void Games::addPoint() {
  if (score_ < Config::kNoRecord - 1) ++score_;
}

void Games::spawn(float x) {
  Obstacle obstacle = {x, 8, 8, 0, false};
  if (id_ == GameId::Runner) {
    obstacle.w = random(4, 8);
    obstacle.h = random(4, 9);
    obstacle.y = kFloor - obstacle.h;
  } else if (id_ == GameId::Space) {
    // 陨石限在上半或下半，另一侧始终可以通过一艘 7 像素高的飞船。
    obstacle.y = random(2) ? random(9, 13) : random(21, 25);
  } else {
    obstacle.w = 9;
    obstacle.h = 6;
    obstacle.y = random(2) ? kCeiling + 1 : kFloor - obstacle.h;
  }
  obstacles_[obstacleCount_++] = obstacle;
  // 障碍之间以边缘计最小空档。最高速下仍留出恢复或换边的时间。
  gap_ = id_ == GameId::Runner ? random(68, 88) : random(58, 82);
}

void Games::stepCourse(bool held, bool rightHeld) {
  ++animation_;
  if (courseFx_) --courseFx_;
  float speed;
  int actorWidth = 7;
  if (id_ == GameId::Runner) {
    speed = 0.90f + min(score_, uint32_t(32)) * 0.0375f;  // 上限 2.10 像素/步
    velocity_ += 0.15f;
    y_ = min(y_ + velocity_, float(kRunnerGround));
    if (y_ == kRunnerGround) {
      if (velocity_ > 0) courseFx_ = 10;
      velocity_ = 0;
      if (jumpBuffer_) {
        velocity_ = -2.17f;
        jumpBuffer_ = 0;
        courseFx_ = 12;
      }
    }
    if (jumpBuffer_) --jumpBuffer_;
  } else if (id_ == GameId::Space) {
    speed = 0.85f + min(score_, uint32_t(25)) * 0.038f;
    actorWidth = 8;
    thrust_ = held;
    velocity_ = constrain(velocity_ + (held ? -0.23f : rightHeld ? 0.29f : 0.17f), -1.35f, 1.20f);
    y_ = constrain(y_ + velocity_, float(kFieldTop), float(kShipBottom));
    if (y_ == kFieldTop || y_ == kShipBottom) velocity_ = 0;
    for (Star& star : stars_) {
      star.x -= star.speed * 0.17f;
      if (star.x < 0) {
        star.x += Config::kWidth;
        star.y = random(kFieldTop, 32);
      }
    }
  } else {
    speed = 0.95f + min(score_, uint32_t(24)) * 0.04375f;
    velocity_ = constrain(velocity_ + (flipped_ ? -0.24f : 0.24f), -1.85f, 1.85f);
    y_ = constrain(y_ + velocity_, float(kFlipTop), float(kRunnerGround));
    if (y_ == kFlipTop || y_ == kRunnerGround) velocity_ = 0;
  }

  for (uint8_t i = 0; i < obstacleCount_; ++i) {
    Obstacle& obstacle = obstacles_[i];
    obstacle.x -= speed;
    const int x = static_cast<int>(floorf(obstacle.x));
    // 给点阵的透明边缘留 1 像素余量；障碍用整数包围盒。
    if (overlap(kPlayerX + 1, int(y_) + 1, actorWidth - 2, 5,
                x, obstacle.y, obstacle.w, obstacle.h)) {
      ended_ = true;
      return;
    }
    if (!obstacle.passed && x + obstacle.w <= kPlayerX + 1) {
      obstacle.passed = true;
      addPoint();
    }
  }

  if (obstacles_[0].x + obstacles_[0].w <= 0) {
    --obstacleCount_;
    for (uint8_t i = 0; i < obstacleCount_; ++i) obstacles_[i] = obstacles_[i + 1];
  }
  if (obstacleCount_ == 0) {
    spawn(Config::kWidth - 1);
  } else {
    const Obstacle& last = obstacles_[obstacleCount_ - 1];
    const float nextX = last.x + last.w + gap_;
    if (nextX <= Config::kWidth - 1 && obstacleCount_ < sizeof(obstacles_) / sizeof(obstacles_[0])) {
      spawn(nextX);
    }
  }
}

void Games::stepStack() {
  // 正常一帧最多推进 4 个物理步，窄平台限速以保留可见的对齐位置。
  const float speed = min(0.62f + min(score_, uint32_t(35)) * 0.032f, 0.24f * blockWidth_);
  blockX_ += direction_ * speed;
  const int right = kLaneRight - blockWidth_;
  if (blockX_ <= kLaneLeft) {
    blockX_ = kLaneLeft + (kLaneLeft - blockX_);
    direction_ = 1;
  } else if (blockX_ >= right) {
    blockX_ = right - (blockX_ - right);
    direction_ = -1;
  }
}

void Games::placeBlock() {
  const Layer& support = layers_[top_];
  const int x = int(blockX_);
  const int left = max(x, int(support.x));
  const int right = min(x + blockWidth_, int(support.x) + support.width);
  if (right <= left) {
    ended_ = true;
    return;
  }
  // 只保留水平交集；下一层与保留下来的支撑层同宽。
  cutX_ = x < left ? x : right;
  cutWidth_ = blockWidth_ - (right - left);
  stackFx_ = 22;
  blockWidth_ = right - left;
  top_ = (top_ + 1) % kVisibleLayers;
  layers_[top_] = {static_cast<uint8_t>(left), blockWidth_};
  visible_ = min(visible_ + 1, int(kVisibleLayers));
  addPoint();
  direction_ = (score_ & 1) ? -1 : 1;
  blockX_ = direction_ > 0 ? kLaneLeft : kLaneRight - blockWidth_;
  shownBlockX_ = int(blockX_);
}

void Games::draw(Adafruit_SSD1306& s, uint32_t now) const {
  if (id_ == GameId::Morse) {
    extra_.draw(s);
    return;
  }
  if (id_ == GameId::Reflex) {
    const bool showCue = timeReached(now, cueDue_) || cueVisible_;
    if (showCue) {
      s.drawRect(0, 0, Config::kWidth, Config::kHeight, SSD1306_WHITE);
      const int streak = cueVisible_ ? max(3, 17 - int(min(now - cueAt_, uint32_t(210))) / 15) : 17;
      s.drawFastHLine(17, 13, streak, SSD1306_WHITE);
      s.drawFastHLine(111 - streak, 13, streak, SSD1306_WHITE);
    } else {
      for (int i = 0; i < 3; ++i) s.drawPixel(59 + i * 4, 28 + (i == int(now / 155 % 3)), SSD1306_WHITE);
    }
    center(s, 5, showCue ? "GO!" : "WAIT", 2);
    if (showCue) center(s, 23, "PRESS A");
    return;
  }

  s.setCursor(1, 0);
  s.print(id_ == GameId::Stack ? "LEVEL" : "SCORE");
  char number[11];
  snprintf(number, sizeof(number), "%lu", static_cast<unsigned long>(score()));
  s.setCursor(Config::kWidth - 1 - 6 * strlen(number), 0);
  s.print(number);
  s.drawFastHLine(0, 8, Config::kWidth, SSD1306_WHITE);
  if (usesExtra()) extra_.draw(s);
  else if (id_ == GameId::Stack) drawStack(s);
  else drawCourse(s);
}

void Games::drawCourse(Adafruit_SSD1306& s) const {
  if (id_ == GameId::Space) {
    for (const Star& star : stars_) {
      if (star.speed == 3 && (animation_ / 9 & 1)) s.drawFastHLine(int(star.x), star.y, 2, SSD1306_WHITE);
      else s.drawPixel(int(star.x), star.y, SSD1306_WHITE);
    }
    s.drawBitmap(kPlayerX, int(y_), Art::ship, 8, 7, SSD1306_WHITE);
    const int flame = (thrust_ ? 4 : 1) + (animation_ / 3 % 3);
    s.drawFastHLine(kPlayerX - flame, int(y_) + 3, flame, SSD1306_WHITE);
    if (thrust_) s.drawPixel(kPlayerX - flame - 2, int(y_) + 2 + animation_ / 3 % 3, SSD1306_WHITE);
  } else {
    s.drawFastHLine(0, kFloor, Config::kWidth, SSD1306_WHITE);
    const uint8_t* sprite;
    if (id_ == GameId::Flip) {
      s.drawFastHLine(0, kCeiling, Config::kWidth, SSD1306_WHITE);
      sprite = flipped_ ? Art::flipUp : Art::flipDown;
      if (courseFx_) {
        const int trailY = constrain(int(y_) + (flipped_ ? 9 : -2), 10, 30);
        s.drawPixel(kPlayerX + 2, trailY, SSD1306_WHITE);
        s.drawPixel(kPlayerX - 2, (trailY + int(y_) + 3) / 2, SSD1306_WHITE);
      }
    } else {
      sprite = y_ < kRunnerGround ? Art::runnerJump :
          ((animation_ / 8) & 1) ? Art::runnerA : Art::runnerB;
      for (int x = 17 - animation_ / 2 % 17; x < Config::kWidth; x += 17) {
        s.drawPixel(x, kFloor - 1, SSD1306_WHITE);
      }
      if (courseFx_) {
        const int age = 12 - courseFx_;
        s.drawPixel(kPlayerX - age, 29 - age / 4, SSD1306_WHITE);
        s.drawPixel(kPlayerX - 2 - age, 30, SSD1306_WHITE);
      }
    }
    s.drawBitmap(kPlayerX, int(y_), sprite, 7, 7, SSD1306_WHITE);
  }

  for (uint8_t i = 0; i < obstacleCount_; ++i) {
    const Obstacle& obstacle = obstacles_[i];
    const int x = floorf(obstacle.x);
    const int y = obstacle.y;
    if (id_ == GameId::Runner) {
      s.drawRect(x, y + 1, obstacle.w, obstacle.h - 1, SSD1306_WHITE);
      s.drawFastHLine(x + 1, y, obstacle.w - 2, SSD1306_WHITE);
    } else if (id_ == GameId::Space) {
      s.drawBitmap(x, y, Art::meteor, 8, 8, SSD1306_WHITE);
    } else {
      const bool top = y == kCeiling + 1;
      const int edge = top ? y : kFloor - 1;
      const int tip = top ? y + obstacle.h - 1 : y;
      s.fillTriangle(x, edge, x + obstacle.w / 2, tip, x + obstacle.w - 1, edge, SSD1306_WHITE);
    }
  }
}

void Games::drawStack(Adafruit_SSD1306& s) const {
  for (int y = kFieldTop; y < 32; y += 2) {
    s.drawPixel(kLaneLeft - 2, y, SSD1306_WHITE);
    s.drawPixel(kLaneRight + 1, y, SSD1306_WHITE);
  }
  const int topY = kBaseY - (visible_ - 1) * 4;
  for (int i = 0; i < visible_; ++i) {
    const Layer& layer = layers_[(top_ + kVisibleLayers - i) % kVisibleLayers];
    s.fillRect(layer.x, topY + i * 4, layer.width, 3, SSD1306_WHITE);
  }
  const int movingY = topY - 4;
  if (stackFx_ && cutWidth_) {
    const int age = 22 - stackFx_;
    const int y = topY + age * age / 22;
    if (y <= 31) s.drawFastHLine(cutX_, y, cutWidth_, SSD1306_WHITE);
  }
  if (stackAim_) s.fillRect(int(blockX_), movingY, blockWidth_, 3, SSD1306_WHITE);
  else s.drawRect(int(blockX_), movingY, blockWidth_, 3, SSD1306_WHITE);
}

bool Games::presented(uint32_t drawnAt, uint32_t presentedAt) {
  if (usesExtra()) extra_.presented();
  if (id_ == GameId::Stack) shownBlockX_ = int(blockX_);
  // GO 首帧完成发送后开始计时，随机等待的截止时刻本身不计入反应时。
  if (id_ == GameId::Reflex && !cueVisible_ && timeReached(drawnAt, cueDue_)) {
    cueVisible_ = true;
    cueAt_ = presentedAt;
    return true;
  }
  return false;
}
