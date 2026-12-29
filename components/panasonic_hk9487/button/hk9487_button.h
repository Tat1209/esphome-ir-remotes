#pragma once
#include "esphome/components/button/button.h"
#include "esphome/components/panasonic_hk9487/panasonic_hk9487.h"

namespace esphome::panasonic_hk9487 {

class HK9487Button final : public button::Button, public Parented<PanasonicHK9487> {
 public:
  void set_command(Command command) { this->command_ = command; }

 protected:
  void press_action() override {
    if (this->command_)
      this->parent_->press(*this->command_);
    else
      this->parent_->resync();
  }

  std::optional<Command> command_;  // なければ合わせ直し
};

}  // namespace esphome::panasonic_hk9487
