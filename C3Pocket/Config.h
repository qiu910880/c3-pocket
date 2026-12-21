#pragma once
#include <Arduino.h>

namespace Config {
constexpr int kSda = 4;
constexpr int kScl = 5;
constexpr int kButtonA = 7;      // 外接左键，按钮闭合时接 GND。
constexpr int kButtonB = 6;      // 外接右键，按钮闭合时接 GND。
constexpr uint8_t kOledAddress = 0x3C;
constexpr int8_t kOledReset = -1;
constexpr uint16_t kWidth = 128;
constexpr uint16_t kHeight = 32;
constexpr uint32_t kI2cHz = 400000;

constexpr uint32_t kDebounceMs = 18;
constexpr uint32_t kExitMs = 1200;
constexpr uint32_t kStepMs = 10;
constexpr uint32_t kNoRecord = UINT32_MAX;

static_assert(kButtonA != kSda && kButtonA != kScl && kButtonA != kButtonB &&
              kButtonB != kSda && kButtonB != kScl, "Each button needs its own GPIO");
}

// 用差值判断时间，millis() 回绕时仍可正确处理短时间间隔。
inline bool timeReached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}
