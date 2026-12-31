#pragma once
// 付属リモコンのボタンの信号と、押したときの本体の動き。
// リモコンはボタンの番号だけを送る。電源も首振りも、押すたびに切り替わる。
// 信号の仕様と、確かめた動きは docs/iris-dc15tec.md にある。
#include <algorithm>
#include <cstdint>
#include <optional>

namespace esphome::iris_dc15tec {

constexpr uint16_t ADDRESS = 0xDE80;  // NEC のアドレス。下位のバイトから送る

enum Command : uint8_t {
  POWER = 0x00,
  SLOWER = 0x04,
  FASTER = 0x06,
  HORIZONTAL = 0x08,
  VERTICAL = 0x0A,
  SLEEP_MODE = 0x0C,
  RHYTHM_MODE = 0x0E,
  TIMER_2H = 0x10,
  TIMER_4H = 0x11,
  TIMER_8H = 0x12,
  LAMP = 0x14,
  BEEP = 0x16,
};

enum Mode : uint8_t { NORMAL, SLEEP, RHYTHM };
enum Timer : uint8_t { TIMER_NONE, HOURS_2, HOURS_4, HOURS_8 };

constexpr Command TIMER_COMMANDS[] = {TIMER_2H, TIMER_4H, TIMER_8H};  // HOURS_2 から順
constexpr uint8_t TIMER_HOURS[] = {0, 2, 4, 8};                      // Timer の順

// 首ふりの軸。1周は、端から端まで行って元の場所と向きに戻るまで(両端で止まる時間も含む)
enum Axis : uint8_t { LEFT_RIGHT, UP_DOWN };
constexpr Command SWING_COMMANDS[] = {HORIZONTAL, VERTICAL};
constexpr uint32_t SWING_PERIOD_MS[] = {30330, 35330};

constexpr uint8_t MIN_SPEED = 1;
constexpr uint8_t MAX_SPEED = 5;

// NEC では、番号のあとに、その反転を送る
constexpr uint16_t encode(Command command) { return command | static_cast<uint8_t>(~command) << 8; }
constexpr std::optional<Command> decode(uint16_t code) {
  for (const Command command : {POWER, SLOWER, FASTER, HORIZONTAL, VERTICAL, SLEEP_MODE, RHYTHM_MODE, TIMER_2H,
                                TIMER_4H, TIMER_8H, LAMP, BEEP}) {
    if (encode(command) == code)
      return command;
  }
  return {};
}

// 本体の状態(赤外線では読めないので、想定)
struct Status {
  bool power{false};
  bool horizontal{false};
  bool vertical{false};
  bool lamp{true};
  bool beep{true};
  Mode mode{NORMAL};
  Timer timer{TIMER_NONE};
  uint8_t speed{MIN_SPEED};
  uint8_t resume_speed{MIN_SPEED};  // おやすみをやめたときに戻る風量

  bool swinging(Axis axis) const { return axis == LEFT_RIGHT ? this->horizontal : this->vertical; }

  void set_mode(Mode next) {
    if (next == this->mode)
      return;
    if (next == SLEEP)
      this->resume_speed = this->speed;
    else if (this->mode == SLEEP)
      this->speed = this->resume_speed;
    this->mode = next;
  }

  // 次につけたときは、風量と首振りだけが前のまま始まる
  void turn_off() {
    this->set_mode(NORMAL);
    this->timer = TIMER_NONE;
    this->power = false;
  }

  // ボタンを1回押したときの変化
  void press(Command command) {
    if (command == POWER && !this->power) {
      this->power = true;
      return;
    }
    if (!this->power)
      return;
    switch (command) {
      case POWER:
        this->turn_off();
        break;
      case SLOWER:
      case FASTER:
        if (this->mode != RHYTHM)
          this->speed = std::clamp<int>(this->speed + (command == FASTER ? 1 : -1), MIN_SPEED, MAX_SPEED);
        break;
      case HORIZONTAL:
        this->horizontal = !this->horizontal;
        break;
      case VERTICAL:
        this->vertical = !this->vertical;
        break;
      case SLEEP_MODE:
        this->set_mode(this->mode == SLEEP ? NORMAL : SLEEP);
        break;
      case RHYTHM_MODE:
        this->set_mode(this->mode == RHYTHM ? NORMAL : RHYTHM);
        break;
      case TIMER_2H:
      case TIMER_4H:
      case TIMER_8H: {
        const auto pressed = static_cast<Timer>(command - TIMER_2H + HOURS_2);
        this->timer = this->timer == pressed ? TIMER_NONE : pressed;
        break;
      }
      case LAMP:
        this->lamp = !this->lamp;
        break;
      case BEEP:
        this->beep = !this->beep;
        break;
    }
  }

  // goal に近づくために、次に押すボタン。もう同じなら、なし
  std::optional<Command> next(const Status &goal) const {
    if (this->power != goal.power)
      return POWER;
    if (!this->power)
      return {};
    if (this->mode != goal.mode)
      return (goal.mode == NORMAL ? this->mode : goal.mode) == SLEEP ? SLEEP_MODE : RHYTHM_MODE;
    if (this->mode != RHYTHM && this->speed != goal.speed)
      return this->speed < goal.speed ? FASTER : SLOWER;
    if (this->horizontal != goal.horizontal)
      return HORIZONTAL;
    if (this->vertical != goal.vertical)
      return VERTICAL;
    if (this->timer != goal.timer)
      return TIMER_COMMANDS[(goal.timer == TIMER_NONE ? this->timer : goal.timer) - HOURS_2];
    if (this->lamp != goal.lamp)
      return LAMP;
    if (this->beep != goal.beep)
      return BEEP;
    return {};
  }
};

}  // namespace esphome::iris_dc15tec
