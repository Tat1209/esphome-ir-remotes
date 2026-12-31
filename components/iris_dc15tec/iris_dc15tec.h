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

  // 表示だけを直す。オンの間は、操作しても信号を送らない。最後の操作から1分で、自動でオフになる
  void set_display_only(bool display_only);
  bool display_only() const { return this->display_only_; }

 protected:
  void control(const fan::FanCall &call) override;
  bool on_receive(remote_base::RemoteReceiveData data) override;

  void request_(Status goal);
  void send_(Command command);
  void pressed_(Command command);
  // 切タイマーとおやすみは、本体が自分で時間を数える。こちらでも同じだけ数えて、表示を変える
  void count_timer_();
  void count_sleep_();
  void publish_();

  Status status_;
  std::optional<Status> goal_;
  std::vector<Command> presses_;
  bool display_only_{false};
  std::optional<Command> sent_;  // 最後に送ったボタン。自分の信号を受信したときに、数えないために使う
  uint32_t sent_at_{0};
  ESPPreferenceObject preference_;
};

}  // namespace esphome::iris_dc15tec
