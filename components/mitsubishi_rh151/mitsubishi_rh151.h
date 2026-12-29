#pragma once
#include "esphome/components/climate_ir/climate_ir.h"
#include "rh151.h"

namespace esphome::mitsubishi_rh151 {

class RH151Climate final : public climate_ir::ClimateIR {
 public:
  RH151Climate()
      : ClimateIR(MIN_TEMPERATURE, MAX_TEMPERATURE, 1.0f, true, false,
                  {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_LOW, climate::CLIMATE_FAN_MEDIUM,
                   climate::CLIMATE_FAN_HIGH},
                  {}) {}

  void setup() override;

  const State &state() const { return this->state_; }

  // 送る信号で、エアコンに音を鳴らさせるか
  void set_beep(bool beep) { this->beep_ = beep; }

  // climate にない設定(風向など)を変えて送る。例: change([](auto &state) { state.power = true; })
  template<typename F> void change(F &&edit) {
    const State previous = this->state_;
    edit(this->state_);
    // 予約中につけたり止めたりすると、予約は消える。入タイマーを待たずにつけるときは、解除の信号になる
    const bool cancelled = this->timer_ == TIMER_ON && this->state_.power;
    if (cancelled || (previous.power && !this->state_.power))
      this->reserve_(TIMER_NONE, 0);
    this->send_(previous, cancelled ? Trigger::TIMER_BUTTON : Trigger::BUTTON);
  }

  // 付属リモコンのタイマー。hours は 0.5〜12 の 0.5 刻み。
  // 入タイマーは、時間が来るまで止まる。その予約を解除すると、すぐに運転を始める(どちらも付属リモコンと同じ)
  void set_timer(Timer timer, float hours);
  Timer timer() const { return this->timer_; }
  // 時間が来るまでの分。予約がなければ 0
  uint32_t timer_minutes() const;

 protected:
  void control(const climate::ClimateCall &call) override;
  void transmit_state() override;
  bool on_receive(remote_base::RemoteReceiveData data) override;

  void publish_();
  void send_(const State &previous, Trigger trigger);
  // 予約を覚えて、時間を数え始める。信号は送らない
  void reserve_(Timer timer, uint8_t ten_minutes);

  State state_;
  bool beep_{true};
  Timer timer_{TIMER_NONE};
  uint32_t timer_from_{0};
  uint32_t timer_ms_{0};
  Frame frame_{};  // 送る信号
  ESPPreferenceObject preference_;
};

}  // namespace esphome::mitsubishi_rh151
