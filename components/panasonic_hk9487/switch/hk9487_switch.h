#pragma once
#include "esphome/components/panasonic_hk9487/panasonic_hk9487.h"
#include "esphome/components/switch/switch.h"

namespace esphome::panasonic_hk9487 {

class HK9487HoldSwitch final : public switch_::Switch, public Component, public Parented<PanasonicHK9487> {
 public:
  void setup() override { this->publish_state(false); }
  void set_command(Command command) { this->command_ = command; }

 protected:
  void write_state(bool state) override {
    if (state) {
      this->parent_->release();
      this->publish_state(true);
      this->parent_->hold(this->command_, [this]() { this->publish_state(false); });
    } else if (this->state) {
      this->parent_->release();
    } else {
      this->publish_state(false);  // 押していないスイッチを切っても、ほかの長押しは止めない
    }
  }

  Command command_{BRIGHTER};
};

}  // namespace esphome::panasonic_hk9487
