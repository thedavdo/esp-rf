# dav-esp

ESPHome firmware for `dav-rf-bridge`: an ESP32 with a CC1101 radio that puts a
wurzee DY1153 ceiling fan (fan, light) and a Polygroup pre-lit tree into Home
Assistant and Apple Home. It both sends commands and listens to the handheld
remotes, so the entities follow the remotes.

## Layout

| Path | What it is |
| --- | --- |
| `dav-rf-bridge.yaml` | Device config. Configuration only, no code. |
| `components/dav_rf/` | The ESPHome external component with all the logic. |
| `components/dav_rf/protocol.h` | The two radio protocols. Pure C++, no ESPHome. |
| `tests/` | Tests that run on any computer with a C++17 compiler. |
| `legacy/` | The earlier lambda-based version, known to work. Fallback. |
| `secrets.yaml.example` | The secrets the config expects. |

## Status

The `legacy/` version is the one confirmed working on the device.

The component version has **not yet been compiled by ESPHome**. Its protocol
code and logic pass the tests here, but the tests use stand-in ESPHome classes,
so they cannot show that the code matches the real ESPHome API. Expect to fix
build errors on the first compile.

## Entities

| Entity | Platform | Notes |
| --- | --- | --- |
| Ceiling Fan | `fan` | 6 speeds, direction (reverse is a toggle on the remote) |
| Fan Light | `light` | On/off, 9 brightness levels, warm / neutral / daylight |
| Tree | `switch` | On/off only. The remote's power button toggles, so state is tracked, not read |
| Fan Snooze, Fan Timer 1h / 3h / 6h | `button` | One-shot fan commands |
| Fan Light Resync | `button` | Drives the light to full brightness, a known state |
| Tree State Is Wrong | `button` | Flips the Tree switch without transmitting, for when it shows the opposite of the real tree |

## Building and installing

The config needs `dav-rf-bridge.yaml` and the `components/` folder side by side.

**With the ESPHome dashboard (Docker server):** copy both into the dashboard's
config folder (the host folder mapped to `/config`), then Install from the
dashboard. Add `api_encryption_key` and `fallback_ap_password` to the
dashboard's Secrets first.

**With the ESPHome CLI on this machine:** copy `secrets.yaml.example` to
`secrets.yaml`, fill it in, then:

```sh
esphome config dav-rf-bridge.yaml   # validate only
esphome run dav-rf-bridge.yaml      # compile and upload over Wi-Fi
```

The API encryption key must stay the one the device was flashed with: OTA
updates are encrypted with it. If it changes, flash once over USB.

**Falling back:** install `legacy/dav-rf-bridge.yaml` with `legacy/dav_rf.h`
beside it. Entity names are the same in both versions.

## Tests

```sh
tests/run.sh
```

- `test_protocol.cpp` checks frames against ones captured from the real
  remotes, damaged-frame decoding, and that neither remote can be mistaken for
  the other or conjured from noise.
- `test_component.cpp` simulates the hub and entities end to end.

## Hardware

| CC1101 | ESP32 |
| --- | --- |
| GND | GND |
| VCC | 3V3 (never 5V) |
| SCK | GPIO18 |
| MISO | GPIO19 |
| MOSI | GPIO23 |
| CSN | GPIO5 |
| GDO0 | GPIO32 (transmit) |
| GDO2 | GPIO33 (receive) |

## Protocols

Both remotes are on-off keyed near 433.9 MHz. Details and timings are in
`components/dav_rf/protocol.h`.

**Fan** (wurzee DY1153-5B/52): 40 bits, then a stop pulse, repeated 5 times.

| Bits | Meaning |
| --- | --- |
| 0-23 | Remote ID `18 29 09` |
| 24-29 | Command |
| 30-31 | Counter, counts down by one on every button press |
| 32-39 | XOR of the previous four bytes |

**Tree** (Polygroup PDT-015-14, FCC ID 2A62O-PDT015TS, 433.895 MHz): NEC-style,
`80 7F command ~command`, with a long leader pulse, repeated 5 times. Commands
are fixed codes; power (`FF`) is a toggle.

## Not done

- Kasa wall switch interlock for the fan (the switch is not installed yet).
- Tree modes are deliberately not exposed; Apple Home has no good control for
  them. The command codes are in `protocol.h`.
