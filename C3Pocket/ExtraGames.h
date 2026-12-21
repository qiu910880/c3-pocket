#pragma once
#include <Adafruit_SSD1306.h>
#include "Button.h"

enum class ExtraGame : uint8_t { Morse, Ricochet, Orbit, Echo, Angler };

class ExtraGames {
 public:
  void start(ExtraGame id);
  void input(const ButtonEvent& event, const ButtonEvent& right = {});
  void step(bool held, bool rightHeld = false);
  void draw(Adafruit_SSD1306& screen) const;
  void presented();
  bool ended() const { return ended_; }
  uint32_t score() const { return score_; }

 private:
  void addScore(uint32_t points = 1);
  void inputMorse(const ButtonEvent& event, const ButtonEvent& right);
  char decodeMorse() const;
  void stepRicochet(bool leftHeld, bool rightHeld);
  void stepOrbit(bool held);
  void startOrbitFlight();
  void stepEcho();
  void inputEcho(const ButtonEvent& event, const ButtonEvent& right);
  void stepAngler(bool reel, bool slack);
  void inputAngler(const ButtonEvent& event, const ButtonEvent& right);
  void missFish();
  void drawMorse(Adafruit_SSD1306& screen) const;
  void drawRicochet(Adafruit_SSD1306& screen) const;
  void drawOrbit(Adafruit_SSD1306& screen) const;
  void drawEcho(Adafruit_SSD1306& screen) const;
  void drawAngler(Adafruit_SSD1306& screen) const;

  ExtraGame id_ = ExtraGame::Morse;
  bool ended_ = false;
  uint32_t score_ = 0;
  uint16_t visualTick_ = 0;

  char morse_[6] = {}, morseOutput_[49] = {};
  uint8_t morseLength_ = 0, morseOutputLength_ = 0, morseFlash_ = 0;
  bool morseInvalid_ = false;

  // 反弹球使用像素坐标。Orbit Hook 单独维护锚点和局部镜头坐标。
  float ballX_ = 64, ballY_ = 12, ballVx_ = 0, ballVy_ = 0;
  float paddle_ = 64;
  float trailX_[2] = {64, 64}, trailY_[2] = {12, 12}, impactX_ = 0;
  uint8_t ricochetLives_ = 3, serveTicks_ = 90, impactTicks_ = 0;
  enum class OrbitPhase : uint8_t { Ready, Flight, Hooked };
  OrbitPhase orbitPhase_ = OrbitPhase::Ready;
  float shipX_ = 14, shipY_ = 20, shipVx_ = 0.90f;
  float hookX_ = 0, hookY_ = 0, targetX_ = 42, targetY_ = 19, angle_ = 0;
  uint8_t orbitLives_ = 3;
  bool launchQueued_ = false, firstAnchor_ = true;

  // 每个信号用一位存储。计时统一按 10 ms 物理步递减。
  enum class EchoPhase : uint8_t { Watch, Flash, Gap, Reply, Next };
  EchoPhase echoPhase_ = EchoPhase::Watch;
  uint32_t pattern_ = 0;
  uint8_t patternLength_ = 2, signalIndex_ = 0;
  uint16_t echoTicks_ = 50;
  bool replyPressed_ = false;

  enum class FishPhase : uint8_t { Cast, Wait, Nibble, Pause, Bite, Fight, Caught, Missed };
  FishPhase fishPhase_ = FishPhase::Cast;
  uint16_t fishTicks_ = 0;
  uint8_t nibblesLeft_ = 0, streak_ = 0, fishLives_ = 3, species_ = 0;
  float fishTension_ = 0, fishReel_ = 0;
  bool biteShown_ = false;
};
