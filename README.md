## Wordle Solver

This is a fully-automated Wordle solver. 
Plug the dongle into your computer and point the camera at your Wordle game 

# Each component:
- Raspberry Pi Camera Module 2: A camera that looks at your computer screen and extracts the relevant information from the Wordle’s current state.
- Raspberry Pi Zero 2 W (Wordle Solver): Collects the camera's data and then solves for the next best
wordle guess. This also hosts a webserver for a dashboard and persistent settings storage.
- Adafruit QT PY ESP32-S3 (Wordle Dongle): Acts as a inverted bluetooth keyboard/USB rubber ducky so the the next best guess is typed over Bluetooth into the connected computer. 

# Problems Encountered:
- The CV is very sensitive to reflections and other "impurities" in the image, which makes visual recognition more challenging. This is why we demo on a laptop with a matte screen.
- Setting up an IDE to crosscompile for the Pi Zero 2 W and send over all relevant DLLs on compile.
- The Raspberry Pi APIs for the camera had changed over time (legacy V4L2 to modern libcamera), so a translation layer had to be introduced to used the camera in our program. Even so, the camera is not very reliable when starting the application. We mitigate this by creating a camera boot watchdog that sending a SIGTERM to the solver on failure, then having systemd auto-restart the solver.
- Our ESP32-S3 dongle does not have any antenna attachment points so the BLE signal integrity is much weaker and sometimes needs more time for the Solver to connect to it. We somewhat mitigated this by maxing out the BLE radio power on the board, with the tradeoff of increased power usage.
- We tried using a [nRF52840-Dongle](https://www.nordicsemi.com/Products/Development-hardware/nRF52840-Dongle) for its form factor. Unfortunately it was not supported by Arduino IDE, nor Platform IO, and requires the Nordic SDK and Zephyr RTOS to program in.

# Similar things in the wild:
A quick google search revealed: https://www.youtube.com/watch?v=_QHz_5pqPuo
But this solution requires a 3d printer style gantry and lacks portability for solving wordle on the go. Our design addresses this severe limitation by using usb emulation and a camera module.

# Things to improve on:
- Enable Wordle dark mode support. (Could be easily done by inverting the image if its 'too dark')
- Improve the UX of the solver dashboard.
- Add a screen and buttons to the back of the Wordle Solver so the user can more easily see the camera feed and start the guessing process easier.
- Use the nRF52840-Dongle for the sleeker look and integrated antenna.

## Circuit Diagram:

![Circuit](readme-images/WordleSolverCD.png)

Optional Software Components for implementation:
- Tailscale for secure SSH into the Pi Zero
- Cloudflare Tunnel on the Pi Zero for global HTTPS access to the dashboard

Both of these can be ommitted by enabling the ssh daemon traditionally and connecting to HTTP port 9001, respectively.
