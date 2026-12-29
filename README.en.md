# esphome-japanese-ir

[ESPHome](https://esphome.io/) components that control Japanese home appliances with the same infrared
signals as their original remotes. They are built on behaviour measured on the real devices.

[日本語](README.md)

| Appliance | Remote | Specification (Japanese) |
|---|---|---|
| Panasonic ceiling light (LGBZ1106K) | HK9487MM | [docs/panasonic-hk9487.md](docs/panasonic-hk9487.md) |
| Mitsubishi Electric air conditioner | RH151 (523EL) | [docs/mitsubishi-rh151.md](docs/mitsubishi-rh151.md) |

**Only one unit of each has been tested.** Other models that use the same remote may have different step counts
or features. Reports are welcome in [Issues](https://github.com/Tat1209/esphome-japanese-ir/issues).

## Panasonic light

Infrared is one-way, so the light's state cannot be read back. The component models how the light behaves
(steps, colour-dependent brightness limit, long presses, memory) and tracks its state as it sends signals.

- **Light**: set a brightness (%) and colour temperature (3000–6500 K) and it sends what is needed to get there.
  The night light is an effect.
- **Remote**: the light plus the buttons of the original remote. Brighter, dimmer, whiter and warmer are switches:
  on holds the button, off releases it, and they turn off by themselves at the end of the range.
  The light entity follows whatever the buttons do.
- Remote channels 1–3 are supported.

Using the original remote puts the displayed state out of sync. Press `Resync` to bring the light back to what is displayed.

## Mitsubishi Electric air conditioner

The remote sends its complete settings with every button press. The component decodes those signals and builds identical ones.

- Cool, dry, heat, temperature and fan speed, plus dry level, vane, powerful, internal clean and low current
- Off and on timers with the remaining time. Like the original remote, it sends a signal when the time is up
- The beep can be turned off with the `Beep` switch (the original remote still beeps)
- With an infrared receiver (`remote_receiver`), the displayed state follows the original remote

`climate.turn_on` always starts heating. Use the `Power On` button to resume the last mode.
Select options are in Japanese, as on the remote.

## Usage

You need ESPHome 2026.12 or later and an ESP32 / ESP8266 that can send infrared (`remote_transmitter`).

```yaml
packages:
  # Light and remote buttons. For the light only, use panasonic-hk9487.yaml
  light: github://Tat1209/esphome-japanese-ir/packages/panasonic-hk9487-remote.yaml
  ac: github://Tat1209/esphome-japanese-ir/packages/mitsubishi-rh151.yaml

# Only if your transmitter's id is not ir_transmitter
substitutions:
  hk9487_transmitter_id: my_transmitter
  rh151_transmitter_id: my_transmitter

# Lets the air conditioner's state follow the original remote (needs a receiver)
climate:
  - id: !extend rh151
    receiver_id: my_receiver
```

- Complete example: [examples/esp32.yaml](examples/esp32.yaml)
- Dashboard laid out like the light's remote: [examples/dashboard-panasonic-hk9487.yaml](examples/dashboard-panasonic-hk9487.yaml)
- Card that picks the vane position by picture: [cards/vane-card.js](cards/vane-card.js), used in [examples/dashboard-mitsubishi-rh151.yaml](examples/dashboard-mitsubishi-rh151.yaml)

### The light without the package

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

| Platform | Option | Description |
|---|---|---|
| `light` | — | Brightness and colour temperature. The `hk9487_night` effect is the night light |
| `button` | `command` | One press: `turn_on` `turn_off` `whiter` `brighter` `warmer` `dimmer` `full` `night` `sleep_timer` `set_channel` `resync` |
| `switch` | `command` | Hold: `whiter` `brighter` `warmer` `dimmer` |
| `select` | — | Channel to send on (1–3) |

For more than one light, write one `panasonic_hk9487:` entry per light with an `id`, and select it with `panasonic_hk9487_id`.

## Notes

Unofficial and not affiliated with Panasonic or Mitsubishi Electric. Product names are trademarks of their respective owners.

Licensed under [GPL-3.0](LICENSE).
