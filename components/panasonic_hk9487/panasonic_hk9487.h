#pragma once
#include <functional>
#include <optional>
#include <vector>

#include "esphome/components/remote_base/remote_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "hk9487.h"

namespace esphome::panasonic_hk9487 {

// 照明のエンティティ。ボタンで動いた結果を受け取る
class Listener {
 public:
  virtual void on_model_changed() = 0;
  virtual void on_resync() = 0;
  virtual bool showing_night() = 0;
};

// 1台の照明。信号の順番と間隔を受け持つ
class PanasonicHK9487 : public Component, public remote_base::RemoteTransmittable {
 public:
  void loop() override;
  void dump_config() override;

  void set_listener(Listener *listener) { this->listener_ = listener; }
  // channel は 0〜2(チャンネル1〜3)。相手の照明が変わるので、次の指示で合わせ直す
  void set_channel(uint8_t channel);
  uint8_t channel() const { return this->channel_; }
  const Model &model() const { return this->model_; }
  // 目標まで動かしている途中か(これから動かす場合も含む)。
  // もう常夜灯になっていて、その明るさを合わせているだけのときは含まない
  bool pursuing() const {
    const Mode goal = this->goal_ ? this->goal_->mode : this->running_ ? this->model_.goal_mode() : Mode::UNKNOWN;
    return goal != Mode::UNKNOWN && !(goal == Mode::NIGHT && this->model_.mode() == Mode::NIGHT);
  }

  // 目標の状態まで動かす。途中で次の目標が来たら、そちらに切り替える
  void request(const Goal &goal);
  // 常夜灯の明るさ(1〜6)を変える。常夜灯でなければ、次に常夜灯にしたときに合わせる
  void set_night_level(uint8_t level);
  // 再起動の前の状態を引き継ぐ。level は1〜6
  void assume_night() { this->model_.assume_night(); }
  void restore_night_level(uint8_t level) { this->model_.restore_night(level); }
  void restore_night_goal(uint8_t level) { this->model_.set_night_goal(level); }
  // リモコンのボタンを1回押す
  void press(Command command);
  // リモコンのボタンを押し続ける。release() か端に着くまで続き、終わると on_released を呼ぶ。
  // 常夜灯では長押しが効かないので、1回だけ押す
  void hold(Command command, std::function<void()> &&on_released);
  void release();
  // 表示と実物がずれたときに、照明のエンティティの表示どおりに合わせ直す。
  // 常夜灯なら、その明るさも合わせる(わからなければ一番暗くする)
  void resync();

 protected:
  void loop_hold_(uint32_t now);
  bool is_night_() const;
  void cancel_();
  void transmit_frames_(Command command, int frames);
  void send_planned_(uint32_t now);

  Listener *listener_{nullptr};
  uint8_t channel_{0};
  Model model_;

  std::optional<Goal> goal_;  // 受け取ったばかりの目標
  uint32_t goal_at_{0};
  bool running_{false};  // 目標まで動かしている途中
  std::vector<Command> presses_;

  std::optional<Command> held_;
  uint32_t held_at_{0};  // 最後に送った時刻
  int held_frames_{0};
  int held_left_{0};
  std::function<void()> on_released_;
  HighFrequencyLoopRequester high_frequency_;
};

}  // namespace esphome::panasonic_hk9487
