# TODO

- [13 lg, rated 2026-12-28] Find why the gate has never responded to the board.
- [8 lg, rated 2026-12-28, blocked: the gate responds to the board] Take commands over WiFi.
  - The firmware takes them over USB only. Home automation is a possible source of them.
- [3 med, rated 2026-12-28, blocked: the gate responds to the board] Add the Stop and Lock commands.
  - The firmware takes only Open and Close. What Lock does isn't known.
- [3 med, rated 2026-12-28] Find out whether the gate ever sends anything.
  - As far as is known it doesn't, and it has been known to stall after receiving a command.
- [3 sm, rated 2026-12-28] Take every code out of the repo.
  - `src/cc1101rxtx.cpp` and `src/diags.cpp` hold them as literals, comments included, and the repo is public. They should read them from `src/codes.h` as `src/main.cpp` does, with a `codes.h.example` of made-up values.
  - The git history holds them too.
- [2 sm, rated 2026-12-28] Give each bench program its own PlatformIO environment.
  - None builds as the project stands: each defines its own `setup` and `loop` under a flag such as `RX_TEST_ENABLED`, and `src/main.cpp` defines them always.
- [1 sm, rated 2026-12-28] Correct the serial speed and the wait for the serial port in `src/main.cpp`.
  - They are held in 8 bits, so 115200 becomes 0 and 2000 ms becomes 208.
- [1 sm, rated 2026-12-28] Correct the power given in the start message in `src/main.cpp`.
  - It says -20 dBm whatever the setting is.
