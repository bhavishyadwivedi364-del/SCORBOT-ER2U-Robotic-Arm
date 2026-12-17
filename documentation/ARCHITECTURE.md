# System architecture

```text
Web browser
    | HTTP (same Wi-Fi network)
    v
ESP32 WebServer ----> Motor drivers ----> Six DC motor channels
    ^
    | HTTP requests / JSON status
    |
Python application (PC)
    |
    +-- OpenCV webcam capture
    +-- MediaPipe Hand Landmarker
    +-- Keyboard listener
```

The ESP32 is the central controller and hosts the dashboard. The browser and Python application are separate clients of the same ESP32 HTTP API. The hand-gesture code currently recognizes open hand, fist, and thumbs-up gestures for gripper open, close, and stop respectively. Keyboard commands provide control of the other axes and gripper.
