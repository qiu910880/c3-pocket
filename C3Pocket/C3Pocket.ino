#include <Wire.h>
#include <Preferences.h>
#include <esp_random.h>
#include "Art.h"
#include "Games.h"

namespace {
constexpr uint32_t kSplashMs = 3000;
constexpr uint32_t kReadyMs = 1050;
constexpr uint32_t kRepeatStartMs = 400;
constexpr uint32_t kRepeatMs = 175;
constexpr char kNvsNamespace[] = "c3pocket";

enum class Screen : uint8_t { Splash, Menu, Ready, Playing, Result };

class Pocket {
 public:
  void begin();
  void tick();

 private:
  void showMenu(uint32_t now);
  void prepareGame(uint32_t now);
  void finishGame(uint32_t now);
  void updateInput(const ButtonEvent& event, const ButtonEvent& right, uint32_t now, uint32_t bothHeldMs);
  void render(uint32_t now, uint32_t bothHeldMs);
  void drawSplash(uint32_t elapsed);
  void drawMenu(uint32_t now);
  void drawCard(uint8_t index, int offset);
  void drawResult(uint32_t elapsed);
  void drawProgress(int x, int y, int width, uint32_t elapsed, uint32_t total);
  void label(int x, int y, const char* value, int size = 1);
  void center(int y, const char* value, int size = 1);

  Adafruit_SSD1306 oled_{Config::kWidth, Config::kHeight, &Wire,
                         Config::kOledReset, Config::kI2cHz, Config::kI2cHz};
  Button buttonA_{Config::kButtonA};
  Button buttonB_{Config::kButtonB};
  Games games_;
  uint32_t records_[kGameCount];
  Screen screen_ = Screen::Splash;
  uint32_t enteredAt_ = 0, frameAt_ = 0, stepAt_ = 0, menuAt_ = 0;
  uint32_t nextRepeatAt_ = 0;
  float menuX_ = 0;
  uint8_t selected_ = 0, framePhase_ = 0;
  bool displayReady_ = false, exitChord_ = false, menuRepeat_ = false;
  bool newBest_ = false, saveFailed_ = false;
};

void Pocket::begin() {
  const uint32_t now = millis();
  buttonA_.begin(now);
  buttonB_.begin(now);
  randomSeed(esp_random());

  // 先探测地址，再传入 periphBegin=false，避免 SSD1306 重新配置 Wire 引脚。
  if (!Wire.begin(Config::kSda, Config::kScl, Config::kI2cHz)) return;
  Wire.setTimeOut(15);
  Wire.beginTransmission(Config::kOledAddress);
  if (Wire.endTransmission() != 0) return;
  if (!oled_.begin(SSD1306_SWITCHCAPVCC, Config::kOledAddress, true, false)) return;
  oled_.setTextWrap(false);
  oled_.setTextColor(SSD1306_WHITE);

  // 首次启动没有命名空间时使用空记录，读取不创建或写入 NVS。
  Preferences store;
  const bool opened = store.begin(kNvsNamespace, true);
  for (uint8_t i = 0; i < kGameCount; ++i) {
    const char* key = kGames[i].recordKey;
    records_[i] = opened && key ? store.getUInt(key, Config::kNoRecord) : Config::kNoRecord;
  }
  if (opened) store.end();
  enteredAt_ = frameAt_ = millis();
  displayReady_ = true;
}

void Pocket::showMenu(uint32_t now) {
  screen_ = Screen::Menu;
  enteredAt_ = now;
  menuX_ = selected_ * Config::kWidth;
  menuAt_ = now;
  exitChord_ = menuRepeat_ = false;
  buttonA_.ignoreUntilRelease();
  buttonB_.ignoreUntilRelease();
}

void Pocket::prepareGame(uint32_t now) {
  screen_ = Screen::Ready;
  enteredAt_ = now;
  buttonA_.ignoreUntilRelease();
  buttonB_.ignoreUntilRelease();
}

void Pocket::finishGame(uint32_t now) {
  // 结束一刻还在按的键不会触发重试或返回，另一枚键仍可立即操作。
  buttonA_.ignoreUntilRelease();
  buttonB_.ignoreUntilRelease();
  screen_ = Screen::Result;
  enteredAt_ = now;
  newBest_ = saveFailed_ = false;
  if (games_.falseStart()) return;

  const uint32_t score = games_.score();
  uint32_t& best = records_[selected_];
  const bool reflex = selected_ == uint8_t(GameId::Reflex);
  newBest_ = best == Config::kNoRecord || (reflex ? score < best : score > best);
  if (!newBest_) return;
  Preferences store;
  if (store.begin(kNvsNamespace, false)) {
    saveFailed_ = store.putUInt(kGames[selected_].recordKey, score) != sizeof(score);
    store.end();
  } else {
    saveFailed_ = true;
  }
  if (!saveFailed_) best = score;
}

void Pocket::updateInput(const ButtonEvent& event, const ButtonEvent& right, uint32_t now,
                         uint32_t bothHeldMs) {
  switch (screen_) {
    case Screen::Splash:
      if (now - enteredAt_ >= kSplashMs ||
          (now - enteredAt_ >= 300 && (event.pressed || right.pressed))) showMenu(now);
      break;
    case Screen::Menu:
      if (event.pressed) {
        prepareGame(now);
      } else if (right.pressed || (menuRepeat_ && right.down && timeReached(now, nextRepeatAt_))) {
        selected_ = (selected_ + 1) % kGameCount;
        menuRepeat_ = true;
        nextRepeatAt_ = now + (right.pressed ? kRepeatStartMs : kRepeatMs);
      } else if (right.released) {
        menuRepeat_ = false;
      }
      break;
    case Screen::Ready:
      if (right.pressed) {
        showMenu(now);
      } else if (buttonA_.idle() && buttonB_.idle() &&
                 (now - enteredAt_ >= kReadyMs || (event.released && now - enteredAt_ >= 250))) {
        games_.start(static_cast<GameId>(selected_), now);
        screen_ = Screen::Playing;
        stepAt_ = now + Config::kStepMs;
      }
      break;
    case Screen::Playing:
      // 第二键刚触发但尚在消抖时，避免第一键抢先派发成游戏动作。
      if ((event.down || right.down) && buttonA_.rawActive() && buttonB_.rawActive()) exitChord_ = true;
      if (exitChord_) {
        stepAt_ = now + Config::kStepMs;
        if (bothHeldMs >= Config::kExitMs) {
          showMenu(now);
        } else if (buttonA_.idle() && buttonB_.idle()) {
          exitChord_ = false;
          games_.resume(now);
        }
        break;
      }
      games_.input(event, right);
      break;
    case Screen::Result:
      if (right.pressed) {
        showMenu(now);
      } else if (event.pressed) {
        prepareGame(now);
      }
      break;
  }
}

void Pocket::tick() {
  if (!displayReady_) {
    yield();
    return;
  }
  const uint32_t now = millis();
  const ButtonEvent event = buttonA_.sample(now);
  const ButtonEvent right = buttonB_.sample(now);
  // 组合键从较晚按下的那枚键开始计时，单独按住方向键不会退出。
  const uint32_t bothHeldMs = event.down && right.down ? min(event.heldMs, right.heldMs) : 0;
  updateInput(event, right, now, bothHeldMs);
  if (screen_ == Screen::Playing && !exitChord_) {
    // 100 Hz 固定物理步，刷新允许跳帧。补步设上限，避免 I2C 卡顿后长时间追帧。
    uint8_t steps = 0;
    while (!games_.ended() && timeReached(now, stepAt_) && steps < 5) {
      games_.step(event.down, right.down);
      stepAt_ += Config::kStepMs;
      ++steps;
    }
    if (timeReached(now, stepAt_)) stepAt_ = now + Config::kStepMs;
    if (games_.ended()) finishGame(now);
  }

  if (timeReached(now, frameAt_)) {
    if (now - frameAt_ >= 34) frameAt_ = now;
    frameAt_ += (++framePhase_ == 3) ? 34 : 33;
    if (framePhase_ == 3) framePhase_ = 0;
    render(now, bothHeldMs);
    oled_.display();
    const uint32_t presentedAt = millis();
    if (screen_ == Screen::Playing && !exitChord_ && games_.presented(now, presentedAt)) {
      // GO 首帧发完时已按住 A 视为抢跑，避免 OLED 刷新盲区产生零分。
      buttonA_.captureRaw(presentedAt - 1);
    }
  }
  yield();
}

void Pocket::label(int x, int y, const char* value, int size) {
  oled_.setTextSize(size);
  oled_.setCursor(x, y);
  oled_.print(value);
  oled_.setTextSize(1);
}

void Pocket::center(int y, const char* value, int size) {
  label((int(Config::kWidth) - int(strlen(value)) * 6 * size) / 2, y, value, size);
}

void Pocket::drawProgress(int x, int y, int width, uint32_t elapsed, uint32_t total) {
  oled_.drawRect(x, y, width, 4, SSD1306_WHITE);
  const int fill = min(elapsed, total) * (width - 2) / total;
  if (fill) oled_.fillRect(x + 1, y + 1, fill, 2, SSD1306_WHITE);
}

void Pocket::drawSplash(uint32_t elapsed) {
  const int lift = 7 - min(elapsed, uint32_t(350)) * 7 / 350;
  oled_.drawBitmap(9, 4 + lift, Art::pocket, 16, 14, SSD1306_WHITE);
  if (elapsed < 480) oled_.drawFastHLine(12, 7 + elapsed / 80 + lift, 10, SSD1306_BLACK);
  label(32, 1 + lift, "QiuQiu", 2);
  label(52, 17, "C3 GAME");
  drawProgress(14, 27, 100, elapsed, kSplashMs);
}

void Pocket::drawCard(uint8_t index, int offset) {
  // 绘图库按屏幕边界裁切；关闭文字换行后卡片可以在边缘平滑滑入。
  const GameInfo& info = kGames[index];
  oled_.drawRoundRect(offset + 1, 1, 126, 19, 4, SSD1306_WHITE);
  oled_.fillRect(offset + 6, 4, 11, 13, SSD1306_WHITE);
  oled_.drawBitmap(offset + 8, 7, info.icon, 8, info.iconHeight, SSD1306_BLACK);
  label(offset + 23, 7, info.name);
  for (uint8_t i = 0; i < kGameCount; ++i) {
    const int x = offset + 100 + i % 5 * 4;
    const int y = 7 + i / 5 * 5;
    if (i == index) oled_.fillRect(x, y, 3, 3, SSD1306_WHITE);
    else oled_.drawPixel(x + 1, y + 1, SSD1306_WHITE);
  }
}

void Pocket::drawMenu(uint32_t now) {
  constexpr float stripWidth = kGameCount * Config::kWidth;
  const float target = selected_ * Config::kWidth;
  float remaining = target - menuX_;
  if (remaining < 0) remaining += stripWidth;
  const float dt = min(now - menuAt_, uint32_t(40));
  menuAt_ = now;
  // 始终从正在显示的位置续滑，连按只改变目标；靠近目标时减速。
  menuX_ += min(remaining, dt * min(0.24f + remaining * 0.009f, 3.2f));
  if (menuX_ >= stripWidth) menuX_ -= stripWidth;
  const int position = int(menuX_ + 0.5f) % int(stripWidth);
  const uint8_t first = position / Config::kWidth;
  const int shift = position % Config::kWidth;
  drawCard(first, -shift);
  if (shift) drawCard((first + 1) % kGameCount, Config::kWidth - shift);
  label(8, 23, "B NEXT");
  label(84, 23, "A OPEN");
  const int cursor = 49 + int(now / 90 % 4);
  if (!shift) {
    oled_.drawPixel(cursor, 25, SSD1306_WHITE);
    oled_.drawPixel(cursor + 1, 26, SSD1306_WHITE);
    oled_.drawPixel(cursor, 27, SSD1306_WHITE);
  }
}

void Pocket::drawResult(uint32_t elapsed) {
  const bool reflex = selected_ == uint8_t(GameId::Reflex);
  const uint32_t best = records_[selected_];
  char line[22];
  if (games_.falseStart()) {
    center(0, "TOO EARLY");
  } else {
    snprintf(line, sizeof(line), "%s %lu%s", reflex ? "Time" : "Score",
             static_cast<unsigned long>(games_.score()), reflex ? "ms" : "");
    label(1, 0, line);
  }
  if (best == Config::kNoRecord) {
    label(1, 9, "Best --");
  } else {
    snprintf(line, sizeof(line), "Best %lu%s", static_cast<unsigned long>(best), reflex ? "ms" : "");
    label(1, 9, line);
  }
  if (saveFailed_) label(108, 0, "ERR");
  else if (newBest_ && (elapsed >= 520 || (elapsed / 130) % 2 == 0)) label(108, 0, "NEW");
  const int rule = min(elapsed, uint32_t(240)) * 128 / 240;
  oled_.drawFastHLine((128 - rule) / 2, 18, rule, SSD1306_WHITE);
  label(8, 23, "B MENU");
  label(78, 23, "A RETRY");
}

void Pocket::render(uint32_t now, uint32_t bothHeldMs) {
  oled_.clearDisplay();
  const uint32_t elapsed = now - enteredAt_;
  switch (screen_) {
    case Screen::Splash:
      drawSplash(elapsed);
      break;
    case Screen::Menu:
      drawMenu(now);
      break;
    case Screen::Ready:
      center(1, kGames[selected_].name);
      oled_.drawFastHLine(0, 10, Config::kWidth, SSD1306_WHITE);
      center(13, kGames[selected_].instruction);
      if (elapsed >= kReadyMs) center(24, "RELEASE BUTTONS");
      else drawProgress(26, 26, 76, elapsed, kReadyMs);
      break;
    case Screen::Playing:
      if (exitChord_) {
        center(2, "HOLD A+B TO EXIT");
        drawProgress(13, 13, 102, bothHeldMs, Config::kExitMs);
        center(22, "RELEASE TO RESUME");
      } else {
        games_.draw(oled_, now);
      }
      break;
    case Screen::Result:
      drawResult(elapsed);
      break;
  }
}

Pocket pocket;
}

void setup() { pocket.begin(); }
void loop() { pocket.tick(); }
