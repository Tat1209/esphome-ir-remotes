#include "mitsubishi_rh151.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::mitsubishi_rh151 {

static const char *const TAG = "mitsubishi_rh151";

static constexpr uint32_t STATE_VERSION = 2;  // State の中身を変えたら上げる(古い保存を読まない)

static constexpr remote_base::BitTimings BIT_TIMINGS{.bit_mark = 430, .one_space = 1250, .zero_space = 390};
static constexpr uint32_t HEADER_MARK = 3500;
static constexpr uint32_t HEADER_SPACE = 1700;
static constexpr uint32_t REPEAT_SPACE = 17500;

static constexpr uint32_t MINUTE_MS = 60 * 1000;
// 付属リモコンで予約したときは、時間が来るとリモコンも送る。重ならないように、先に送ってもらう
static constexpr uint32_t EXPIRY_DELAY_MS = 2000;

// リモコンの 静・弱・強 を、HA とホームアプリの 低・中・高 に当てる。Fan の順
static constexpr climate::ClimateFanMode FAN_MODES[] = {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_LOW,
                                                        climate::CLIMATE_FAN_MEDIUM, climate::CLIMATE_FAN_HIGH};
// Mode の順
static constexpr climate::ClimateMode MODES[] = {climate::CLIMATE_MODE_COOL, climate::CLIMATE_MODE_DRY,
                                                 climate::CLIMATE_MODE_HEAT};

void RH151Climate::setup() {
  ClimateIR::setup();
  this->preference_ = this->make_entity_preference<State>(STATE_VERSION);
  this->preference_.load(&this->state_);
  this->publish_();
}

void RH151Climate::control(const climate::ClimateCall &call) {
  // 入タイマーを待っている間は、もう止まっている。そこで止める操作は、予約の取り消し
  if (call.get_mode() == climate::CLIMATE_MODE_OFF)
    this->reserve_(TIMER_NONE, 0);
  this->change([&call](State &state) {
    if (const auto mode = call.get_mode()) {
      state.power = *mode != climate::CLIMATE_MODE_OFF;
      if (state.power)
        state.mode = static_cast<Mode>(std::find(std::begin(MODES), std::end(MODES), *mode) - std::begin(MODES));
      else
        state.powerful = false;
    }
    if (const auto temperature = call.get_target_temperature())
      state.set_temperature(clamp<int>(lroundf(*temperature), MIN_TEMPERATURE, MAX_TEMPERATURE));
    if (const auto fan = call.get_fan_mode())
      state.fan = static_cast<Fan>(std::find(std::begin(FAN_MODES), std::end(FAN_MODES), *fan) - std::begin(FAN_MODES));
  });
}

void RH151Climate::set_timer(Timer timer, float hours) {
  // 付属リモコンでも、切タイマーは運転中だけ。解除は予約があるときだけ(どちらも、送るとエアコンがついてしまう)
  if ((timer == TIMER_OFF && !this->state_.power && this->timer_ != TIMER_ON) ||
      (timer == TIMER_NONE && this->timer_ == TIMER_NONE)) {
    ESP_LOGW(TAG, "Timer ignored: the air conditioner is not running or no timer is set");
    this->publish_();
    return;
  }
  this->state_.power = timer != TIMER_ON;
  this->reserve_(timer, clamp<int>(lroundf(hours * 6), MIN_TIMER, MAX_TIMER));
  this->send_(this->state_, Trigger::TIMER_BUTTON);
}

uint32_t RH151Climate::timer_minutes() const {
  if (this->timer_ == TIMER_NONE)
    return 0;
  const uint32_t elapsed = millis() - this->timer_from_;
  return elapsed < this->timer_ms_ ? (this->timer_ms_ - elapsed + MINUTE_MS - 1) / MINUTE_MS : 0;
}

void RH151Climate::reserve_(Timer timer, uint8_t ten_minutes) {
  this->timer_ = timer;
  this->timer_from_ = millis();
  this->timer_ms_ = ten_minutes * 10 * MINUTE_MS;
  if (timer == TIMER_NONE) {
    this->cancel_timeout("timer");
    return;
  }
  this->set_timeout("timer", this->timer_ms_ + EXPIRY_DELAY_MS, [this]() {
    const State previous = this->state_;
    this->state_.power = this->timer_ == TIMER_ON;
    if (!this->state_.power)
      this->state_.powerful = false;
    this->timer_ = TIMER_NONE;
    this->send_(previous, Trigger::TIMER_EXPIRED);
  });
}

void RH151Climate::send_(const State &previous, Trigger trigger) {
  const auto ten_minutes = static_cast<uint8_t>((this->timer_minutes() + 9) / 10);
  this->frame_ = this->state_.encode(previous, {this->timer_, ten_minutes, trigger}, this->beep_);
  this->transmit_state();
  this->publish_();
}

void RH151Climate::publish_() {
  this->mode = this->state_.power ? MODES[this->state_.mode] : climate::CLIMATE_MODE_OFF;
  // 除湿では温度を選べないので、HA に温度を出さない
  this->target_temperature = this->state_.mode == DRY ? NAN : this->state_.temperature();
  this->fan_mode = FAN_MODES[this->state_.fan];
  this->publish_state();
  this->preference_.save(&this->state_);
}

void RH151Climate::transmit_state() {
  ESP_LOGD_HEX(TAG, this->frame_.data(), FRAME_SIZE, FRAME_SIZE, "Sending %s");

  auto call = this->transmitter_->transmit();
  auto *data = call.get_data();
  data->set_carrier_frequency(38000);
  // リモコンと同じく、同じ信号を2回続けて送る
  for (const bool last : {false, true}) {
    data->item(HEADER_MARK, HEADER_SPACE);
    data->item_bytes<BIT_TIMINGS>(this->frame_.data(), this->frame_.size());
    data->mark(BIT_TIMINGS.bit_mark);
    if (!last)
      data->space(REPEAT_SPACE);
  }
  call.perform();
}

bool RH151Climate::on_receive(remote_base::RemoteReceiveData data) {
  Frame frame;
  Reservation reservation;
  if (!data.expect_item(HEADER_MARK, HEADER_SPACE) || !data.expect_bytes<BIT_TIMINGS>(frame.data(), frame.size()) ||
      !this->state_.decode(frame, reservation))
    return false;
  ESP_LOGD_HEX(TAG, frame.data(), FRAME_SIZE, FRAME_SIZE, "Received %s");
  // タイマー以外のボタンの信号にも予約が入っている。もう数えているなら、そのまま続ける
  if (reservation.trigger == Trigger::TIMER_BUTTON || reservation.timer != this->timer_)
    this->reserve_(reservation.timer, reservation.ten_minutes);
  this->publish_();
  return true;
}

}  // namespace esphome::mitsubishi_rh151
