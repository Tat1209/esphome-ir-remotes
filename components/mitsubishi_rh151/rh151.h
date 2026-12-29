#pragma once
// 付属リモコン RH151 の設定と、赤外線で送る18バイトとの変換。
// リモコンは、どのボタンを押しても、そのときの設定を全部まとめて送る。
// 信号の仕様と、読み取った実物の値は docs/mitsubishi-rh151.md にある。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>

namespace esphome::mitsubishi_rh151 {

constexpr size_t FRAME_SIZE = 18;
using Frame = std::array<uint8_t, FRAME_SIZE>;

// どれも、リモコンのボタンを押したときに切り替わる順
enum Mode : uint8_t { COOL, DRY, HEAT };
enum DryLevel : uint8_t { DRY_STANDARD, DRY_STRONG, DRY_WEAK };
enum Fan : uint8_t { FAN_AUTO, FAN_SILENT, FAN_LOW, FAN_HIGH };
enum Vane : uint8_t { VANE_AUTO, VANE_1, VANE_2, VANE_3, VANE_4, VANE_5, VANE_SWING };  // 1 が水平、5 が真下
enum Timer : uint8_t { TIMER_NONE, TIMER_OFF, TIMER_ON };  // 解除、切タイマー、入タイマー

constexpr uint8_t MODE_CODES[] = {0x18, 0x10, 0x08};
constexpr uint8_t MODE_MASK = 0x38;
constexpr uint8_t DRY_LEVEL_CODES[] = {0x02, 0x00, 0x04};
constexpr uint8_t VANE_CODES[] = {0, 1, 2, 3, 4, 5, 7};

constexpr uint8_t MIN_TEMPERATURE = 16;
constexpr uint8_t MAX_TEMPERATURE = 31;
constexpr uint8_t DRY_TEMPERATURE = 24;  // 除湿では温度を選べず、いつもこの値を送る

constexpr uint8_t HEADER[] = {0x23, 0xCB, 0x26, 0x01, 0x00};
constexpr uint8_t POWER_ON = 0x20;
constexpr uint8_t LOW_CURRENT = 0x04;
constexpr uint8_t COOL_FLAGS = 0x06;
constexpr uint8_t HORIZONTAL_CENTER = 0x30;  // 左右の風向は手で動かす機種なので、いつも同じ
constexpr uint8_t BEEP_ONCE = 0x40;
constexpr uint8_t BEEP_TWICE = 0x80;
constexpr uint8_t TIMER_CHANGED = 0x01;  // タイマーのボタンを押したとき。ほかのボタンでは、予約の種類と時間だけが入る
constexpr uint8_t TIMER_CODES[] = {0x00, 0x02, 0x04};
constexpr uint8_t TIMER_MASK = 0x06;
constexpr uint8_t MIN_TIMER = 3;  // 10分単位。0.5時間
constexpr uint8_t MAX_TIMER = 72;  // 12時間
constexpr uint8_t INTERNAL_CLEAN = 0x04;
constexpr uint8_t POWERFUL = 0x10;

template<size_t N> std::optional<uint8_t> index_of(const uint8_t (&codes)[N], uint8_t code) {
  for (uint8_t i = 0; i < N; i++) {
    if (codes[i] == code)
      return i;
  }
  return {};
}

inline uint8_t checksum(const Frame &frame) {
  uint8_t sum = 0;
  for (size_t i = 0; i < frame.size() - 1; i++)
    sum += frame[i];
  return sum;
}

// 信号を送ったきっかけ。リモコンは、予約の時間が来たときにも自分で「切」や「入」を送る
enum class Trigger : uint8_t { BUTTON, TIMER_BUTTON, TIMER_EXPIRED };

// タイマーの予約
struct Reservation {
  Timer timer{TIMER_NONE};
  uint8_t ten_minutes{0};  // 残り時間。10分単位で切り上げる
  Trigger trigger{Trigger::BUTTON};
};

struct State {
  bool power{false};
  Mode mode{HEAT};
  uint8_t cool_temperature{28};  // 冷房と暖房の温度は別々に覚える。初期値は説明書の省エネ推奨温度
  uint8_t heat_temperature{20};
  DryLevel dry_level{DRY_STANDARD};
  Fan fan{FAN_AUTO};
  Vane vane{VANE_AUTO};
  bool powerful{false};
  bool internal_clean{false};
  bool low_current{false};  // 最大の電流を下げる(電流切換の「小」)

  uint8_t temperature() const {
    return this->mode == DRY ? DRY_TEMPERATURE : this->mode == COOL ? this->cool_temperature : this->heat_temperature;
  }

  void set_temperature(uint8_t temperature) {
    if (this->mode == COOL)
      this->cool_temperature = temperature;
    if (this->mode == HEAT)
      this->heat_temperature = temperature;
  }

  // 付属リモコンは、設定を基準の位置に変えたときだけ「ピピッ」と鳴らす
  bool reached_base(const State &previous) const {
    const uint8_t now = this->temperature(), before = previous.temperature();
    return (this->mode == COOL && previous.mode != COOL) ||
           (this->dry_level == DRY_STANDARD && previous.dry_level != DRY_STANDARD) ||
           (this->fan == FAN_AUTO && previous.fan != FAN_AUTO) ||
           (this->vane == VANE_AUTO && previous.vane != VANE_AUTO) ||
           (this->mode == previous.mode && now != before && (now == MIN_TEMPERATURE || now == MAX_TEMPERATURE));
  }

  // beep が false なら、エアコンが音を鳴らさない
  Frame encode(const State &previous, const Reservation &reservation = {}, bool beep = true) const {
    Frame frame{};
    std::copy(std::begin(HEADER), std::end(HEADER), frame.begin());
    // 入タイマーの予約中も「入」で送る。予約した時刻まで、エアコンが自分で止まる
    frame[5] = this->power || reservation.timer == TIMER_ON ? POWER_ON : 0;
    frame[6] = MODE_CODES[this->mode] | (this->low_current ? LOW_CURRENT : 0);
    frame[7] = this->temperature() - MIN_TEMPERATURE;
    frame[8] = HORIZONTAL_CENTER | (this->mode == COOL  ? COOL_FLAGS
                                    : this->mode == DRY ? DRY_LEVEL_CODES[this->dry_level]
                                                        : 0);
    const bool timer_button = reservation.trigger == Trigger::TIMER_BUTTON;
    const bool base = timer_button ? reservation.timer == TIMER_NONE || reservation.ten_minutes == MIN_TIMER ||
                                         reservation.ten_minutes == MAX_TIMER
                                   : this->reached_base(previous);
    const uint8_t beep_code = !beep || reservation.trigger == Trigger::TIMER_EXPIRED ? 0
                              : base                                               ? BEEP_TWICE
                                                                                   : BEEP_ONCE;
    frame[9] = beep_code | VANE_CODES[this->vane] << 3 | this->fan;
    if (reservation.timer != TIMER_NONE)
      frame[reservation.timer == TIMER_OFF ? 11 : 12] = reservation.ten_minutes;
    frame[13] = TIMER_CODES[reservation.timer] | (timer_button ? TIMER_CHANGED : 0);
    frame[14] = this->internal_clean ? INTERNAL_CLEAN : 0;
    frame[15] = this->powerful ? POWERFUL : 0;
    frame[17] = checksum(frame);
    return frame;
  }

  // 受信した信号の設定に合わせる。このリモコンの信号でなければ、何も変えずに false
  bool decode(const Frame &frame, Reservation &reservation) {
    const auto mode = index_of(MODE_CODES, frame[6] & MODE_MASK);
    const auto vane = index_of(VANE_CODES, frame[9] >> 3 & 0x07);
    const uint8_t fan = frame[9] & 0x07;
    const auto timer = index_of(TIMER_CODES, frame[13] & TIMER_MASK);
    if (!std::equal(std::begin(HEADER), std::end(HEADER), frame.begin()) || frame[17] != checksum(frame) || !mode ||
        !vane || fan > FAN_HIGH || !timer)
      return false;
    // 入タイマーの予約中は、信号は「入」でもエアコンは止まっている
    this->power = frame[5] == POWER_ON && *timer != TIMER_ON;
    reservation.timer = static_cast<Timer>(*timer);
    reservation.ten_minutes = *timer == TIMER_NONE ? 0 : frame[*timer == TIMER_OFF ? 11 : 12];
    reservation.trigger = frame[13] & TIMER_CHANGED                  ? Trigger::TIMER_BUTTON
                          : frame[9] & (BEEP_ONCE | BEEP_TWICE) ? Trigger::BUTTON
                                                                : Trigger::TIMER_EXPIRED;
    this->mode = static_cast<Mode>(*mode);
    this->set_temperature(MIN_TEMPERATURE + (frame[7] & 0x0F));
    if (this->mode == DRY)
      this->dry_level = static_cast<DryLevel>(index_of(DRY_LEVEL_CODES, frame[8] & 0x0F).value_or(this->dry_level));
    this->fan = static_cast<Fan>(fan);
    this->vane = static_cast<Vane>(*vane);
    this->internal_clean = frame[14] & INTERNAL_CLEAN;
    this->powerful = frame[15] & POWERFUL;
    this->low_current = frame[6] & LOW_CURRENT;
    return true;
  }
};

}  // namespace esphome::mitsubishi_rh151
