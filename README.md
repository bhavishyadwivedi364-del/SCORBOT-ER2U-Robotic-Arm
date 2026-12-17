# SCORBOT ER-2U Robotic Arm Control System

ESP32-hosted web dashboard and Python/MediaPipe hand-gesture application for controlling the SCORBOT ER-2U robotic arm.

## What is included

- **ESP32 firmware:** Wi-Fi connection, HTTP server, motor-control functions, PWM configuration, emergency-stop route, and JSON status endpoint.
- **Web dashboard:** HTML/CSS/JavaScript embedded in the ESP32 firmware and served from the `/` route.
- **Python application:** OpenCV webcam processing, MediaPipe Hand Landmarker, gesture recognition, keyboard control, and HTTP communication with the ESP32.

## Hardware details visible in the supplied firmware

The uploaded ESP32 code defines six bidirectional motor channels:

| Channel | Arm function | Driver in firmware |
|---|---|---|
| M1 | Base | BTS7960 |
| M2 | Shoulder | BTS7960 |
| M3 | Elbow | BTS7960 |
| M4 | Wrist Pitch | L298N |
| M5 | Wrist Roll | L298N |
| M6 | Gripper | L298N |

**Confirmed hardware:** The arm uses DC motors controlled through BTS7960 and L298N motor-driver interfaces. The firmware uses direction signals and PWM speed control; it is not a hobby-servo control implementation.

## Control interfaces

### Web dashboard
The ESP32 serves the dashboard directly. It includes six motor cards, keyboard controls, PWM sliders, a status panel, and an emergency-stop control.

### Python keyboard controls
The Python application supports keyboard commands for the arm axes and gripper. The spacebar sends the emergency-stop request.

### Hand gestures
The supplied hand-gesture logic controls the gripper only (it does not currently map hand gestures to all six arm axes):
- Open hand: open gripper
- Closed fist: close gripper
- Thumbs up: stop gripper

The Python application uses MediaPipe Hand Landmarker and OpenCV webcam frames.

## HTTP API implemented by the ESP32

| Route | Purpose |
|---|---|
| `/` | Serve the web dashboard |
| `/control?motor=...&dir=...&source=...` | Motor direction/control command |
| `/pwm?motor=...&value=...` | Set motor PWM value |
| `/stop` | Stop all motors |
| `/status` | Return system status JSON |

## Repository structure

```text
SCORBOT-ER2U-Robotic-Arm/
├── README.md
├── .gitignore
├── firmware/
│   └── ESP32/
│       └── SCORBOT_ESP32.ino
├── computer_vision/
│   ├── gesture_control.py
│   └── requirements.txt
├── hardware/
├── documentation/
└── media/
    ├── images/
    ├── screenshots/
    └── videos/
```

## Setup

### 1. ESP32 firmware
1. Open `firmware/ESP32/SCORBOT_ESP32.ino` in Arduino IDE.
2. Select the correct ESP32 board and port.
3. Replace `YOUR_WIFI_SSID` and `YOUR_WIFI_PASSWORD` with local network credentials.
4. Install the ArduinoJson library and ensure the ESP32 board package is installed.
5. Upload the firmware and note the IP address printed in the Serial Monitor.
6. Open `http://<ESP32-IP>/` on a device connected to the same network.

### 2. Python application
Use a Python environment compatible with the installed MediaPipe release.

```bash
cd computer_vision
python -m venv .venv
# Activate the environment, then:
pip install -r requirements.txt
```

Download the MediaPipe `hand_landmarker.task` model and place it beside `gesture_control.py`. The model file is intentionally excluded from this repository; consult the official MediaPipe documentation for the appropriate model asset.

Run:

```bash
python gesture_control.py
```

If automatic ESP32 discovery does not find the device, enter its IP address when prompted.

## Important review notes before hardware operation

- The firmware Wi-Fi credentials have been replaced with placeholders in this repository package. Never commit real credentials.
- Verify the actual actuator and driver hardware against the firmware pin mapping before powering the robot.
- The dashboard status display now accepts either an array or the firmware's comma-separated `activeMotors` string.
- Startup initializes the emergency-stop status as inactive after setting all motors to a stopped state.
- MediaPipe video timestamps use a monotonic clock to avoid repeated/non-increasing webcam timestamps.
- The Python source should be tested on the target machine with the required MediaPipe model, camera, and network.
- Test emergency stop and motion limits with the arm safely supported and at low power before normal operation.

## Media and documentation

Project photographs and dashboard screenshots can be added under `media/images/` and `media/screenshots/`. The demonstration video is included at [`media/videos/SCORBOT-ER2U-Demonstration.mp4`](media/videos/SCORBOT-ER2U-Demonstration.mp4). Because the video is approximately 100.7 MB, use Git LFS when publishing it to GitHub; see [`media/videos/README.md`](media/videos/README.md) for commands.

## Project status

This package organizes the source supplied for the project. It is not a claim that the extracted code has been compiled or validated on the target hardware.

## Project Gallery

### SCORBOT ER-2U Robotic Arm

The following photographs show the SCORBOT ER-2U robotic arm from multiple viewpoints.

<p align="center">
  <img src="media/images/scorbot-hardware-view-01.webp" alt="SCORBOT ER-2U robotic arm - angled view" width="32%">
  <img src="media/images/scorbot-hardware-view-02.webp" alt="SCORBOT ER-2U robotic arm - front view" width="32%">
  <img src="media/images/scorbot-hardware-view-03.webp" alt="SCORBOT ER-2U robotic arm - close view" width="32%">
</p>

<p align="center">
  <img src="media/images/scorbot-hardware-view-04.webp" alt="SCORBOT ER-2U robotic arm - rear view" width="32%">
  <img src="media/images/scorbot-hardware-view-05.webp" alt="SCORBOT ER-2U robotic arm - side view" width="32%">
  <img src="media/images/scorbot-hardware-view-06.webp" alt="SCORBOT ER-2U robotic arm - alternate side view" width="32%">
</p>

### Dashboard-Based Manual Control

The project includes a web dashboard for real-time manual control of the robotic arm.

<p align="center">
  <img src="media/screenshots/dashboard-control-demonstration.webp" alt="SCORBOT ER-2U dashboard control demonstration" width="85%">
</p>

### Web Dashboard Interface

The dashboard provides individual controls and PWM adjustment for the six motor channels.

<p align="center">
  <img src="media/screenshots/web-dashboard-motor-control.webp" alt="Web dashboard with six motor controls and PWM sliders" width="85%">
</p>

### Motor Driver and Wiring Assembly

The electronics assembly connects the ESP32 controller to the motor-driver circuitry.

<p align="center">
  <img src="media/images/motor-driver-and-wiring-assembly.webp" alt="Motor driver boards and wiring assembly" width="75%">
</p>

### Hand-Gesture Control Demonstration

The computer-vision interface uses hand gestures to interact with the robotic arm control system.

<p align="center">
  <img src="media/images/hand-gesture-control-demonstration.webp" alt="Hand gesture control demonstration with the SCORBOT arm" width="75%">
</p>

