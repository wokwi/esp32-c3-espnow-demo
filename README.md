# ESP-NOW between two ESP32-C3 boards, in Wokwi

Two ESP32-C3 boards running in one [Wokwi](https://wokwi.com) simulation, talking over ESP-NOW. Press the button on one board, and the LED on the other board toggles.

ESP-NOW code is hard to test: you need two boards on your desk, and a way to watch both at once. Here both boards run in the same simulation, each with its own terminal and its own debugger, so you can follow a message from one board's log into the other's.

![Both boards in Wokwi for VS Code, with a terminal for each board](images/vscode.jpg)

## What's in here

- `main/main.c`: the firmware. Both boards run the same build. The first press goes out as a broadcast; once a board hears from the other one, it adds that board as a peer and sends to its MAC address from then on.
- `diagram.json`: two ESP32-C3-DevKitM-1 boards (`esp1` and `esp2`), each with a button on GPIO4 and an LED on GPIO5.
- `wokwi.toml`: one `[[mcu]]` section per board, both pointing at the same firmware, with a GDB server for each (ports 3333 and 3334).
- `build/`: prebuilt firmware, so you can run the demo without installing ESP-IDF.
- `.vscode/launch.json`: a debug configuration for each board, plus "Both boards" to debug them together.
- `scenarios/espnow.test.yaml`: an automated test that presses each button and checks that the other board toggles its LED.

## Run it

**Wokwi for VS Code** (version 5.0.0 or newer): open this folder, press **F1** and select "**Wokwi: Start Simulator**". You'll get a terminal for each board, "Wokwi Terminal: esp1" and "Wokwi Terminal: esp2". Click the green button and esp2's LED turns on:

```
I (2400) espnow-demo: Received toggle from 24:0a:c4:00:01:10, LED on
I (2400) espnow-demo: Found peer 24:0a:c4:00:01:10, sending to it from now on
```

To step through both boards, select "**Wokwi: Start Simulator and Wait for Debugger**", then start "Both boards" from the Run and Debug view. The simulation waits until both debuggers are attached. See [debugging several boards](https://docs.wokwi.com/vscode/debugging#debug-several-boards).

The browser editor runs only the first board of a diagram, so this demo needs VS Code or the CLI.

**Wokwi CLI:** multi-board support needs a Wokwi CLI release that's not out yet. Once it is, this runs the test:

```sh
export WOKWI_CLI_TOKEN=...   # get one at https://wokwi.com/dashboard/ci
wokwi-cli . --scenario scenarios/espnow.test.yaml --timeout 30000
```

esp2's output shows up with an `[esp2]` prefix, and the run ends with `Scenario completed successfully`.

## Build

You'll need ESP-IDF 6.0 or newer:

```sh
idf.py build
```

`wokwi.toml` points at `build/flasher_args.json`, so Wokwi for VS Code picks up the new firmware and restarts both boards whenever you rebuild.

## How the two boards are set up

`wokwi.toml` lists the boards in the same order as `diagram.json`:

```toml
[wokwi]
version = 1

[[mcu]]
part = 'esp1'
firmware = 'build/flasher_args.json'
elf = 'build/espnow-demo.elf'
gdbServerPort = 3333

[[mcu]]
part = 'esp2'
firmware = 'build/flasher_args.json'
elf = 'build/espnow-demo.elf'
gdbServerPort = 3334
```

Each board gets its own MAC address in the simulation, so the same firmware works on both. The [multiple boards docs](https://docs.wokwi.com/vscode/project-config#multiple-boards) have the full rules.

## License

MIT
