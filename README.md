# GPS Reader for the Adafruit Ultimate GPS HAT on Raspberry Pi

[![CI](https://github.com/profess/Raspberry-Pi-Adafruit-GPS/actions/workflows/ci.yml/badge.svg)](https://github.com/profess/Raspberry-Pi-Adafruit-GPS/actions/workflows/ci.yml)

A small, dependency-free C program that reads the
[Adafruit Ultimate GPS HAT](https://www.adafruit.com/product/2324) over the Raspberry Pi's
UART and prints your position, speed, and UTC time once the receiver has a fix.
Tested on a Raspberry Pi 5. The Pi 4 works the same way.

Example output:

```
$ ./gps
Reading from /dev/ttyAMA0, waiting for a fix (Ctrl-C to stop)...
No fix yet, searching for satellites...
Latitude: 38.986920  Longitude: -76.942570  Speed: 0.1 kn  (UTC 184512)
```

## How it works

* **Serial setup.** The UART is put in raw mode at the GPS module's 9600 baud, 8N1, with `termios`.
* **Line reassembly.** `select()` waits for data. Bytes go into a line buffer, so NMEA sentences
  that arrive split across several `read()` calls are put back together, and a stream of garbage
  can't overflow it.
* **Validation.** Every sentence's `*hh` XOR checksum is verified before it is parsed.
* **Decoding.** RMC sentences from any talker (`$GPRMC`, `$GNRMC`, ...) are parsed field by field.
  Coordinates are converted from NMEA `ddmm.mmmm` to signed decimal degrees using the N/S/E/W
  hemisphere fields, so it works anywhere on Earth.

The parser (`nmea.c`) has no hardware dependencies and is unit-tested on any machine with
`make test`, including split reads, bad checksums, no-fix sentences, and all four
hemispheres. CI runs the tests under AddressSanitizer and UBSan too.

## Setup

1. Seat the GPS HAT on the Pi's GPIO header. Put the antenna (or the HAT) where it can see the
   sky, outside or next to a window. A cold start can take a few minutes.
2. Enable the UART and free it from the login console:
   ```sh
   sudo raspi-config
   # Interface Options -> Serial Port
   #   "login shell over serial?"   -> No
   #   "serial port hardware?"      -> Yes
   sudo reboot
   ```
3. Build and run:
   ```sh
   make
   ./gps                 # uses /dev/ttyAMA0
   ./gps /dev/serial0    # or pass another serial device
   ```

## Development

```sh
make test     # parser unit tests, no Pi required
make clean
```

| file | contents |
|---|---|
| `gps.c` | serial port setup and read loop |
| `nmea.c`, `nmea.h` | checksum, RMC parsing, coordinate conversion, line buffer |
| `tests/test_nmea.c` | unit tests |

Released under CC0 (see `LICENSE`).
