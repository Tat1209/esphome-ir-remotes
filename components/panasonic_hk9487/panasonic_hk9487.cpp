#include "panasonic_hk9487.h"
#include "esphome/components/remote_base/aeha_protocol.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::panasonic_hk9487 {

static const char *const TAG = "panasonic_hk9487";

// スライダーの操作や、明るさと色が別々に来る指示をまとめる
static constexpr uint32_t SETTLE_MS = 300;
// 1フレーム約53ms + 72ms = 約125ms(FRAME_PERIOD_MS)。間隔が揺れると進む段数がずれるので、
// 回数が決まっている長押しは、送信機のくり返しを使う
static constexpr uint32_t FRAME_GAP_US = 72000;

void PanasonicHK9487::dump_config() {
  ESP_LOGCONFIG(TAG, "Panasonic HK9487:\n  Channel: %u", this->channel_ + 1);
}

void PanasonicHK9487::set_channel(uint8_t channel) {
  this->channel_ = channel;
  this->model_.forget();
  this->model_.forget_night();
  this->model_.set_night_goal(0);
}

void PanasonicHK9487::request(const Goal &goal) {
  this->release();
  this->cancel_();
  this->goal_ = goal;
  this->goal_at_ = millis();
}

bool PanasonicHK9487::is_night_() const {
  return this->listener_ != nullptr ? this->listener_->showing_night() : this->model_.mode() == Mode::NIGHT;
}

void PanasonicHK9487::set_night_level(uint8_t level) {
  this->model_.set_night_goal(level);
  if (this->is_night_())
    this->request({Mode::NIGHT});
}

void PanasonicHK9487::press(Command command) {
  this->release();
  this->goal_.reset();
  this->running_ = false;
  this->presses_.push_back(command);
}

void PanasonicHK9487::hold(Command command, std::function<void()> &&on_released) {
  if (this->model_.mode() == Mode::NIGHT) {
    this->press(command);
    on_released();
    return;
  }
  this->release();
  this->cancel_();
  this->held_ = command;
  this->held_frames_ = 0;
  this->held_left_ = SYNC_FRAMES;
  this->on_released_ = std::move(on_released);
  this->high_frequency_.start();
}

void PanasonicHK9487::release() {
  if (!this->held_)
    return;
  this->held_.reset();
  this->high_frequency_.stop();
  ESP_LOGI(TAG, "Released after %d frames: %s", this->held_frames_, this->model_.describe().c_str());
  this->on_released_();
  if (this->listener_ != nullptr)
    this->listener_->on_model_changed();
}

void PanasonicHK9487::resync() {
  this->release();
  this->cancel_();
  this->model_.forget();
  if (this->is_night_()) {
    const int goal = this->model_.night_goal(), level = this->model_.night_level();
    this->model_.forget_night();
    this->model_.set_night_goal(goal != 0 ? goal : level != 0 ? level : 1);
  }
  if (this->listener_ != nullptr)
    this->listener_->on_resync();
}

void PanasonicHK9487::cancel_() {
  this->goal_.reset();
  this->running_ = false;
  this->presses_.clear();
}

void PanasonicHK9487::loop() {
  const uint32_t now = millis();
  if (this->held_) {
    this->loop_hold_(now);
    return;
  }
  if (!this->model_.ready(now))
    return;

  if (!this->presses_.empty()) {
    this->model_.press(this->presses_.front());
    this->presses_.erase(this->presses_.begin());
    this->send_planned_(now);
    if (this->listener_ != nullptr)
      this->listener_->on_model_changed();
    // 常夜灯のボタンで変わったあと、頼まれていた明るさに合わせる
    if (this->presses_.empty() && this->model_.night_pending()) {
      this->goal_ = Goal{Mode::NIGHT};
      this->goal_at_ = now;
    }
    return;
  }

  if (this->goal_ && now - this->goal_at_ >= SETTLE_MS) {
    this->model_.request(*this->goal_);
    this->goal_.reset();
    this->running_ = true;
  }
  if (!this->running_ || this->goal_)
    return;
  if (this->model_.plan()) {
    this->send_planned_(now);
  } else {
    this->running_ = false;
    ESP_LOGI(TAG, "Done: %s", this->model_.describe().c_str());
  }
}

// 離したらすぐ止められるように、1フレームずつ送る。ほかの処理で遅れても、詰めて取り戻すことはしない
// (くっついた信号は、照明が読めない)
void PanasonicHK9487::loop_hold_(uint32_t now) {
  const bool first = this->held_frames_ == 0;
  if (first ? !this->model_.ready(now) : now - this->held_at_ < FRAME_PERIOD_MS)
    return;
  this->transmit_frames_(*this->held_, 1);
  this->model_.held(*this->held_, first, now);
  this->held_at_ = now;
  this->held_frames_++;
  if (this->model_.at_end(*this->held_))
    this->held_left_ = std::min(this->held_left_, EXTRA_FRAMES + 1);
  if (--this->held_left_ <= 0)
    this->release();
}

void PanasonicHK9487::send_planned_(uint32_t now) {
  this->transmit_frames_(this->model_.command, this->model_.frames);
  this->model_.sent(now);
}

void PanasonicHK9487::transmit_frames_(Command command, int frames) {
  const auto data = payload(command, this->channel_);
  auto call = this->transmitter_->transmit();
  remote_base::AEHAProtocol().encode(call.get_data(), ADDRESS, data.data(), data.size());
  call.get_data()->set_carrier_frequency(38000);
  call.set_send_times(frames);
  call.set_send_wait(FRAME_GAP_US);
  call.perform();
}

}  // namespace esphome::panasonic_hk9487
