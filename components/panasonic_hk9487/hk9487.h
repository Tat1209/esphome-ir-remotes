#pragma once
// 照明が今どうなっているかの想定と、目標に近づけるために次に送る信号の判断。
// 赤外線は送りっぱなしで実際の状態を読めないので、照明の動きをそのまま真似て計算する。
// 照明の仕様と、ここにある数値の根拠は docs/panasonic-hk9487.md にある。
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace esphome::panasonic_hk9487 {

// 付属リモコンのボタン。並びも実物と同じ(左上から右下へ)
enum Command : uint8_t { ON, OFF, WHITER, BRIGHTER, WARMER, DIMMER, FULL, NIGHT, SLEEP_TIMER, SET_CHANNEL };

// Command の順に、チャンネル1・2・3のコード
constexpr uint16_t CODES[][3] = {
    {0x90B4, 0x90AC, 0x90BC},  // ON           点灯(普段)
    {0x90F4, 0x90EC, 0x90FC},  // OFF          消灯
    {0x9C09, 0x9C29, 0x9C19},  // WHITER       白い色
    {0x9054, 0x904C, 0x905C},  // BRIGHTER     明るい
    {0x9C89, 0x9CA9, 0x9C99},  // WARMER       暖かい色
    {0x90D4, 0x90CC, 0x90DC},  // DIMMER       暗い
    {0x9034, 0x902C, 0x903C},  // FULL         全灯
    {0x9074, 0x906C, 0x907C},  // NIGHT        常夜灯
    {0x9C85, 0x9C55, 0x9CCD},  // SLEEP_TIMER  おやすみ30
    {0x9C5B, 0x9CDB, 0x9C3B},  // SET_CHANNEL  チャンネル確定
};

constexpr uint16_t ADDRESS = 0x344A;  // 家電協フォーマットのカスタマーコード

constexpr int MAX_BRIGHTNESS = 99;
constexpr int MAX_COLOR = 100;
constexpr int FULL_COLOR = 50;
constexpr int NIGHT_LEVELS = 6;  // 常夜灯の明るさ。1 が一番暗い

constexpr int BUTTON_FRAMES = 2;  // 明るさと色のほかのボタン。1回でも効くが、取りこぼしに備える
constexpr int EXTRA_FRAMES = 2;   // 端が目標のとき余分に送り、ずれていても端にそろえる
constexpr int SYNC_FRAMES = 23;   // どこにいても端に着く回数

constexpr uint32_t FRAME_PERIOD_MS = 125;  // 長押し中のフレームの間隔
constexpr uint32_t STEP_MS = 25;           // 長押し中に、照明が1段進む時間
constexpr uint32_t HOLD_LIMIT_MS = 200;    // これより間があくと、照明は押し直したとみなす
constexpr uint32_t PRESS_GAP_MS = 300;     // 続きの長押しと判定されないためにあける時間
constexpr uint32_t FADE_MS = 3000;         // 点灯・常夜灯のフェードが終わるまで

// 送信データ。コードの2バイト + その XOR。channel は 0〜2(チャンネル1〜3)
inline std::array<uint8_t, 3> payload(Command command, uint8_t channel) {
  const uint16_t code = CODES[command][channel];
  const uint8_t high = code >> 8, low = code & 0xFF;
  return {high, low, static_cast<uint8_t>(high ^ low)};
}

// 色ごとの明るさの上限
inline int brightness_cap(int color) {
  return static_cast<int>(roundf(MAX_BRIGHTNESS - 37.5f * logf(1.0f + std::abs(color - FULL_COLOR) / 50.0f)));
}

// frames 回続けて送ったときに進む段数。1回なら単押し(1段)、2回目からは5段ずつ
constexpr int steps_of(int frames) { return 5 * frames - 4; }

constexpr bool is_adjustment(Command command) {
  return command == WHITER || command == BRIGHTER || command == WARMER || command == DIMMER;
}

enum class Mode : uint8_t { UNKNOWN, OFF, NIGHT, NORMAL };

struct Goal {
  Mode mode;
  float brightness{1.0f};  // 0〜1。1 がその色で一番明るい
  float warmth{0.0f};      // 0(いちばん白)〜1(いちばん電球色)
};

class Model {
 public:
  // ---- 目標を決めて、そこまで動かす ----

  void request(const Goal &goal) {
    this->goal_mode_ = goal.mode;
    // 消灯は、もう消えている想定でも必ず送る(実機リモコンで点けたあとでも消せるように)
    if (goal.mode == Mode::OFF)
      this->mode_ = Mode::UNKNOWN;
    this->goal_percent_ = std::clamp(static_cast<int>(roundf(goal.brightness * 100.0f)), 1, 100);
    this->goal_color_ = std::clamp(static_cast<int>(roundf(goal.warmth * MAX_COLOR)), 0, MAX_COLOR);
  }

  // 次に送る信号を command と frames に入れる。もう目標どおりなら false
  bool plan() {
    if (this->mode_ != this->goal_mode_) {
      return this->send_(this->goal_mode_ == Mode::OFF     ? OFF
                         : this->goal_mode_ == Mode::NIGHT ? NIGHT
                                                           : ON,
                         BUTTON_FRAMES);
    }
    if (this->mode_ == Mode::NIGHT)
      return this->plan_night_();
    if (this->mode_ != Mode::NORMAL)
      return false;
    if (!this->state_.brightness_known)
      return this->send_(DIMMER, SYNC_FRAMES);
    if (!this->state_.color_known)
      return this->send_(WHITER, SYNC_FRAMES);
    // 明るさの上限が色で決まるので、色が先
    return this->approach_(this->state_.color, this->goal_color_, MAX_COLOR, WARMER, WHITER) ||
           this->approach_(this->actual_brightness_(), this->goal_brightness_(), this->cap_(), BRIGHTER, DIMMER);
  }

  // 再起動の前から常夜灯だったとき。信号は送らない
  void assume_night() { this->mode_ = Mode::NIGHT; }

  // 想定を捨てる。次の plan() で、点灯してから明るさと色を端に合わせ直す
  void forget() {
    this->mode_ = Mode::UNKNOWN;
    this->state_.brightness_known = this->state_.color_known = false;
    this->memory_ = this->state_;
  }

  // ---- 常夜灯の明るさ ----
  // 普段の明るさとは別に、照明が覚えている。常夜灯の間しか変えられない

  // 次に常夜灯で plan() を呼んだときに合わせる段(1〜6)。0 なら合わせない
  void set_night_goal(int level) { this->night_goal_ = level; }
  bool night_pending() const { return this->mode_ == Mode::NIGHT && this->night_goal_ != 0; }
  int night_goal() const { return this->night_goal_; }
  // いまの段。わからなければ 0
  int night_level() const { return this->night_low_ == this->night_high_ ? this->night_low_ : 0; }
  void restore_night(int level) { this->night_low_ = this->night_high_ = level; }
  void forget_night() {
    this->night_low_ = 1;
    this->night_high_ = NIGHT_LEVELS;
  }

  // ---- リモコンのボタン ----

  // 1回押す信号を command と frames に入れる
  void press(Command command) {
    if (this->mode_ == Mode::NIGHT && (command == BRIGHTER || command == DIMMER))
      this->night_goal_ = 0;
    this->send_(command, is_adjustment(command) ? 1 : BUTTON_FRAMES);
  }

  // 押し続けている間、1フレーム送るたびに呼ぶ。first は押し始めの1回。
  // 送る間隔は揺れるので、進んだ段数は回数ではなく、かかった時間で数える
  void held(Command command, bool first, uint32_t now) {
    if (first || now - this->hold_last_ >= HOLD_LIMIT_MS) {
      this->hold_from_ = now;
      this->hold_steps_ = 0;
    }
    this->hold_last_ = now;
    const int steps = 1 + (now - this->hold_from_ + STEP_MS / 2) / STEP_MS;
    this->adjust_(command, steps - this->hold_steps_, steps);
    this->hold_steps_ = steps;
    this->busy_(now, PRESS_GAP_MS);
  }

  // 明るさや色が、その方向の端にいるか
  bool at_end(Command command) const {
    if (this->mode_ != Mode::NORMAL)
      return false;
    switch (command) {
      case BRIGHTER:
        return this->known() && this->actual_brightness_() == this->cap_();
      case DIMMER:
        return this->state_.brightness_known && this->state_.brightness == 0;
      case WARMER:
        return this->state_.color_known && this->state_.color == MAX_COLOR;
      default:
        return this->state_.color_known && this->state_.color == 0;
    }
  }

  // ---- 送信 ----

  // command と frames を送った直後に呼び、照明がそのとおり動いたものとして想定を更新する
  void sent(uint32_t now) {
    this->busy_(now, (this->frames > 1 ? this->frames * FRAME_PERIOD_MS : 0) + PRESS_GAP_MS);
    switch (this->command) {
      case ON:
        this->mode_ = Mode::NORMAL;
        this->state_ = this->memory_;
        this->busy_(now, FADE_MS);
        break;
      case NIGHT:
        this->mode_ = Mode::NIGHT;
        this->busy_(now, FADE_MS);
        break;
      case OFF:
        this->mode_ = Mode::OFF;
        break;
      case FULL:
        // 点いているときは瞬時に変わる。記憶(点灯で戻る値)は変わらない
        if (this->mode_ != Mode::NORMAL)
          this->busy_(now, FADE_MS);
        this->mode_ = Mode::NORMAL;
        this->state_ = {MAX_BRIGHTNESS, FULL_COLOR, true, true};
        break;
      case SLEEP_TIMER:
      case SET_CHANNEL:
        break;
      default:
        this->adjust_(this->command, steps_of(this->frames), steps_of(this->frames));
    }
  }

  // 前の送信やフェードが終わっているか
  bool ready(uint32_t now) const { return now - this->busy_from_ >= this->busy_ms_; }

  // ---- いまの想定 ----

  Mode mode() const { return this->mode_; }
  Mode goal_mode() const { return this->goal_mode_; }
  bool known() const { return this->state_.brightness_known && this->state_.color_known; }
  float warmth() const { return static_cast<float>(this->state_.color) / MAX_COLOR; }
  // goal_brightness_() の逆。この値を目標にすると、いまの明るさのままになる
  float brightness() const {
    return (roundf(this->actual_brightness_() * 99.0f / this->cap_()) + 1.0f) / 100.0f;
  }

  std::string describe() const {
    switch (this->mode_) {
      case Mode::UNKNOWN:
        return "unknown";
      case Mode::OFF:
        return "off";
      default:
        break;
    }
    char text[64];
    if (this->mode_ == Mode::NIGHT) {
      snprintf(text, sizeof(text), "night, level %d-%d", this->night_low_, this->night_high_);
      return text;
    }
    snprintf(text, sizeof(text), "brightness %d/%d (requested %d), color %d%s", this->actual_brightness_(),
             this->cap_(), this->state_.brightness, this->state_.color, this->known() ? "" : ", not synced");
    return text;
  }

  Command command{OFF};
  int frames{0};

 protected:
  struct State {
    int brightness{0};  // 頼まれた明るさ。色の上限を超えていることがある
    int color{0};
    bool brightness_known{false};
    bool color_known{false};
  };

  bool send_(Command command, int frames) {
    this->command = command;
    this->frames = frames;
    return true;
  }

  // 差が大きければ長押しで近づけ、残りは単押しで合わせる
  bool approach_(int current, int target, int end, Command up, Command down) {
    const int distance = std::abs(target - current);
    if (distance == 0)
      return false;
    int frames = distance < 4 ? 0 : static_cast<int>(roundf((distance + 4) / 5.0f));
    if (target == 0 || target == end)
      frames += EXTRA_FRAMES;
    return this->send_(target > current ? up : down, std::max(frames, 1));
  }

  // 常夜灯は長押しが効かないので、単押しで1段ずつ動かす。いまの段がわからなければ、近い方の端まで動かして確かめる
  bool plan_night_() {
    if (this->night_goal_ == 0)
      return false;
    const bool known = this->night_low_ == this->night_high_;
    if (known && this->night_low_ == this->night_goal_) {
      this->night_goal_ = 0;
      return false;
    }
    const bool up = known ? this->night_goal_ > this->night_low_ : this->night_goal_ > NIGHT_LEVELS / 2;
    return this->send_(up ? BRIGHTER : DIMMER, 1);
  }

  void adjust_night_(Command command) {
    if (command != BRIGHTER && command != DIMMER)
      return;
    const int step = command == BRIGHTER ? 1 : -1;
    this->night_low_ = std::clamp(this->night_low_ + step, 1, NIGHT_LEVELS);
    this->night_high_ = std::clamp(this->night_high_ + step, 1, NIGHT_LEVELS);
  }

  // steps 段動かす。held_steps は押し始めてからの合計で、端から端まで動いていれば位置がわかる
  void adjust_(Command command, int steps, int held_steps) {
    // 常夜灯の間は常夜灯の明るさが1段変わるだけで、普段の明るさと色は変わらない
    if (this->mode_ == Mode::NIGHT)
      this->adjust_night_(command);
    if (this->mode_ != Mode::NORMAL)
      return;
    if (command == BRIGHTER || command == DIMMER) {
      this->state_.brightness =
          std::clamp(this->actual_brightness_() + (command == BRIGHTER ? steps : -steps), 0, this->cap_());
      // 明るい側の端(上限)は、色がわからなければ決まらない
      if (held_steps > MAX_BRIGHTNESS)
        this->state_.brightness_known = command == DIMMER || this->state_.color_known;
    } else {
      this->state_.color = std::clamp(this->state_.color + (command == WARMER ? steps : -steps), 0, MAX_COLOR);
      this->state_.color_known |= held_steps > MAX_COLOR;
    }
    // 照明は、明るさか色を調節するたびに、その時の両方を「点灯」で戻る値として記憶する
    this->memory_ = this->state_;
  }

  void busy_(uint32_t from, uint32_t ms) {
    this->busy_from_ = from;
    this->busy_ms_ = ms;
  }

  int cap_() const { return brightness_cap(this->state_.color); }
  int actual_brightness_() const { return std::min(this->state_.brightness, this->cap_()); }
  int goal_brightness_() const { return static_cast<int>(roundf((this->goal_percent_ - 1) * this->cap_() / 99.0f)); }

  Mode goal_mode_{Mode::OFF};
  int goal_percent_{100};
  int goal_color_{0};

  Mode mode_{Mode::UNKNOWN};
  State state_;
  State memory_;

  // 常夜灯の明るさは、この範囲のどこか。端に向かって押していけば狭まり、同じになればわかったことになる
  int night_low_{1};
  int night_high_{NIGHT_LEVELS};
  int night_goal_{0};

  uint32_t busy_from_{0};
  uint32_t busy_ms_{0};

  uint32_t hold_from_{0};
  uint32_t hold_last_{0};
  int hold_steps_{0};
};

}  // namespace esphome::panasonic_hk9487
