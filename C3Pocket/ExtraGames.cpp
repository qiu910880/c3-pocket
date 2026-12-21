#include "ExtraGames.h"
#include "Art.h"

namespace {
constexpr int kPaddleY = 28;
constexpr int kPaddleHalfWidth = 17;
constexpr float kBallLeft = 1.0f, kBallRight = 126.0f;
constexpr float kOrbitX = 11.0f, kOrbitY = 7.0f;
constexpr uint32_t kDashMs = 300;
constexpr uint8_t kMaxPattern = 24;
constexpr uint32_t kMorseEditMs = 550;
constexpr const char* kMorseSymbols[] = {
  ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..",
  "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-",
  "-.--", "--..", "-----", ".----", "..---", "...--", "....-", ".....", "-....",
  "--...", "---..", "----."
};
constexpr const char* kFishNames[] = {"MINNOW", "BASS", "PIKE"};

void centered(Adafruit_SSD1306& s, int y, const char* text) {
  s.setCursor((128 - int(strlen(text)) * 6) / 2, y);
  s.print(text);
}
}

void ExtraGames::start(ExtraGame id) {
  *this = ExtraGames{};
  id_ = id;
}

void ExtraGames::addScore(uint32_t points) {
  score_ += min(points, Config::kNoRecord - 1 - score_);
}

void ExtraGames::input(const ButtonEvent& event, const ButtonEvent& right) {
  if (ended_) return;
  if (id_ == ExtraGame::Morse) {
    inputMorse(event, right);
  } else if (id_ == ExtraGame::Echo) {
    inputEcho(event, right);
  } else if (id_ == ExtraGame::Angler && !(event.down && right.down)) {
    inputAngler(event, right);
  }
}

void ExtraGames::step(bool held, bool rightHeld) {
  if (ended_) return;
  ++visualTick_;
  switch (id_) {
    case ExtraGame::Morse:
      if (morseFlash_) --morseFlash_;
      break;
    case ExtraGame::Ricochet: stepRicochet(held, rightHeld); break;
    case ExtraGame::Orbit:
      if (!(held && rightHeld)) stepOrbit(held || rightHeld);
      break;
    case ExtraGame::Echo: stepEcho(); break;
    case ExtraGame::Angler:
      if (!(held && rightHeld)) stepAngler(held, rightHeld);
      break;
  }
}

char ExtraGames::decodeMorse() const {
  for (uint8_t i = 0; i < 36; ++i) {
    if (strcmp(morse_, kMorseSymbols[i]) == 0) return i < 26 ? 'A' + i : '0' + i - 26;
  }
  return '\0';
}

void ExtraGames::inputMorse(const ButtonEvent& event, const ButtonEvent& right) {
  const ButtonEvent* key = right.released ? &right : event.released ? &event : nullptr;
  if (!key) return;
  const bool dash = key == &right;
  morseInvalid_ = false;
  if (key->heldMs < kMorseEditMs) {
    if (morseLength_ < sizeof(morse_) - 1) {
      morse_[morseLength_++] = dash ? '-' : '.';
      morse_[morseLength_] = '\0';
    }
    return;
  }
  if (!dash) {
    if (morseLength_) {
      morse_[--morseLength_] = '\0';
    } else if (morseOutputLength_) {
      morseOutput_[--morseOutputLength_] = '\0';
    }
    return;
  }
  const char value = morseLength_ ? decodeMorse() : ' ';
  if (!value) {
    morseInvalid_ = true;
    return;
  }
  if (morseOutputLength_ == sizeof(morseOutput_) - 1) {
    // 缓冲区满后保留最近的字符，屏幕始终显示输出末尾。
    memmove(morseOutput_, morseOutput_ + 1, --morseOutputLength_);
  }
  morseOutput_[morseOutputLength_++] = value;
  morseOutput_[morseOutputLength_] = '\0';
  morseFlash_ = 18;
  morse_[0] = '\0';
  morseLength_ = 0;
}

void ExtraGames::stepRicochet(bool leftHeld, bool rightHeld) {
  // 组合退出手势期间冻结球和挡板，避免玩家在退出途中丢球。
  if (leftHeld && rightHeld) return;
  if (impactTicks_) --impactTicks_;
  const int direction = int(rightHeld) - int(leftHeld);
  paddle_ = constrain(paddle_ + direction * 1.55f,
                      float(kPaddleHalfWidth), float(127 - kPaddleHalfWidth));

  if (serveTicks_) {
    // 发球前可先调挡板位置，提示结束后球从挡板正上方落下。
    ballX_ = paddle_;
    if (--serveTicks_ == 0) {
      ballVx_ = paddle_ < 64 ? 0.28f : -0.28f;
      ballVy_ = 0.32f;
      trailX_[0] = trailX_[1] = ballX_;
      trailY_[0] = trailY_[1] = ballY_;
    }
    return;
  }

  if (visualTick_ % 4 == 0) {
    trailX_[1] = trailX_[0];
    trailY_[1] = trailY_[0];
    trailX_[0] = ballX_;
    trailY_[0] = ballY_;
  }
  const float oldY = ballY_;
  ballX_ += ballVx_;
  ballY_ += ballVy_;
  if (ballX_ < kBallLeft || ballX_ > kBallRight) {
    const float wall = ballX_ < kBallLeft ? kBallLeft : kBallRight;
    ballX_ = 2 * wall - ballX_;
    ballVx_ = -ballVx_;
  }
  if (ballY_ <= 10) {
    ballY_ = 10;
    ballVy_ = -ballVy_;
  }
  if (oldY < kPaddleY - 1 && ballY_ >= kPaddleY - 1) {
    const float impact = ballX_ - paddle_;
    if (fabsf(impact) > kPaddleHalfWidth + 1) {
      if (--ricochetLives_ == 0) {
        ended_ = true;
      } else {
        ballX_ = paddle_;
        ballY_ = 12;
        serveTicks_ = 90;
      }
      return;
    }
    addScore();
    impactX_ = ballX_;
    impactTicks_ = 15;
    ballY_ = kPaddleY - 1;
    ballVy_ = -(0.32f + min(score_, uint32_t(24)) * 0.010f);
    ballVx_ = constrain(ballVx_ * 0.36f + impact * 0.040f, -0.76f, 0.76f);
    if (fabsf(ballVx_) < 0.15f) ballVx_ = ballVx_ < 0 ? -0.15f : 0.15f;
  }
}

void ExtraGames::startOrbitFlight() {
  shipX_ = 14;
  shipY_ = 20;
  shipVx_ = 0.90f;
  targetX_ = 42;
  targetY_ = 20;
  orbitPhase_ = OrbitPhase::Ready;
  firstAnchor_ = true;
  launchQueued_ = false;
}

void ExtraGames::stepOrbit(bool held) {
  constexpr float launchAngle = 4.712389f;
  if (orbitPhase_ == OrbitPhase::Ready) {
    if (held) orbitPhase_ = OrbitPhase::Flight;
    return;
  }
  if (orbitPhase_ == OrbitPhase::Hooked) {
    // 松开即预约发射，到达向右的切线自动脱钩，不要求卡住某一帧。
    launchQueued_ |= !held;
    const float next = angle_ + 0.085f + min(score_, uint32_t(18)) * 0.0012f;
    if (launchQueued_ && angle_ <= launchAngle && next >= launchAngle) {
      shipX_ = hookX_;
      shipY_ = hookY_ - kOrbitY;
      shipVx_ = 0.97f + min(score_, uint32_t(20)) * 0.020f;
      orbitPhase_ = OrbitPhase::Flight;
    } else {
      angle_ = next >= TWO_PI ? next - TWO_PI : next;
      shipX_ = hookX_ + cosf(angle_) * kOrbitX;
      shipY_ = hookY_ + sinf(angle_) * kOrbitY;
    }
  } else {
    shipX_ += shipVx_;
    // 接钩区覆盖切线高度，并给按住键留下约 200–300 ms 的水平窗口。
    if (held && fabsf(shipX_ - targetX_) <= 14 && fabsf(shipY_ - targetY_) <= 12) {
      hookX_ = targetX_;
      hookY_ = targetY_;
      angle_ = atan2f((shipY_ - hookY_) / kOrbitY, (shipX_ - hookX_) / kOrbitX);
      if (angle_ < 0) angle_ += TWO_PI;
      orbitPhase_ = OrbitPhase::Hooked;
      launchQueued_ = false;
      if (!firstAnchor_) addScore();
      firstAnchor_ = false;
      targetX_ = hookX_ + random(34, 52);
      targetY_ = random(19, 22);
    } else if (shipX_ > targetX_ + 14) {
      if (--orbitLives_ == 0) ended_ = true;
      else startOrbitFlight();
      return;
    }
  }
  // 镜头随前进方向滚动，全部坐标保持在短范围内。
  if (shipX_ > 54) {
    const float scroll = shipX_ - 54;
    shipX_ -= scroll;
    hookX_ -= scroll;
    targetX_ -= scroll;
  }
}

void ExtraGames::stepEcho() {
  if (--echoTicks_ != 0) return;
  switch (echoPhase_) {
    case EchoPhase::Watch:
      signalIndex_ = 0;
      // 每轮重新抽取整串信号，同时保证至少出现一个点和一个划。
      pattern_ = random(1, (1UL << patternLength_) - 1);
      echoPhase_ = EchoPhase::Flash;
      echoTicks_ = (pattern_ & 1) ? 65 : 28;
      break;
    case EchoPhase::Flash:
      echoPhase_ = EchoPhase::Gap;
      echoTicks_ = 23;
      break;
    case EchoPhase::Gap:
      if (++signalIndex_ == patternLength_) {
        signalIndex_ = 0;
        echoPhase_ = EchoPhase::Reply;
        echoTicks_ = 700;
        replyPressed_ = false;
      } else {
        echoPhase_ = EchoPhase::Flash;
        echoTicks_ = (pattern_ >> signalIndex_) & 1 ? 65 : 28;
      }
      break;
    case EchoPhase::Reply:
      ended_ = true;
      break;
    case EchoPhase::Next:
      echoPhase_ = EchoPhase::Watch;
      echoTicks_ = 45;
      break;
  }
}

void ExtraGames::inputEcho(const ButtonEvent& event, const ButtonEvent& right) {
  if (echoPhase_ != EchoPhase::Reply) return;
  if (event.pressed) replyPressed_ = true;
  // B 直接输入划，A 也可按住后松开输入划。
  if (!right.pressed && (!event.released || !replyPressed_)) return;
  replyPressed_ = false;
  const bool dash = right.pressed || event.heldMs >= kDashMs;
  if (dash != bool((pattern_ >> signalIndex_) & 1)) {
    ended_ = true;
    return;
  }
  if (++signalIndex_ == patternLength_) {
    addScore();
    if (patternLength_ == kMaxPattern) {
      ended_ = true;
      return;
    }
    ++patternLength_;
    echoPhase_ = EchoPhase::Next;
    echoTicks_ = 55;
  } else {
    echoTicks_ = 700;
  }
}

void ExtraGames::stepAngler(bool reel, bool slack) {
  if (fishPhase_ == FishPhase::Cast) return;
  // 鱼咬钩的操作窗口从首帧显示开始，补物理步不会提前消耗窗口。
  if (fishPhase_ == FishPhase::Bite && !biteShown_) return;
  if (fishPhase_ == FishPhase::Fight) {
    const bool surge = (fishTicks_ / 48) & 1;
    if (reel) {
      fishTension_ += surge ? 1.10f + species_ * 0.23f : 0.47f;
      fishReel_ += surge ? 0.56f : 1.05f;
    } else {
      fishTension_ = max(0.0f, fishTension_ - (slack ? 1.8f : 0.80f));
    }
    if (fishTension_ >= 100) {
      missFish();
      return;
    }
    if (fishReel_ >= 72 + species_ * 22) {
      if (streak_ < 99) ++streak_;
      addScore(1 + species_ + min(int(streak_) - 1, 4));
      fishPhase_ = FishPhase::Caught;
      fishTicks_ = 105;
      return;
    }
  }
  if (--fishTicks_ != 0) return;
  switch (fishPhase_) {
    case FishPhase::Wait:
    case FishPhase::Pause:
      if (nibblesLeft_) {
        --nibblesLeft_;
        fishPhase_ = FishPhase::Nibble;
        fishTicks_ = random(13, 24);
      } else {
        fishPhase_ = FishPhase::Bite;
        fishTicks_ = 85 - min(int(streak_), 12) * 3;
        biteShown_ = false;
      }
      break;
    case FishPhase::Nibble:
      fishPhase_ = FishPhase::Pause;
      fishTicks_ = random(32, 76);
      break;
    case FishPhase::Bite:
    case FishPhase::Fight:
      missFish();
      break;
    case FishPhase::Caught:
    case FishPhase::Missed:
      fishPhase_ = FishPhase::Cast;
      break;
    case FishPhase::Cast: break;
  }
}

void ExtraGames::missFish() {
  streak_ = 0;
  if (--fishLives_ == 0) {
    ended_ = true;
    return;
  }
  fishPhase_ = FishPhase::Missed;
  fishTicks_ = 85;
}

void ExtraGames::inputAngler(const ButtonEvent& event, const ButtonEvent& right) {
  if (fishPhase_ == FishPhase::Cast && right.pressed) {
    fishPhase_ = FishPhase::Wait;
    fishTicks_ = random(60, 151);
    nibblesLeft_ = random(0, 3);
    species_ = random(3);
  } else if (event.pressed && fishPhase_ == FishPhase::Bite && biteShown_) {
    fishPhase_ = FishPhase::Fight;
    fishTicks_ = 625 + 50 * species_;
    fishTension_ = 12;
    fishReel_ = 0;
  } else if (event.pressed && (fishPhase_ == FishPhase::Wait || fishPhase_ == FishPhase::Nibble ||
                              fishPhase_ == FishPhase::Pause || fishPhase_ == FishPhase::Bite)) {
    missFish();
  }
}

void ExtraGames::presented() {
  if (id_ == ExtraGame::Angler && fishPhase_ == FishPhase::Bite) biteShown_ = true;
}

void ExtraGames::draw(Adafruit_SSD1306& s) const {
  switch (id_) {
    case ExtraGame::Morse: drawMorse(s); break;
    case ExtraGame::Ricochet: drawRicochet(s); break;
    case ExtraGame::Orbit: drawOrbit(s); break;
    case ExtraGame::Echo: drawEcho(s); break;
    case ExtraGame::Angler: drawAngler(s); break;
  }
}

void ExtraGames::drawMorse(Adafruit_SSD1306& s) const {
  centered(s, 0, "HOLD A:DEL B:OK");
  s.drawFastHLine(0, 8, 128, SSD1306_WHITE);
  s.setCursor(1, 11);
  s.print(morseLength_ ? morse_ : "_");
  if (morseInvalid_) {
    s.setCursor(43, 11);
    s.print("INVALID");
  } else if (morseLength_) {
    char preview[] = {'>', ' ', decodeMorse(), '\0'};
    if (!preview[2]) preview[2] = '?';
    s.setCursor(43, 11);
    s.print(preview);
  }
  s.drawFastHLine(0, 21, 128, SSD1306_WHITE);
  s.setCursor(1, 24);
  const uint8_t start = morseOutputLength_ > 21 ? morseOutputLength_ - 21 : 0;
  s.print(morseOutput_ + start);
  const int tail = max(1, int(morseOutputLength_ - start) * 6 - 5);
  if (morseFlash_ || (visualTick_ / 45 & 1)) s.drawFastHLine(tail, 31, 5, SSD1306_WHITE);
}

void ExtraGames::drawRicochet(Adafruit_SSD1306& s) const {
  s.drawFastVLine(0, 9, 23, SSD1306_WHITE);
  s.drawFastVLine(127, 9, 23, SSD1306_WHITE);
  if (!serveTicks_) {
    for (int i = 0; i < 2; ++i) s.drawPixel(int(trailX_[i]), int(trailY_[i]), SSD1306_WHITE);
  }
  s.fillRect(int(paddle_) - kPaddleHalfWidth, kPaddleY, 2 * kPaddleHalfWidth + 1, 2, SSD1306_WHITE);
  s.drawFastHLine(int(ballX_) - 1, int(ballY_), 3, SSD1306_WHITE);
  s.drawFastVLine(int(ballX_), int(ballY_) - 1, 3, SSD1306_WHITE);
  for (uint8_t i = 0; i < ricochetLives_; ++i) s.fillRect(37 + i * 5, 1, 3, 3, SSD1306_WHITE);
  if (serveTicks_) {
    centered(s, 16, "GET READY");
    s.drawFastHLine(46, 25, (90 - serveTicks_) * 36 / 90, SSD1306_WHITE);
  } else if (ballVy_ > 0) {
    // 把不考虑边墙的交点折回屏幕范围，包含落地前可能发生的侧墙反弹。
    const float span = kBallRight - kBallLeft;
    const float x = ballX_ + ballVx_ * ((kPaddleY - 1 - ballY_) / ballVy_);
    float folded = fmodf(x - kBallLeft, 2 * span);
    if (folded < 0) folded += 2 * span;
    const int landingX = int(kBallLeft + min(folded, 2 * span - folded) + 0.5f);
    s.drawPixel(landingX, 30, SSD1306_WHITE);
    s.drawFastHLine(landingX - 1, 31, 3, SSD1306_WHITE);
  }
  if (impactTicks_) {
    const int spread = 2 + (15 - impactTicks_) / 2;
    const int y = 26 - (15 - impactTicks_) / 4;
    s.drawPixel(int(impactX_) - spread, y, SSD1306_WHITE);
    s.drawPixel(int(impactX_) + spread, y, SSD1306_WHITE);
  }
}

void ExtraGames::drawOrbit(Adafruit_SSD1306& s) const {
  for (uint8_t i = 0; i < orbitLives_; ++i) s.fillRect(37 + i * 5, 1, 3, 3, SSD1306_WHITE);
  const bool hooked = orbitPhase_ == OrbitPhase::Hooked;
  s.setCursor(89, 9);
  s.print(hooked ? (launchQueued_ ? "LAUNCH" : "LET GO") : "HOLD");
  s.drawCircle(int(targetX_), int(targetY_), 3 + (visualTick_ / 12 & 1), SSD1306_WHITE);
  s.drawPixel(int(targetX_), int(targetY_), SSD1306_WHITE);
  if (hooked) {
    s.drawLine(int(shipX_), int(shipY_), int(hookX_), int(hookY_), SSD1306_WHITE);
    s.fillRect(int(hookX_) - 1, int(hookY_) - 1, 3, 3, SSD1306_WHITE);
  } else if (orbitPhase_ == OrbitPhase::Flight) {
    const int offset = visualTick_ / 2 % 5;
    for (int x = int(shipX_) + 7 + offset; x < int(targetX_) - 4; x += 5) {
      s.drawPixel(x, int(shipY_), SSD1306_WHITE);
    }
  }
  s.fillRect(int(shipX_) - 1, int(shipY_) - 1, 3, 3, SSD1306_WHITE);
  s.drawPixel(int(shipX_) + 2, int(shipY_), SSD1306_WHITE);
}

void ExtraGames::drawEcho(Adafruit_SSD1306& s) const {
  const int progress = signalIndex_ * 44 / patternLength_;
  s.drawRect(37, 1, 46, 5, SSD1306_WHITE);
  if (progress) s.fillRect(38, 2, progress, 3, SSD1306_WHITE);
  if (echoPhase_ == EchoPhase::Reply) {
    centered(s, 12, "YOUR TURN");
    centered(s, 23, "A = .   B = -");
    return;
  }
  centered(s, 10, echoPhase_ == EchoPhase::Next ? "GOOD" : "WATCH");
  if (echoPhase_ == EchoPhase::Flash) {
    const int width = (pattern_ >> signalIndex_) & 1 ? 24 : 6;
    s.fillRect((128 - width) / 2, 22, width, 6, SSD1306_WHITE);
    s.drawFastHLine((128 - width) / 2, 30, width * echoTicks_ / (width == 24 ? 65 : 28),
                    SSD1306_WHITE);
  }
}

void ExtraGames::drawAngler(Adafruit_SSD1306& s) const {
  for (uint8_t i = 0; i < fishLives_; ++i) s.fillRect(37 + i * 5, 1, 3, 3, SSD1306_WHITE);
  if (fishPhase_ == FishPhase::Fight) {
    const bool surge = (fishTicks_ / 48) & 1;
    s.setCursor(1, 10);
    s.print(kFishNames[species_]);
    s.setCursor(53, 10);
    s.print(fishTension_ >= 71 ? "B: SLACK" : surge ? "PULL!" : "A: REEL");
    s.setCursor(1, 23);
    s.print("T");
    if (fishTension_ < 83 || (visualTick_ / 6 & 1)) s.drawRect(10, 24, 46, 6, SSD1306_WHITE);
    s.fillRect(11, 25, int(fishTension_ * 44 / 100), 4, SSD1306_WHITE);
    s.setCursor(64, 23);
    s.print("R");
    s.drawRect(73, 24, 53, 6, SSD1306_WHITE);
    s.fillRect(74, 25, int(fishReel_ * 51 / (72 + species_ * 22)), 4, SSD1306_WHITE);
    return;
  }
  const int wave = visualTick_ / 7 % 11;
  for (int x = wave - 11; x < 128; x += 11) s.drawFastHLine(x, 24, 7, SSD1306_WHITE);
  const int bobberY = fishPhase_ == FishPhase::Bite ? 28 :
                      fishPhase_ == FishPhase::Nibble ? 21 + (visualTick_ / 3 % 3) :
                      18 + (visualTick_ / 12 & 1);
  s.drawLine(4, 10, 35, 13, SSD1306_WHITE);
  s.drawFastVLine(35, 14, bobberY - 14, SSD1306_WHITE);
  s.fillRect(33, bobberY, 5, 3, SSD1306_WHITE);
  if (fishPhase_ == FishPhase::Caught) {
    s.drawBitmap(43, 12 + (visualTick_ / 8 % 3), Art::fish, 7, 7, SSD1306_WHITE);
    s.setCursor(58, 14);
    s.print("CAUGHT x");
    s.print(streak_);
  } else {
    s.setCursor(58, 14);
    switch (fishPhase_) {
      case FishPhase::Cast: s.print("B: CAST"); break;
      case FishPhase::Nibble: s.print("NIBBLE"); break;
      case FishPhase::Bite: s.print("A: HOOK!"); break;
      case FishPhase::Missed: s.print("MISSED"); break;
      default: s.print("WAIT"); break;
    }
  }
}
