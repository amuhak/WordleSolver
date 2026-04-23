# Wordle Solver

This is a fully-automated Wordle solver. 
Plug the dongle into your computer, point the camera at your Wordle game, and you can watch it solve your game automatically!

## Each component:
- Raspberry Pi Camera Module 2: A camera that looks at your computer screen and extracts the relevant information from the Wordle’s current state.
- Raspberry Pi Zero 2 W (Wordle Solver): Collects the camera's data and then solves for the next best
wordle guess. This also hosts a webserver for a dashboard and persistent settings storage.
- Adafruit QT PY ESP32-S3 (Wordle Dongle): Acts as a inverted Bluetooth keyboard/USB rubber ducky so the the next best guess is typed over Bluetooth into the connected computer. 

## How it works:

- Wordle Solver (Information Theory):
    - From researching online (3b1b vid).
    - Take the list of all possible words (call this w)
    - Calculate the number of bits of information each one might give you
        - To do this we look at out list f (filtered words, starts off f = w)
        - Calculate, "If this word were to be the answer, how would it spread out f"
            - To do that we figure out what color sequence each word in f would land in
        - Count the number of entries in each color sequence
        - We use the entropy formula (probability of each bucket happening is just the number of entries / len(f))
    - Guess this word with the most bits of information 
        - Send keypresses to the dongle
    - Wait for the CV to read the next feedback
    - Filter out world list f based on the feedback

- CV:
    - After the user aligns the camera properly, we look at the feed for a grid of squares. 
    - Then we check for the colors of each square in the grid and try to index them by row and column. 
    - If we're on guess X, we send row X's data to the Wordle Solver.

- BLE:
    - Both the solver and dongle use a BLE connection to facilitate. 
    - The dongle advertises itself as ```WordleDongle``` and uses service ```0xABCD``` and characteristic ```0x1234``` to send keypresses on a ```WRITE```.

## Problems Encountered:
- The CV is very sensitive to reflections and other "impurities" in the image, which makes visual recognition more challenging. This is why we demo on a laptop with a matte screen.
- Setting up an IDE to crosscompile for the Pi Zero 2 W and send over all relevant DLLs on compile.
- The Raspberry Pi APIs for the camera had changed over time (legacy V4L2 to modern libcamera), so a translation layer had to be introduced to used the camera in our program. Even so, the camera is not very reliable when starting the application. We mitigate this by creating a camera boot watchdog that sending a SIGTERM to the solver on failure, then having systemd auto-restart the solver.
- Our ESP32-S3 dongle does not have any antenna attachment points so the BLE signal integrity is much weaker and sometimes needs more time for the Solver to connect to it. We somewhat mitigated this by maxing out the BLE radio power on the board, with the tradeoff of increased power usage.
- We tried using a [nRF52840-Dongle](https://www.nordicsemi.com/Products/Development-hardware/nRF52840-Dongle) for its form factor. Unfortunately it was not supported by Arduino IDE, nor Platform IO, and requires the Nordic SDK and Zephyr RTOS to program in.

## Similar things in the wild:
A quick google search revealed: https://www.youtube.com/watch?v=_QHz_5pqPuo.
But this solution requires a 3d printer style gantry and lacks portability for solving wordle on the go. Our design addresses this severe limitation by using usb emulation and a camera module.

## Things to improve on:
- Enable Wordle dark mode support. (Could be easily done by inverting the image if its 'too dark')
- Improve the UX of the solver dashboard.
- Add a screen and buttons to the back of the Wordle Solver so the user can more easily see the camera feed and start the guessing process easier.
- Use the nRF52840-Dongle for the sleeker look and integrated antenna.

## Circuit Diagram:

![Circuit](readme-images/WordleSolverCD.png)

Optional Software Components for implementation:
- Tailscale for secure SSH into the Pi Zero
- Cloudflare Tunnel on the Pi Zero for global HTTPS access to the dashboard

Both of these can be omitted by enabling the ssh daemon traditionally and connecting to HTTP port 9001, respectively.

## Libraries/Dependencies Used:

- Solver: C++, [Raspberry Pi OS](https://www.raspberrypi.com/software/operating-systems/), [nlohmann-json](https://github.com/nlohmann/json), [uWebSockets](https://github.com/uNetworking/uWebSockets), [OpenCV](https://github.com/opencv/opencv), [ffmpeg](https://ffmpeg.org/), [gStreamer](https://gstreamer.freedesktop.org/), [SimpleBLE](https://github.com/simpleble/simpleble)
- Dongle: [Arduino](https://www.arduino.cc/), [NimBLE](https://github.com/h2zero/NimBLE-Arduino), [USBHIDKeyboard by espressif](https://github.com/espressif/arduino-esp32/blob/master/libraries/USB/src/USBHIDKeyboard.h)
