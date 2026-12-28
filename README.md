# CC1101 gate remote

A remote control for a gate, built from an ESP32-C3 and a CC1101 radio.

## What

A device that stands in for a gate's handheld remote. It gets Open, Close, Stop and Lock commands over USB or WiFi and sends them to the gate by radio. It is intended for controlling the gate remotely.

## Why

The handheld's range is so short that the gate doesn't have time to open before you reach it. I also want to open the gate remotely for deliveries and guests, and to close it when I forget.

## How

An ESP32-C3 microcontroller takes the commands, and a CC1101 radio module sends the gate the signals its own remote would. The gate itself isn't modified. The domain model is in [DESIGN.md](DESIGN.md).

## How it differs

[ESPHome](https://esphome.io/components/cc1101/) is general home automation firmware that supports the same radio; this does one job. [rc-switch](https://github.com/sui77/rc-switch) is a library for radio remotes, not a device. A [Flipper Zero](https://github.com/flipperdevices/flipperzero-firmware) can stand in for a remote, but it is a handheld too. A Tuya smart gadget claims to do this job off the shelf, but I haven't been able to get it to work.

## What it doesn't do

It isn't a universal remote: it works one gate and doesn't learn other remotes. It doesn't report whether the gate is open or closed.

## More

- Design: [DESIGN.md](DESIGN.md)
- Build and install: put the gate's codes in `src/codes.h`, then `pio run -t upload`
- Backlog: [TODO.md](TODO.md)
