#pragma once
#include <optional>
#include <vector>

#include "dc15tec.h"
#include "esphome/components/fan/fan.h"
#include "esphome/components/remote_base/remote_base.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"

namespace esphome::iris_dc15tec {

class DC15TECFan final : public fan::Fan,
                         public Component,
                         public remote_base::RemoteTransmittable,
                         public remote_base::RemoteReceiverListener {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  fan::FanTraits get_traits() override;

  // 表示している状態。ボタンを順に送っている途中は、着く先
  const Status &status() const { return this->goal_ ? *this->goal_ : this->status_; }

  // 状態を変え、そこに着くまでのボタンを順に送る。例: change([](auto &status) { status.vertical = true; })
  // 止まっている間は、電源のほかは変えられない
  template<typename F> void change(F &&edit) {
    Status goal = this->status();
    edit(goal);
    this->request_(goal);
  }
  // 付属リモコンのボタンを、想定に関係なく1回押す
  void press(Command command);

  // 向きの調整。首ふりを ms だけ動かして止める。負なら、1周の手前で止めて、その分だけ戻ったことにする。
  // 動いている間にもう一度呼ぶと、足し合わせる
  void turn(Axis axis, int32_t ms);
  // 半周動かして止める。左右(上下)が反対の場所に着き、次に動く向きが逆になる
  void reverse(Axis axis) { this->turn(axis, SWING_PERIOD_MS[axis] / 2); }

  // 表示だけを直す。オンの間は、操作しても信号を送らない。最後の操作から1分で、自動でオフになる
  void set_display_only(bool display_only);
  bool display_only() const { return this->display_only_; }

 protected:
  void control(const fan::FanCall &call) override;
  bool on_receive(remote_base::RemoteReceiveData data) override;

  // 途中の向きの調整
  struct Turn {
    uint32_t duration;
    std::optional<uint32_t> started_at;
  };

  void request_(Status goal);
  // 時間が来た向きの調整を進める。止める時刻が近ければ、ほかのボタンを待たせるために true を返す
  bool loop_turns_(uint32_t now);
  void send_(Command command);
  void pressed_(Command command);
  // 切タイマーとおやすみは、本体が自分で時間を数える。こちらでも同じだけ数えて、表示を変える
  void count_timer_();
  void count_sleep_();
  void publish_();

  Status status_;
  std::optional<Status> goal_;
  std::vector<Command> presses_;
  std::optional<Turn> turns_[2];  // Axis の順
  bool display_only_{false};
  std::optional<Command> sent_;  // 最後に送ったボタン。自分の信号を受信したときに、数えないために使う
  uint32_t sent_at_{0};
  ESPPreferenceObject preference_;
};

}  // namespace esphome::iris_dc15tec
