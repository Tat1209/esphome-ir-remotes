# esphome-ir-remotes

[ESPHome](https://esphome.io/) components that control appliances with the same infrared signals as their original remotes.
They are built on behaviour measured on the real devices, so Home Assistant stays close to the actual state and
nearly every function of the remote is available.

[日本語](README.md)

## Supported remotes

| Remote | Appliance | Tested with | Package | Specification (Japanese) |
|---|---|---|---|---|
| [HK9487MM](#hk9487mm) | Panasonic light | LGBZ1106K | `panasonic-hk9487.yaml`<br>`panasonic-hk9487-remote.yaml` | [Signals and behaviour](docs/panasonic-hk9487.md) |
| [RH151](#rh151) (523EL) | Mitsubishi Electric air conditioner | Model unknown | `mitsubishi-rh151.yaml` | [Signals](docs/mitsubishi-rh151.md) |
| [Remote of the DC15TEC](#dc15tec) | Iris Ohyama circulator fan | AZSF-DC15TEC-W | `iris-dc15tec.yaml` | [Signals and behaviour](docs/iris-dc15tec.md) |

Only one unit of each has been tested. Other models with the same remote may differ.
Reports are welcome in [Issues](https://github.com/Tat1209/esphome-ir-remotes/issues).

## Usage

You need:

- ESPHome 2026.12 or later
- An ESP32 / ESP8266 that can send infrared (`remote_transmitter`)

Add the packages for your remotes to your ESPHome configuration.

```yaml
packages:
  light: github://Tat1209/esphome-ir-remotes/packages/panasonic-hk9487-remote.yaml
  ac: github://Tat1209/esphome-ir-remotes/packages/mitsubishi-rh151.yaml
  circulator: github://Tat1209/esphome-ir-remotes/packages/iris-dc15tec.yaml
```

If your transmitter's `id` is not `ir_transmitter`, set it:

```yaml
substitutions:
  hk9487_transmitter_id: my_transmitter
  rh151_transmitter_id: my_transmitter
  dc15tec_transmitter_id: my_transmitter
```

[examples/esp32.yaml](examples/esp32.yaml) is a complete example.

## HK9487MM

Infrared is one-way, so the component models the light (steps, long presses, memory) and tracks its state.

There are two packages:

- `panasonic-hk9487.yaml`: a light that moves to the brightness and colour you set
- `panasonic-hk9487-remote.yaml`: the same, plus the buttons of the remote. The light follows whatever the buttons do

| Entity | Description |
|---|---|
| Light | Brightness (%) and colour temperature (3000–6500 K). The night light is an effect |
| `Night Brightness` | Night light brightness (1–6) |
| `Channel` | Channel to send on (1–3). Match it to the light |
| `Resync` | Brings the light back to what is displayed |
| `Power On` `Power Off` `Full` `Night` `Sleep Timer` | The buttons of the remote * |
| `Brighter` `Dimmer` `Whiter` `Warmer` | On holds the button, off releases it * |
| `Set Channel` | Changes the channel of the light itself * |

\* `-remote` only

- Using the original remote puts the displayed state out of sync. Press `Resync` to fix it.

## RH151

The remote sends its complete settings with every button press. The component builds identical signals.

| Entity | Description |
|---|---|
| Climate | Cool, dry, heat, temperature and fan speed |
| `Vane` | Vertical vane position |
| `Dry Level` | Strength of dry mode |
| `Powerful` | Powerful mode |
| `Internal Clean` | Dries the inside after cooling |
| `Timer` `Timer Hours` `Timer Remaining` | Off / on timer, its length and the time left |
| `Beep` | Whether the unit beeps when controlled |
| `Low Current` | Limits the maximum current. Disabled by default |
| `Power On` | Turns on in the last mode |

Select options are in Japanese, as on the remote.

- With a receiver (`remote_receiver`), the displayed state also follows the original remote:

  ```yaml
  climate:
    - id: !extend rh151
      receiver_id: my_receiver
  ```

- `climate.turn_on` always starts heating. Use `Power On` to resume the last mode.

## DC15TEC

For the STF-DC15TEC / AZSF-DC15TEC. The remote only sends "toggle" and "one step" signals, even for power and oscillation.
The component tracks the current state and sends only the buttons needed.

| Entity | Description |
|---|---|
| Fan | On/off, speed (5 levels), left-right oscillation, sleep (おやすみ) and rhythm (リズム) presets |
| `Mode` | Stop, normal, sleep and rhythm in one select |
| `Horizontal Swing` `Vertical Swing` | Left-right and up-down oscillation |
| `Timer` | Off timer (2, 4 or 8 hours) |
| `Lamp` `Beep` | Lamps and beeps of the fan |
| `Horizontal Step` `Vertical Step` | Moves the head a little and stops (about 3° left-right, 2° up-down) |
| `Horizontal Step Back` `Vertical Step Back` | Moves the head back a little. It stops just short of a full cycle, so it takes about 30 seconds |
| `Horizontal Reverse` `Vertical Reverse` | Reverses the direction of the next movement. It runs half a cycle, so the head ends up mirrored |
| `Slower` `Faster` `Sleep` `Rhythm` | Buttons of the remote. Each press sends one signal, whatever is displayed |
| `Display Only` | While on, controls change only the displayed state and send nothing. Turns off after one minute |

- With a receiver (`remote_receiver`), the displayed state also follows the original remote. Depending on where the remote points, the signal may be missed; use `Display Only` to correct the display.

  ```yaml
  fan:
    - id: !extend dc15tec
      receiver_id: my_receiver
  ```

- Other WOOZOO models use different button codes and will not work.

## Dashboard examples

- [HK9487MM](examples/dashboard-panasonic-hk9487.yaml): buttons laid out like the remote
- [RH151](examples/dashboard-mitsubishi-rh151.yaml): uses a card that shows vane positions as pictures ([vane-card.js](cards/vane-card.js))
- [DC15TEC](examples/dashboard-iris-dc15tec.yaml)

## Using the components directly

You can also write only what you need. For HK9487MM:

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

| Platform | `command` |
|---|---|
| `button` (one press) | `turn_on` `turn_off` `whiter` `brighter` `warmer` `dimmer` `full` `night` `sleep_timer` `set_channel` `resync` |
| `switch` (hold) | `whiter` `brighter` `warmer` `dimmer` |
| `light` `number` `select` | none |

For more than one light, write one `panasonic_hk9487:` entry per light with an `id`, and select it with `panasonic_hk9487_id`.

For RH151, see [packages/mitsubishi-rh151.yaml](packages/mitsubishi-rh151.yaml). For DC15TEC, see [packages/iris-dc15tec.yaml](packages/iris-dc15tec.yaml).

## License

[GPL-3.0](LICENSE)

Unofficial, and not affiliated with the manufacturers. Product names are trademarks of their respective owners.
