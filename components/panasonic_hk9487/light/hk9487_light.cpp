#include "hk9487_light.h"

namespace esphome::panasonic_hk9487 {

static constexpr float COLDEST_MIREDS = 1000000.0f / 6500;
static constexpr float WARMEST_MIREDS = 1000000.0f / 3000;

light::LightTraits HK9487Light::get_traits() {
  light::LightTraits traits;
  traits.set_supported_color_modes({light::ColorMode::COLOR_TEMPERATURE});
  traits.set_min_mireds(COLDEST_MIREDS);
  traits.set_max_mireds(WARMEST_MIREDS);
  return traits;
}

void HK9487Light::write_state(light::LightState *state) {
  // 起動直後の1回目は復元した状態なので、送らない(再起動で照明が動かないように)
  const bool night_started = this->night_started_;
  this->night_started_ = false;
  if (!this->restored_) {
    this->restored_ = true;
    if (this->showing_night())
      this->parent_->assume_night();
    return;
  }
  // ボタンで動いた結果を保存しただけのときも、送らない。直後に別の指示が来ていれば、値が違うので送る
  const bool saved_only = this->saved_ == state->remote_values;
  this->saved_.reset();
  if (saved_only)
    return;

  const auto &wanted = state->remote_values;
  if (!wanted.is_on()) {
    this->parent_->request({Mode::OFF});
  } else if (night_started) {
    // 常夜灯のボタンで変わったときは、もう送ってある
    if (this->parent_->model().mode() != Mode::NIGHT)
      this->parent_->request({Mode::NIGHT});
  } else if (state->get_current_effect_index() != 0) {
    // 常夜灯の間に照明への指示が来たら、普段の明かりに戻す。ESPHome はエフェクトを自動では外さないので、
    // ここで外す(外すと、もう一度ここが呼ばれる)
    state->make_call().set_effect(uint32_t{0}).perform();
  } else {
    this->parent_->request({Mode::NORMAL, wanted.get_brightness(),
                            (wanted.get_color_temperature() - COLDEST_MIREDS) / (WARMEST_MIREDS - COLDEST_MIREDS)});
  }
}

// リモコン型のボタンで動いた結果を、信号を送らずに表示へ反映する
void HK9487Light::loop() {
  if (!this->model_changed_)
    return;
  // ボタンのあとに照明への指示が来ていれば、表示はもう指示どおりになっている
  if (this->parent_->pursuing()) {
    this->model_changed_ = false;
    return;
  }
  const Model &model = this->parent_->model();
  if (model.mode() == Mode::NIGHT) {
    if (this->state_->get_current_effect_index() == 0) {
      // 照明への指示を処理している途中なら、次の loop でもう一度(いまの値を渡すと、それだけがわかる)
      if (!this->state_->set_external_state(this->state_->remote_values))
        return;
      this->state_->turn_on().set_effect(uint32_t{1}).perform();
    }
    this->model_changed_ = false;
    return;
  }
  auto values = this->state_->remote_values;
  if (model.mode() != Mode::UNKNOWN)
    values.set_state(model.mode() == Mode::NORMAL);
  if (model.mode() == Mode::NORMAL && model.known()) {
    values.set_color_mode(light::ColorMode::COLOR_TEMPERATURE);
    values.set_brightness(model.brightness());
    values.set_color_temperature(COLDEST_MIREDS + model.warmth() * (WARMEST_MIREDS - COLDEST_MIREDS));
  }
  // 照明への指示を処理している途中なら、次の loop でもう一度
  this->model_changed_ = !this->state_->set_external_state(values);
  if (this->model_changed_)
    return;
  // set_external_state は保存しないので、再起動に備えて保存する。このあと write_state が1回呼ばれる
  this->state_->make_call()
      .from_light_color_values(values)
      .set_transition_length(0)
      .set_publish(false)
      .set_save(true)
      .perform();
  this->saved_ = this->state_->remote_values;
}

}  // namespace esphome::panasonic_hk9487
