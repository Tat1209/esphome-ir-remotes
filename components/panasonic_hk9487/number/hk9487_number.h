#pragma once
#include <cmath>

#include "esphome/components/number/number.h"
#include "esphome/components/panasonic_hk9487/panasonic_hk9487.h"
#include "esphome/core/preferences.h"

namespace esphome::panasonic_hk9487 {

class HK9487NightNumber final : public number::Number, public Component, public Parented<PanasonicHK9487> {
 public:
  // 照明が覚えているので、再起動しても前の段のままとみなす
  void setup() override {
    this->preference_ = this->make_entity_preference<State>();
    if (!this->preference_.load(&this->saved_))
      return;
    if (this->saved_.level != 0)
      this->parent_->restore_night_level(this->saved_.level);
    this->parent_->restore_night_goal(this->saved_.goal);
    this->publish_();
  }

  // ボタンでも変わるので、いつも想定に合わせる
  void loop() override {
    const Model &model = this->parent_->model();
    const State state{static_cast<uint8_t>(model.night_level()), static_cast<uint8_t>(model.night_goal())};
    if (state == this->saved_)
      return;
    this->saved_ = state;
    this->preference_.save(&state);
    this->publish_();
  }

 protected:
  struct State {
    uint8_t level{0};  // いまの段。0 はわからない
    uint8_t goal{0};   // 頼まれていて、まだ動かしていない段。0 はない
    bool operator==(const State &) const = default;
  };

  void control(float value) override { this->parent_->set_night_level(lroundf(value)); }

  // 動かしている途中は、頼まれた段を見せる
  void publish_() {
    const uint8_t shown = this->saved_.goal != 0 ? this->saved_.goal : this->saved_.level;
    this->publish_state(shown != 0 ? shown : NAN);
  }

  State saved_;
  ESPPreferenceObject preference_;
};

}  // namespace esphome::panasonic_hk9487
