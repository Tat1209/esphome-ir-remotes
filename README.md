# esphome-ir-remotes

付属の赤外線リモコンと同じ信号で家電を操作する、[ESPHome](https://esphome.io/) の部品です。
実機の動きを測って作っているので、Home Assistant の表示が実物とずれにくく、リモコンのほとんどの機能が使えます。

[English](README.en.md)

## 対応機種

| リモコン | 機器 | 確かめた本体 | パッケージ | 仕様 |
|---|---|---|---|---|
| [HK9487MM](#hk9487mm) | パナソニック 照明 | LGBZ1106K | `panasonic-hk9487.yaml`<br>`panasonic-hk9487-remote.yaml` | [信号と動き](docs/panasonic-hk9487.md) |
| [RH151](#rh151)(523EL) | 三菱電機 エアコン | 型番不明 | `mitsubishi-rh151.yaml` | [信号](docs/mitsubishi-rh151.md) |
| [DC15TEC の付属リモコン](#dc15tec) | アイリスオーヤマ サーキュレーター扇風機 | AZSF-DC15TEC-W | `iris-dc15tec.yaml` | [信号と動き](docs/iris-dc15tec.md) |

確かめたのは、それぞれ1台だけです。同じリモコンでも、本体によって違うところがあるかもしれません。
動いた・動かなかったの報告は [Issues](https://github.com/Tat1209/esphome-ir-remotes/issues) へどうぞ。

## 使い方

必要なもの:

- ESPHome 2026.12 以降
- 赤外線を送れる ESP32 / ESP8266(`remote_transmitter`)

ESPHome の設定に、使う機種のパッケージを足します。

```yaml
packages:
  light: github://Tat1209/esphome-ir-remotes/packages/panasonic-hk9487-remote.yaml
  ac: github://Tat1209/esphome-ir-remotes/packages/mitsubishi-rh151.yaml
  circulator: github://Tat1209/esphome-ir-remotes/packages/iris-dc15tec.yaml
```

送信機の `id` が `ir_transmitter` でなければ、指定します。

```yaml
substitutions:
  hk9487_transmitter_id: my_transmitter
  rh151_transmitter_id: my_transmitter
  dc15tec_transmitter_id: my_transmitter
```

配線も含めた全体の例は [examples/esp32.yaml](examples/esp32.yaml) にあります。

## HK9487MM

赤外線では照明の状態を読めないので、段数や長押しの進み方など、照明の動きを計算して今の状態を想定します。

パッケージは2種類あります。

- `panasonic-hk9487.yaml`: 明るさと色を指定すると、そこまで動かす照明
- `panasonic-hk9487-remote.yaml`: 上のものに、リモコンのボタンを足したもの。ボタンで動かすと、照明の表示も変わります

| エンティティ | 内容 |
|---|---|
| 照明 | 明るさ(%)と色(3000〜6500K)。常夜灯はエフェクト |
| `Night Brightness` | 常夜灯の明るさ(1〜6) |
| `Channel` | 送る信号のチャンネル(1〜3)。照明に合わせる |
| `Resync` | 照明を、いまの表示どおりに合わせ直す |
| `Power On` `Power Off` `Full` `Night` `Sleep Timer` | 点灯・消灯・全灯・常夜灯・おやすみ30 ※ |
| `Brighter` `Dimmer` `Whiter` `Warmer` | 明るい・暗い・白い色・暖かい色。オンで押し続け、オフで離す ※ |
| `Set Channel` | チャンネル確定。照明の側のチャンネルを変える ※ |

※ `-remote` だけ

- 付属リモコンで動かすと、表示と実物がずれます。`Resync` で合わせてください。

## RH151

リモコンは、ボタンを押すたびに設定を全部まとめて送ります。同じ信号を組み立てて送ります。

| エンティティ | 内容 |
|---|---|
| エアコン | 冷房・除湿・暖房、温度、風速 |
| `Vane` | 上下の風向 |
| `Dry Level` | 除湿の強さ |
| `Powerful` | パワフル |
| `Internal Clean` | 内部クリーン |
| `Timer` `Timer Hours` `Timer Remaining` | 切タイマー・入タイマー、その時間、残り時間 |
| `Beep` | 操作したときに「ピッ」と鳴らすか |
| `Low Current` | 電流切換の「小」。はじめは無効 |
| `Power On` | 前回の運転でつける |

- 受信機(`remote_receiver`)があれば、付属リモコンの操作にも表示が追従します。

  ```yaml
  climate:
    - id: !extend rh151
      receiver_id: my_receiver
  ```

- `climate.turn_on` は、いつも暖房でつきます。前回の運転でつけるときは `Power On` を使ってください。

## DC15TEC

STF-DC15TEC / AZSF-DC15TEC の付属リモコンです。電源も首ふりも「押すたびに切り替え」の信号しかないので、今の状態を計算して、必要なボタンだけを送ります。

| エンティティ | 内容 |
|---|---|
| 扇風機 | 入切、風量(5段階)、左右の首ふり、おやすみ・リズム |
| `Mode` | 停止・通常・おやすみ・リズムを1つにまとめたもの |
| `Horizontal Swing` `Vertical Swing` | 左右・上下の首ふり |
| `Timer` | 切タイマー(2・4・8時間) |
| `Lamp` `Beep` | 本体のランプと操作音 |
| `Horizontal Step` `Vertical Step` | 首を少し動かして止める(左右は約3°、上下は約2°) |
| `Horizontal Step Back` `Vertical Step Back` | 首を少し戻す。1周の少し手前まで動かすので、30秒ほどかかる |
| `Horizontal Reverse` `Vertical Reverse` | 次に動く向きを逆にする。半周動かすので、左右(上下)が反対の場所に着く |
| `Slower` `Faster` `Sleep` `Rhythm` | リモコンのボタン。表示に関係なく1回押す |
| `Display Only` | オンの間は、操作しても信号を送らず、表示だけが変わる。1分で自動でオフになる |

- 受信機(`remote_receiver`)があれば、付属リモコンの操作にも表示が追従します。リモコンの向きによっては届かず、表示と実物がずれます。`Display Only` で直してください。

  ```yaml
  fan:
    - id: !extend dc15tec
      receiver_id: my_receiver
  ```

- 同じ WOOZOO でも、ほかの機種はボタンの番号が違うので動きません。

## ダッシュボードの例

- [HK9487MM](examples/dashboard-panasonic-hk9487.yaml): リモコンと同じ並びのボタン
- [RH151](examples/dashboard-mitsubishi-rh151.yaml): 風向を絵で選ぶカード([vane-card.js](cards/vane-card.js))を使います
- [DC15TEC](examples/dashboard-iris-dc15tec.yaml)

## 部品を直接使う

パッケージを使わずに、必要なものだけを書くこともできます。HK9487MM の場合:

```yaml
external_components:
  - source: github://Tat1209/esphome-ir-remotes
    components: [panasonic_hk9487]

panasonic_hk9487:
  transmitter_id: ir_transmitter

light:
  - platform: panasonic_hk9487
    name: "Light"
```

| platform | `command` に書けるもの |
|---|---|
| `button`(1回押す) | `turn_on` `turn_off` `whiter` `brighter` `warmer` `dimmer` `full` `night` `sleep_timer` `set_channel` `resync` |
| `switch`(押し続ける) | `whiter` `brighter` `warmer` `dimmer` |
| `light` `number` `select` | なし |

2台以上あるときは、`panasonic_hk9487:` を台数分書いて `id` を付け、それぞれの `panasonic_hk9487_id` で選びます。

RH151 は [packages/mitsubishi-rh151.yaml](packages/mitsubishi-rh151.yaml)、DC15TEC は [packages/iris-dc15tec.yaml](packages/iris-dc15tec.yaml) を見てください。

## ライセンス

[GPL-3.0](LICENSE)

非公式のもので、各メーカーとは関係ありません。製品名は各社の商標です。
