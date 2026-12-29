#pragma once
#include <optional>

#include "esphome/components/light/light_effect.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/panasonic_hk9487/panasonic_hk9487.h"

namespace esphome::panasonic_hk9487 {

class HK9487Light final : public light::LightOutput, public Component, public Parented<PanasonicHK9487>, public Listener {
 public:
  void setup() override { this->parent_->set_listener(this); }
  void loop() override;

  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override { this->state_ = state; }
  void write_state(light::LightState *state) override;

  void on_model_changed() override { this->model_changed_ = true; }
  void on_resync() override {
    if (this->showing_night())
      this->parent_->request({Mode::NIGHT});
    else
      this->write_state(this->state_);
  }
  bool showing_night() override { return this->state_->get_current_effect_index() != 0; }
  void on_night_started() { this->night_started_ = true; }

 protected:
  light::LightState *state_{nullptr};
  bool restored_{false};
  bool model_changed_{false};
  bool night_started_{false};
  std::optional<light::LightColorValues> saved_;  // 保存のためだけに書いた値
};

// 常夜灯は同じ器具の切り替えなので、エフェクトにする。信号は HK9487Light が送る
class NightEffect final : public light::LightEffect {
 public:
  using LightEffect::LightEffect;
  void start() override { static_cast<HK9487Light *>(this->state_->get_output())->on_night_started(); }
  void apply() override {}
};

}  // namespace esphome::panasonic_hk9487
