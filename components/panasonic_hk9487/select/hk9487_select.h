#pragma once
#include "esphome/components/panasonic_hk9487/panasonic_hk9487.h"
#include "esphome/components/select/select.h"
#include "esphome/core/preferences.h"

namespace esphome::panasonic_hk9487 {

class HK9487ChannelSelect final : public select::Select, public Component, public Parented<PanasonicHK9487> {
 public:
  void setup() override {
    this->preference_ = this->make_entity_preference<uint8_t>();
    uint8_t channel;
    if (this->preference_.load(&channel) && this->has_index(channel))
      this->parent_->set_channel(channel);
    this->publish_state(static_cast<size_t>(this->parent_->channel()));
  }

 protected:
  void control(size_t index) override {
    const uint8_t channel = index;
    this->parent_->set_channel(channel);
    this->preference_.save(&channel);
    this->publish_state(index);
  }

  ESPPreferenceObject preference_;
};

}  // namespace esphome::panasonic_hk9487
