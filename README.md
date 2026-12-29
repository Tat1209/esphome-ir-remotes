# esphome-japanese-ir

日本の家電を、付属の赤外線リモコンと同じ信号で操作する [ESPHome](https://esphome.io/) の部品です。
実機で測った動きをもとに、Home Assistant から普通のスマート家電のように使えます。

[English](README.en.md)

| 家電 | リモコン | 仕様 |
|---|---|---|
| パナソニックのシーリングライト(LGBZ1106K) | HK9487MM | [docs/panasonic-hk9487.md](docs/panasonic-hk9487.md) |

**動作を確かめたのは、上の1台だけです。** 同じリモコンの別の照明では、段数や明るさの上限が違うかもしれません。
動いた・動かなかったの報告は [Issues](https://github.com/Tat1209/esphome-japanese-ir/issues) へどうぞ。

## パナソニックの照明

赤外線では照明の状態を読めません。そこで、照明の動き(段数、色で変わる明るさの上限、長押し、記憶)を
そのまま計算して、今の状態を想定しながら信号を送ります。

- **おまかせ型**: 明るさ(%)と色(3000〜6500K)を指定すると、そこまで動かします。常夜灯はエフェクトです
- **リモコン型**: おまかせ型に、付属リモコンと同じボタンを足したものです。
  明るい・暗い・白い色・暖かい色はスイッチで、オンで押し続け、オフで離します(端に着くと自動でオフ)。
  ボタンで動かすと、おまかせ型の表示も一緒に変わります
- チャンネル1〜3に対応

本物のリモコンで動かすと、表示と実物がずれます。`Resync` ボタンを押すと、表示どおりに合わせ直します。

## 使い方

必要なもの: ESPHome 2026.12 以降、赤外線を送れる ESP32 / ESP8266(`remote_transmitter`)

ESPHome の設定に、どちらかを足します。

```yaml
packages:
  # リモコン型。おまかせ型だけなら panasonic-hk9487.yaml
  light: github://Tat1209/esphome-japanese-ir/packages/panasonic-hk9487-remote.yaml

# 送信機の id が ir_transmitter でないときだけ
substitutions:
  hk9487_transmitter_id: my_transmitter
```

- 全体の例: [examples/esp32.yaml](examples/esp32.yaml)
- 本物のリモコンと同じ並びのダッシュボード: [examples/dashboard-panasonic-hk9487.yaml](examples/dashboard-panasonic-hk9487.yaml)

### 自分で組み立てる

パッケージを使わず、必要なものだけを書くこともできます。

```yaml
external_components:
  - source: github://Tat1209/esphome-japanese-ir
    components: [panasonic_hk9487]

panasonic_hk9487:
  transmitter_id: ir_transmitter
  channel: 1

light:
  - platform: panasonic_hk9487
    name: "Light"
```

| platform | 設定 | 内容 |
|---|---|---|
| `light` | — | 明るさと色の照明。エフェクト `hk9487_night` が常夜灯 |
| `button` | `command` | 1回押す。`turn_on` `turn_off` `whiter` `brighter` `warmer` `dimmer` `full` `night` `sleep_timer` `set_channel` `resync` |
| `switch` | `command` | 押し続ける。`whiter` `brighter` `warmer` `dimmer` |
| `select` | — | 送る信号のチャンネル(1〜3) |

2台以上あるときは、`panasonic_hk9487:` を台数分書いて `id` を付け、それぞれの `panasonic_hk9487_id` で選びます。

## 注意

パナソニックとは関係のない、非公式のものです。製品名は各社の商標です。

ライセンスは [GPL-3.0](LICENSE) です。
