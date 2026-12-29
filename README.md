# esphome-japanese-ir

日本の家電を、付属の赤外線リモコンと同じ信号で操作する [ESPHome](https://esphome.io/) の部品です。
実機で測った動きをもとに、Home Assistant から普通のスマート家電のように使えます。

[English](README.en.md)

| 家電 | リモコン | 仕様 |
|---|---|---|
| パナソニックのシーリングライト(LGBZ1106K) | HK9487MM | [docs/panasonic-hk9487.md](docs/panasonic-hk9487.md) |
| 三菱電機のエアコン | RH151(523EL) | [docs/mitsubishi-rh151.md](docs/mitsubishi-rh151.md) |

**動作を確かめたのは、それぞれ1台だけです。** 同じリモコンの別の機種では、段数や使える機能が違うかもしれません。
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

## 三菱電機のエアコン

リモコンは、ボタンを押すたびに設定を全部まとめて送ります。その信号を読み取り、同じ信号を組み立てて送ります。

- 冷房・除湿・暖房、温度、風速に加えて、除湿の強さ、風向、パワフル、内部クリーン、電流切換が使えます
- 切タイマー・入タイマーと、その残り時間の表示。本物のリモコンと同じく、時間が来たら信号を送ります
- 操作したときの「ピッ」を消せます(`Beep` スイッチ。本物のリモコンの音は変わりません)
- 赤外線の受信機(`remote_receiver`)があれば、本物のリモコンで操作しても表示が追従します

`climate.turn_on` はいつも暖房でつくので、前回の運転でつけるときは `Power On` ボタンを使ってください。

## 使い方

必要なもの: ESPHome 2026.12 以降、赤外線を送れる ESP32 / ESP8266(`remote_transmitter`)

ESPHome の設定に、使うものだけを足します。

```yaml
packages:
  # リモコン型。おまかせ型だけなら panasonic-hk9487.yaml
  light: github://Tat1209/esphome-japanese-ir/packages/panasonic-hk9487-remote.yaml
  ac: github://Tat1209/esphome-japanese-ir/packages/mitsubishi-rh151.yaml

# 送信機の id が ir_transmitter でないときだけ
substitutions:
  hk9487_transmitter_id: my_transmitter
  rh151_transmitter_id: my_transmitter

# エアコンの表示を、本物のリモコンの操作に追従させるとき(受信機が要る)
climate:
  - id: !extend rh151
    receiver_id: my_receiver
```

- 全体の例: [examples/esp32.yaml](examples/esp32.yaml)
- 照明のリモコンと同じ並びのダッシュボード: [examples/dashboard-panasonic-hk9487.yaml](examples/dashboard-panasonic-hk9487.yaml)
- エアコンの風向を絵で選ぶカード: [cards/vane-card.js](cards/vane-card.js)(入れ方はファイルの先頭)。使う例は [examples/dashboard-mitsubishi-rh151.yaml](examples/dashboard-mitsubishi-rh151.yaml)

### 照明を自分で組み立てる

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

パナソニック、三菱電機とは関係のない、非公式のものです。製品名は各社の商標です。

ライセンスは [GPL-3.0](LICENSE) です。
