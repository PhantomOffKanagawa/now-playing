# Settings over USB

Every setting that Home Assistant gets can be read and changed through the cable, also on a panel that never joined a Wi-Fi. It is the same
serial port that carries the log and Improv (the Wi-Fi setup of https://web.esphome.io); the three share it line by line. The protocol is the
one of the sister project Tidepool with the prefix `NP1`.

```sh
python3 scripts/usb.py hello                 # who is there
python3 scripts/usb.py list                  # every setting, button and sensor with its value
python3 scripts/usb.py set media_player media_player.kitchen
python3 scripts/usb.py set home_assistant_address http://192.168.1.10:8123
python3 scripts/usb.py press restart
python3 scripts/usb.py log 30                # the log for 30 seconds, without this protocol's lines
```

`--port /dev/ttyACM0` names the port (the default); it needs pyserial (`.tools/esphome/venv/bin/python` has it).

## Lines

- **To the panel:** `NP1 <seq> <command>[ <arguments>]` and a line feed. `<seq>` is a number from 0 to 65535 that every reply repeats.
  Commands: `hello` (name, version, board, `address`: the panel's IPv4 address in the home's network, empty without one; `wifi`: whether it is on Wi-Fi; `own_network`: `open`, `opens when Wi-Fi is lost` or `off by the keys`), `list`, `get <id>`, `set <id> <value>`, `press <id>`, `portal`.
- **From the panel:** `NP1 ` and one JSON object, then `\r\n`. The last line of a reply has `"ok"`. Lines that do not start with `NP1 {` are the log or Improv.
- `<id>` is the entity's name in small letters with `_` for spaces (`Media player` is `media_player`).
- `spotify_sign-in` is write-only: `set spotify_sign-in <client ID>:<refresh token>` hands the panel the sign-in the setup site made (docs/SPOTIFY.md); `list` and `get` show it empty.
