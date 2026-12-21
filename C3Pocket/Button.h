#pragma once
#include "Config.h"

struct ButtonEvent {
  bool pressed = false;       // 本轮确认下压
  bool released = false;      // 本轮确认松开
  bool down = false;          // 消抖后的持续按住状态
  uint32_t pressedAt = 0;
  uint32_t heldMs = 0;
};

class Button {
 public:
  explicit Button(int pin) : pin_(pin) {}

  void begin(uint32_t now) {
    pinMode(pin_, INPUT_PULLUP);
    rawDown_ = stableDown_ = readDown();
    rawChangedAt_ = pressedAt_ = now;
    ignoreUntilRelease();
  }

  // 切换界面时消费仍按住的键，避免进入游戏时立刻跳跃或误触 Reflex。
  void ignoreUntilRelease() {
    ignored_ = rawDown_ || stableDown_;
  }

  void captureRaw(uint32_t now) {
    const bool reading = readDown();
    if (reading != rawDown_) {
      rawDown_ = reading;
      rawChangedAt_ = now;
    }
  }

  ButtonEvent sample(uint32_t now) {
    ButtonEvent event;
    captureRaw(now);
    if (rawDown_ != stableDown_ && now - rawChangedAt_ >= Config::kDebounceMs) {
      stableDown_ = rawDown_;
      if (stableDown_) {
        pressedAt_ = rawChangedAt_;  // 消抖完成后保留原始边沿时间。
        event.pressed = !ignored_;
      } else {
        event.heldMs = rawChangedAt_ - pressedAt_;
        event.released = !ignored_;
        ignored_ = false;
      }
    }
    event.pressedAt = pressedAt_;
    event.down = stableDown_ && !ignored_;
    if (event.down) {
      // 松开等待消抖期间冻结按住时间，避免组合键误判。
      event.heldMs = (rawDown_ ? now : rawChangedAt_) - pressedAt_;
    }
    return event;
  }

  bool idle() const { return !rawDown_ && !stableDown_; }
  bool rawActive() const { return rawDown_ && !ignored_; }

 private:
  bool readDown() const { return digitalRead(pin_) == LOW; }
  const int pin_;
  bool rawDown_ = false;
  bool stableDown_ = false;
  bool ignored_ = false;
  uint32_t rawChangedAt_ = 0;
  uint32_t pressedAt_ = 0;
};
