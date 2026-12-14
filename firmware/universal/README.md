# Universal Rev D voltage test

This USB serial firmware exercises only the [Rev D power circuit](../../pcb/universal/README.md#software-controlled-cartridge-power).
It keeps read and write strobes inactive. It cannot identify or read cartridges.

Use a Pico SDK 2.2.0 checkout with TinyUSB initialized, CMake and the Arm
embedded GCC toolchain. Set PICO_SDK_PATH to the SDK root. From the repository root run

```sh
cmake -S firmware/universal -B build/universal-power
cmake --build build/universal-power
```

With the slot empty, hold BOOT, press and release RUN, then release BOOT.
Copy `build/universal-power/universal_power.uf2` to RPI-RP2. Open USB serial
with DTR asserted and send one exact command per line with CR or LF.

| Command | Requested output |
|---|---|
| `OFF` | Disconnect both rails |
| `GBA 3V3` | 3.3 V |
| `GB-GBC 5V CONFIRM` | USB supply, nominally 5 V |

Measure slot pin 1 against pin 32. The response reports the request only.
**5 V can damage a GBA cartridge.** Never use failed communication as a
reason to try 5 V. Use this test with an empty slot.

At startup and before enabling either rail the firmware requests OFF and
waits 100 ms. Any nonempty line while powered requests OFF, including a
second voltage command. Wait for OFF before requesting another voltage.
Malformed commands fail off. Empty lines are ignored. The firmware requests
OFF after 30 seconds or when it detects loss of the serial connection.
These software safeguards require running firmware. Press RUN to clear
the latch independently. Wait for discharge before handling the slot.
