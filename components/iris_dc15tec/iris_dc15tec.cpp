#include "iris_dc15tec.h"
#include "esphome/components/remote_base/nec_protocol.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::iris_dc15tec {

static const char *const TAG = "iris_dc15tec";

static constexpr uint32_t STATUS_VERSION = 1;  // Status の中身を変えたら上げる(古い保存を読まない)
// 続けて押すときの間隔。1回の信号は約120ms
static constexpr uint32_t PRESS_PERIOD_MS = 400;
// 送ったボタンと同じ信号がこの間に届いたら、自分の信号が受信機に映ったもの
static constexpr uint32_t ECHO_MS = 350;
static constexpr uint32_t DISPLAY_ONLY_MS = 60 * 1000;
static constexpr uint32_t HOUR_MS = 60 * 60 * 1000;
static constexpr uint32_t SLEEP_STEP_MS = 30 * 60 * 1000;

// Mode の順。通常は、なし
static constexpr const char *PRESET_MODES[] = {nullptr, "おやすみ", "リズム"};

void DC15TECFan::setup() {
  this->preference_ = this->make_entity_preference<Status>(STATUS_VERSION);
  this->preference_.load(&this->status_);
  this->count_timer_();
  this->count_sleep_();
  this->publish_();
}

void DC15TECFan::dump_config() { LOG_FAN("", "Iris Ohyama DC15TEC", this); }

fan::FanTraits DC15TECFan::get_traits() {
  auto traits = fan::FanTraits(true, true, false, MAX_SPEED);
  this->wire_preset_modes_(traits);
  return traits;
}

void DC15TECFan::control(const fan::FanCall &call) {
  this->change([&call](Status &goal) {
    if (const auto power = call.get_state()) {
      if (*power)
        goal.power = true;
      else
        goal.turn_off();
    }
    if (const auto oscillating = call.get_oscillating())
      goal.horizontal = *oscillating;
    if (call.has_preset_mode())
      goal.set_mode(strcmp(call.get_preset_mode(), PRESET_MODES[SLEEP]) == 0 ? SLEEP : RHYTHM);
    if (const auto speed = call.get_speed()) {
      // リズム運転では風量を選べない。おやすみ運転は、風量を変えても続く
      if (goal.mode == RHYTHM)
        goal.set_mode(NORMAL);
      goal.speed = *speed;
    }
  });
}

void DC15TECFan::request_(Status goal) {
  if (!goal.power) {
    goal = this->status();
    goal.turn_off();
  }
  for (const Axis axis : {LEFT_RIGHT, UP_DOWN}) {
    if (goal.swinging(axis) != this->status().swinging(axis))
      this->turns_[axis].reset();
  }
  if (this->display_only_) {
    this->set_display_only(true);  // 続けて直せるように、数え直す
    this->goal_.reset();
    this->status_ = goal;
    this->count_timer_();
    this->count_sleep_();
  } else {
    this->goal_ = goal;
  }
  this->publish_();
}

void DC15TECFan::press(Command command) {
  this->goal_.reset();
  if (this->display_only_) {
    this->set_display_only(true);
    this->pressed_(command);
  } else {
    this->presses_.push_back(command);
  }
}

void DC15TECFan::set_display_only(bool display_only) {
  this->display_only_ = display_only;
  this->cancel_timeout("display_only");
  if (display_only)
    this->set_timeout("display_only", DISPLAY_ONLY_MS, [this]() { this->display_only_ = false; });
}

void DC15TECFan::turn(Axis axis, int32_t ms) {
  if (!this->status().power || this->display_only_)
    return;
  const uint32_t period = SWING_PERIOD_MS[axis];
  auto &turn = this->turns_[axis];
  uint32_t duration = (turn ? turn->duration : 0) + (ms < 0 ? period + ms : ms);
  // 余分な1周は省く。もう動いた分より手前には止められない
  const uint32_t moved = turn && turn->started_at ? millis() - *turn->started_at : 0;
  while (duration >= period + std::max(moved, PRESS_PERIOD_MS))
    duration -= period;
  if (turn)
    turn->duration = duration;
  else
    turn = Turn{duration, {}};
}

bool DC15TECFan::loop_turns_(uint32_t now) {
  bool busy = false;
  for (const Axis axis : {LEFT_RIGHT, UP_DOWN}) {
    auto &turn = this->turns_[axis];
    if (!turn)
      continue;
    if (!turn->started_at) {
      // もう首ふりをしていれば、いまから数える
      if (!this->status_.swinging(axis))
        this->send_(SWING_COMMANDS[axis]);
      turn->started_at = now;
      return true;
    }
    const uint32_t moved = now - *turn->started_at;
    if (moved >= turn->duration) {
      turn.reset();
      if (this->status_.swinging(axis))
        this->send_(SWING_COMMANDS[axis]);
      return true;
    }
    busy |= turn->duration - moved < PRESS_PERIOD_MS;
  }
  return busy;
}

void DC15TECFan::loop() {
  const uint32_t now = millis();
  if (this->sent_ && now - this->sent_at_ < PRESS_PERIOD_MS)
    return;
  if (this->loop_turns_(now) || (this->presses_.empty() && !this->goal_))
    return;
  if (!this->presses_.empty()) {
    this->send_(this->presses_.front());
    this->presses_.erase(this->presses_.begin());
  } else if (const auto command = this->status_.next(*this->goal_)) {
    this->send_(*command);
  } else {
    this->goal_.reset();
    this->publish_();
  }
}

void DC15TECFan::send_(Command command) {
  // リモコンと同じく、信号のあとに、押し続けの印を1回つける
  this->transmit_<remote_base::NECProtocol>({.address = ADDRESS, .command = encode(command), .command_repeats = 2});
  this->sent_ = command;
  this->sent_at_ = millis();
  this->pressed_(command);
}

bool DC15TECFan::on_receive(remote_base::RemoteReceiveData data) {
  const auto nec = remote_base::NECProtocol().decode(data);
  if (!nec || nec->address != ADDRESS)
    return false;
  const auto command = decode(nec->command);
  if (!command)
    return false;
  if (this->sent_ == command && millis() - this->sent_at_ < ECHO_MS)
    return true;
  ESP_LOGD(TAG, "Received 0x%02X", *command);
  this->goal_.reset();
  for (const Axis axis : {LEFT_RIGHT, UP_DOWN}) {
    if (*command == SWING_COMMANDS[axis])
      this->turns_[axis].reset();
  }
  this->pressed_(*command);
  return true;
}

void DC15TECFan::pressed_(Command command) {
  const Status previous = this->status_;
  this->status_.press(command);
  if (!this->status_.power)
    this->turns_[LEFT_RIGHT] = this->turns_[UP_DOWN] = {};
  if (this->status_.timer != previous.timer)
    this->count_timer_();
  if (this->status_.mode != previous.mode || this->status_.speed != previous.speed)
    this->count_sleep_();
  this->publish_();
}

void DC15TECFan::count_timer_() {
  this->cancel_timeout("timer");
  if (this->status_.timer == TIMER_NONE)
    return;
  this->set_timeout("timer", TIMER_HOURS[this->status_.timer] * HOUR_MS, [this]() {
    this->goal_.reset();
    this->status_.turn_off();
    this->count_sleep_();
    this->publish_();
  });
}

void DC15TECFan::count_sleep_() {
  this->cancel_timeout("sleep");
  if (this->status_.mode != SLEEP || this->status_.speed == MIN_SPEED)
    return;
  this->set_timeout("sleep", SLEEP_STEP_MS, [this]() {
    this->status_.speed--;
    this->count_sleep_();
    this->publish_();
  });
}

void DC15TECFan::publish_() {
  const Status &status = this->status();
  this->state = status.power;
  this->speed = status.speed;
  this->oscillating = status.horizontal;
  this->set_preset_mode_(PRESET_MODES[status.mode]);
  this->publish_state();
  this->preference_.save(&this->status_);
}

}  // namespace esphome::iris_dc15tec
