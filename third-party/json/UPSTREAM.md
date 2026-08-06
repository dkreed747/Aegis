# nlohmann/json

| | |
| --- | --- |
| Upstream | https://github.com/nlohmann/json |
| Version | v3.12.0 |
| Source | https://github.com/nlohmann/json/releases/download/v3.12.0/json.hpp |
| SHA-256 | `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63` |
| License | MIT (see `LICENSE.MIT`) |
| Patches | none -- verbatim single-header release artifact |

## Why, and why only for parsing

Aegis serialises far more JSON than it parses, and the two directions get
different tools:

- **Outbound** uses the hand-rolled `aegis::core::JsonWriter`. Per-field decimal
  precision (`lat` at 7 places, `roll` at 2, in the same object) is worth roughly
  45% of hot-path bandwidth at 24 Hz, and no DOM library offers it -- nlohmann
  emits shortest-round-trip doubles with no per-field control.
- **Inbound** uses this. The replay path parses RTI Recording Service's
  `rti_json_sample` column, which is arbitrary nested JSON produced by another
  vendor's serializer. Hand-rolling a parser for that would be a genuinely bad
  trade.

The REST surface deliberately takes replay control as **query parameters**, not
request bodies, so no request ever needs parsing.

## Scope

`nlohmann::json` must appear only in `.cpp` files under `backend/src/replay/`.
It must never reach a public header -- see `third-party/README.md`.
