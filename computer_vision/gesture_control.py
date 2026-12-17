import cv2
import mediapipe as mp
import requests
import threading
import time
import json
from mediapipe.tasks import python
from mediapipe.tasks.python import vision
from pynput import keyboard
import numpy as np

# ================= ESP32 CONFIGURATION =================
ESP32_IP = ""  # Will be auto-detected or entered manually
BASE_URL = f"http://{ESP32_IP}"

# ================= MEDIAPIPE SETUP =================
MODEL_PATH = "hand_landmarker.task"  # Update path as needed
tipID = [4, 8, 12, 16, 20]

# ================= GLOBAL VARIABLES =================
gripper_state = "STOP"
last_gripper_state = "STOP"
keyboard_control_active = False
hand_gesture_active = False
control_mode = "IDLE"
lock = threading.Lock()
system_status = {}
auto_connect = True
connected = False

# ================= NETWORK FUNCTIONS =================
def discover_esp32():
    """Try to discover ESP32 on local network"""
    common_ips = [
        "192.168.1.100", "192.168.1.101", "192.168.1.102",
        "192.168.4.1",  # ESP32 AP mode default
        "192.168.0.100", "192.168.0.101"
    ]
    
    print("🔍 Searching for ESP32...")
    for ip in common_ips:
        try:
            url = f"http://{ip}/status"
            response = requests.get(url, timeout=1)
            if response.status_code == 200:
                print(f"✅ Found ESP32 at: {ip}")
                return ip
        except:
            continue
    
    return None

def connect_to_esp32():
    """Connect to ESP32 web server"""
    global ESP32_IP, BASE_URL, connected, system_status
    
    if not ESP32_IP:
        discovered_ip = discover_esp32()
        if discovered_ip:
            ESP32_IP = discovered_ip
            BASE_URL = f"http://{ESP32_IP}"
        else:
            ESP32_IP = input("Enter ESP32 IP address: ").strip()
            BASE_URL = f"http://{ESP32_IP}"
    
    try:
        # Test connection
        response = requests.get(f"{BASE_URL}/status", timeout=2)
        if response.status_code == 200:
            system_status = response.json()
            connected = True
            print(f"✅ Connected to ESP32 at {ESP32_IP}")
            print(f"   Control Mode: {system_status.get('controlMode', 'N/A')}")
            print(f"   IP Address: {system_status.get('ipAddress', 'N/A')}")
            print(f"   WiFi Strength: {system_status.get('wifiStrength', 'N/A')} dBm")
            return True
    except Exception as e:
        print(f"❌ Connection failed: {e}")
        connected = False
        return False

# ================= HTTP CONTROL FUNCTIONS =================
def send_motor_command(motor, direction, source="PYTHON"):
    """Send motor command to ESP32 via HTTP"""
    try:
        dir_str = ""
        if direction == 1:
            dir_str = "OPEN" if motor == 6 else "UP" if motor in [2,3,4] else "CW"
        elif direction == -1:
            dir_str = "CLOSE" if motor == 6 else "DOWN" if motor in [2,3,4] else "CCW"
        else:
            dir_str = "STOP"
        
        url = f"{BASE_URL}/control?motor={motor}&dir={dir_str}&source={source}"
        response = requests.get(url, timeout=0.5)
        if response.status_code == 200:
            return True
    except Exception as e:
        print(f"⚠️ Command failed: {e}")
        return False

def send_pwm(motor, value):
    """Send PWM value to ESP32"""
    try:
        url = f"{BASE_URL}/pwm?motor={motor}&value={value}"
        response = requests.get(url, timeout=0.5)
        return response.status_code == 200
    except:
        return False

def emergency_stop():
    """Send emergency stop command"""
    try:
        url = f"{BASE_URL}/stop"
        response = requests.get(url, timeout=0.5)
        if response.status_code == 200:
            print("🛑 Emergency Stop Activated")
            return True
    except:
        return False

def get_status():
    """Get system status from ESP32"""
    try:
        response = requests.get(f"{BASE_URL}/status", timeout=1)
        if response.status_code == 200:
            return response.json()
    except:
        return None
    return None

# ================= GRIPPER CONTROL =================
def control_gripper(action, source="GESTURE"):
    """Control gripper based on action"""
    global gripper_state, last_gripper_state
    
    with lock:
        if action == "OPEN":
            if gripper_state != "OPEN":
                gripper_state = "OPEN"
                send_motor_command(6, 1, source)
                print(f"🤖 Gripper: OPEN ({source})")
        elif action == "CLOSE":
            if gripper_state != "CLOSE":
                gripper_state = "CLOSE"
                send_motor_command(6, -1, source)
                print(f"🤖 Gripper: CLOSE ({source})")
        elif action == "STOP":
            if gripper_state != "STOP":
                gripper_state = "STOP"
                send_motor_command(6, 0, source)
                print(f"🤖 Gripper: STOP ({source})")
        
        last_gripper_state = gripper_state

# ================= KEYBOARD CONTROL =================
def on_press(key):
    """Handle keyboard press events"""
    global keyboard_control_active
    
    try:
        # Emergency Stop (Space)
        if key == keyboard.Key.space:
            emergency_stop()
            keyboard_control_active = True
            return
        
        # Motor controls
        elif hasattr(key, 'char'):
            keyboard_control_active = True
            
            # Gripper controls
            if key.char == 'v':
                control_gripper("OPEN", "KEYBOARD")
            elif key.char == 'c':
                control_gripper("CLOSE", "KEYBOARD")
            elif key.char == 'b':
                control_gripper("STOP", "KEYBOARD")
            
            # PWM controls
            elif key.char == '1':
                send_pwm(6, 100)
                print("⚙️ Gripper PWM: 100")
            elif key.char == '2':
                send_pwm(6, 150)
                print("⚙️ Gripper PWM: 150")
            elif key.char == '3':
                send_pwm(6, 200)
                print("⚙️ Gripper PWM: 200")
            
            # Other motor controls
            elif key.char == 'w':
                send_motor_command(2, 1, "KEYBOARD")  # Shoulder up
            elif key.char == 's':
                send_motor_command(2, -1, "KEYBOARD") # Shoulder down
            elif key.char == 'e':
                send_motor_command(3, 1, "KEYBOARD")  # Elbow up
            elif key.char == 'd':
                send_motor_command(3, -1, "KEYBOARD") # Elbow down
            elif key.char == 'r':
                send_motor_command(4, 1, "KEYBOARD")  # Wrist pitch up
            elif key.char == 'f':
                send_motor_command(4, -1, "KEYBOARD") # Wrist pitch down
            elif key.char == 't':
                send_motor_command(5, 1, "KEYBOARD")  # Wrist roll CW
            elif key.char == 'g':
                send_motor_command(5, -1, "KEYBOARD") # Wrist roll CCW
            elif key.char == 'y':
                send_motor_command(1, 1, "KEYBOARD")  # Base CW
            elif key.char == 'h':
                send_motor_command(1, -1, "KEYBOARD") # Base CCW
            
            # System controls
            elif key.char == 'i':
                status = get_status()
                if status:
                    print(f"\n📊 System Status:")
                    print(f"   Control Mode: {status.get('controlMode')}")
                    print(f"   Active Motors: {status.get('activeMotors') or 'None'}")
                    print(f"   WiFi Strength: {status.get('wifiStrength')} dBm")
                    print(f"   Uptime: {status.get('uptime')} seconds")
            
            elif key.char == 'q':
                print("\n🔄 Quitting...")
                return False  # Stop listener
                
    except AttributeError:
        pass

def on_release(key):
    """Handle keyboard release events"""
    global keyboard_control_active
    
    try:
        if hasattr(key, 'char'):
            # Stop motors when keys are released
            if key.char in ['v', 'c']:
                control_gripper("STOP", "KEYBOARD")
            
            # Stop other motors
            elif key.char in ['w', 's']:
                send_motor_command(2, 0, "KEYBOARD")
            elif key.char in ['e', 'd']:
                send_motor_command(3, 0, "KEYBOARD")
            elif key.char in ['r', 'f']:
                send_motor_command(4, 0, "KEYBOARD")
            elif key.char in ['t', 'g']:
                send_motor_command(5, 0, "KEYBOARD")
            elif key.char in ['y', 'h']:
                send_motor_command(1, 0, "KEYBOARD")
    
    except AttributeError:
        pass
    
    # Reset keyboard control flag after a delay
    threading.Timer(0.5, reset_keyboard_flag).start()

def reset_keyboard_flag():
    """Reset keyboard control flag"""
    global keyboard_control_active
    keyboard_control_active = False

# ================= HAND GESTURE DETECTION =================
def initialize_mediapipe():
    """Initialize MediaPipe hand landmarker"""
    try:
        BaseOptions = python.BaseOptions
        HandLandmarker = vision.HandLandmarker
        HandLandmarkerOptions = vision.HandLandmarkerOptions
        VisionRunningMode = vision.RunningMode

        options = HandLandmarkerOptions(
            base_options=BaseOptions(model_asset_path=MODEL_PATH),
            running_mode=VisionRunningMode.VIDEO,
            num_hands=1,
            min_hand_detection_confidence=0.5,
            min_hand_presence_confidence=0.5,
            min_tracking_confidence=0.5
        )

        return HandLandmarker.create_from_options(options)
    except Exception as e:
        print(f"❌ Failed to initialize MediaPipe: {e}")
        print("Please download the hand_landmarker.task file from:")
        print("https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task")
        return None

def process_hand_gesture(lmList, hand_label):
    """Process hand landmarks to detect gestures"""
    global hand_gesture_active, gripper_state
    
    if not lmList or keyboard_control_active:
        hand_gesture_active = False
        return
    
    fingers = []
    
    # ---- THUMB (HAND-AWARE LOGIC) ----
    if hand_label == "Right":
        fingers.append(1 if lmList[4][1] > lmList[3][1] else 0)
    else:  # Left hand
        fingers.append(1 if lmList[4][1] < lmList[3][1] else 0)

    # ---- OTHER FINGERS ----
    for i in range(1, 5):
        fingers.append(1 if lmList[tipID[i]][2] < lmList[tipID[i] - 2][2] else 0)

    total = fingers.count(1)
    
    # ---- GRIPPER CONTROL ----
    hand_gesture_active = True
    
    if total == 5:  # All fingers open
        if gripper_state != "OPEN":
            control_gripper("OPEN", "GESTURE")
    elif total == 0:  # Fist
        if gripper_state != "CLOSE":
            control_gripper("CLOSE", "GESTURE")
    elif fingers == [1, 0, 0, 0, 0]:  # Thumbs up
        if gripper_state != "STOP":
            control_gripper("STOP", "GESTURE")
    else:
        # Don't change state for other gestures
        pass

# ================= VISUALIZATION FUNCTIONS =================
def draw_gripper_visualization(frame, x, y, width, height, state):
    """Draw gripper visualization on frame"""
    # Gripper base
    cv2.rectangle(frame, (x, y), (x + width, y + 20), (100, 100, 100), -1)
    
    # Finger positions based on state
    if state == "OPEN":
        left_finger = [(x + 20, y), (x, y - height), (x + 40, y - height), (x + 40, y)]
        right_finger = [(x + width - 20, y), (x + width, y - height), 
                       (x + width - 40, y - height), (x + width - 40, y)]
        color = (0, 200, 255)  # Orange for open
    elif state == "CLOSE":
        left_finger = [(x + 20, y), (x + 30, y - height), (x + 40, y - height), (x + 40, y)]
        right_finger = [(x + width - 20, y), (x + width - 30, y - height),
                       (x + width - 40, y - height), (x + width - 40, y)]
        color = (0, 0, 255)  # Red for close
    else:  # STOP
        left_finger = [(x + 20, y), (x + 15, y - height), (x + 40, y - height), (x + 40, y)]
        right_finger = [(x + width - 20, y), (x + width - 15, y - height),
                       (x + width - 40, y - height), (x + width - 40, y)]
        color = (0, 255, 0)  # Green for stop
    
    cv2.fillPoly(frame, [np.array(left_finger, np.int32)], color)
    cv2.fillPoly(frame, [np.array(right_finger, np.int32)], color)
    
    return frame

def draw_control_panel(frame, width, height):
    """Draw control panel overlay"""
    panel_height = 180
    panel = np.zeros((panel_height, width, 3), dtype=np.uint8)
    
    # Title
    cv2.putText(panel, "SCORBOT-ER 2U CONTROL SYSTEM", (10, 30),
                cv2.FONT_HERSHEY_SIMPLEX, 0.7, (255, 255, 255), 2)
    
    # Connection status
    status_color = (0, 255, 0) if connected else (0, 0, 255)
    status_text = f"CONNECTED: {ESP32_IP}" if connected else "DISCONNECTED"
    cv2.putText(panel, status_text, (10, 60),
                cv2.FONT_HERSHEY_SIMPLEX, 0.6, status_color, 2)
    
    # Control mode
    mode_text = f"MODE: {control_mode}"
    cv2.putText(panel, mode_text, (10, 90),
                cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 0), 2)
    
    # Gripper state
    state_color = (0, 255, 0) if gripper_state == "STOP" else \
                 (0, 200, 255) if gripper_state == "OPEN" else (0, 0, 255)
    cv2.putText(panel, f"GRIPPER: {gripper_state}", (10, 120),
                cv2.FONT_HERSHEY_SIMPLEX, 0.6, state_color, 2)
    
    # Control indicators
    cv2.putText(panel, "Keyboard: V=Open C=Close B=Stop", (10, 150),
                cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)
    
    # Blend panel with frame
    frame[0:panel_height, 0:width] = cv2.addWeighted(
        frame[0:panel_height, 0:width], 0.3, panel, 0.7, 0)
    
    return frame

# ================= MAIN FUNCTION =================
def main():
    global connected, control_mode, system_status
    
    print("=" * 60)
    print("SCORBOT-ER 2U DUAL CONTROL SYSTEM")
    print("=" * 60)
    
    # Connect to ESP32
    if not connect_to_esp32():
        print("⚠️ Running in offline mode (visual only)")
    
    # Initialize MediaPipe
    detector = initialize_mediapipe()
    if not detector:
        print("❌ MediaPipe initialization failed. Exiting...")
        return
    
    # Start keyboard listener
    print("\n🎮 Starting keyboard listener...")
    keyboard_listener = keyboard.Listener(
        on_press=on_press,
        on_release=on_release)
    keyboard_listener.start()
    
    # Initialize video capture
    video = cv2.VideoCapture(0)
    if not video.isOpened():
        print("❌ Cannot open webcam")
        return
    
    video.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
    video.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)
    
    # FPS calculation
    fps_start_time = time.time()
    fps_frame_count = 0
    fps = 0
    
    # Status update timer
    last_status_update = 0
    
    print("\n✅ System Ready!")
    print("\n=== CONTROL GUIDE ===")
    print("GRIPPER: V=Open, C=Close, B=Stop")
    print("SHOULDER: W=Up, S=Down")
    print("ELBOW: E=Up, D=Down")
    print("WRIST: R=Pitch Up, F=Pitch Down")
    print("WRIST ROLL: T=CW, G=CCW")
    print("BASE: Y=CW, H=CCW")
    print("PWM: 1=100, 2=150, 3=200")
    print("INFO: I=System Status")
    print("EMERGENCY: SPACE=Stop All")
    print("QUIT: Q or close window")
    print("=" * 60)
    
    while True:
        ret, frame = video.read()
        if not ret:
            print("❌ Failed to grab frame")
            break
        
        h, w, _ = frame.shape
        
        # Flip frame horizontally for mirror effect
        frame = cv2.flip(frame, 1)
        
        # Process hand gesture
        rgb_frame = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        mp_image = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb_frame)
        
        timestamp = int(time.monotonic() * 1000)
        result = detector.detect_for_video(mp_image, timestamp)
        
        lmList = []
        hand_label = None
        
        if result.hand_landmarks:
            hand_landmarks = result.hand_landmarks[0]
            hand_label = result.handedness[0][0].category_name
            
            for id, lm in enumerate(hand_landmarks):
                cx, cy = int(lm.x * w), int(lm.y * h)
                lmList.append([id, cx, cy])
                cv2.circle(frame, (cx, cy), 5, (255, 0, 255), cv2.FILLED)
        
        # Process hand gesture if detected
        if lmList:
            process_hand_gesture(lmList, hand_label)
            
            # Draw hand connections
            connections = [(0,1),(1,2),(2,3),(3,4),  # Thumb
                          (0,5),(5,6),(6,7),(7,8),  # Index
                          (0,9),(9,10),(10,11),(11,12),  # Middle
                          (0,13),(13,14),(14,15),(15,16),  # Ring
                          (0,17),(17,18),(18,19),(19,20)]  # Pinky
            
            for connection in connections:
                start_idx, end_idx = connection
                if start_idx < len(lmList) and end_idx < len(lmList):
                    x1, y1 = lmList[start_idx][1], lmList[start_idx][2]
                    x2, y2 = lmList[end_idx][1], lmList[end_idx][2]
                    cv2.line(frame, (x1, y1), (x2, y2), (0, 255, 0), 2)
            
            # Display hand info
            cv2.putText(frame, f"Hand: {hand_label}", (10, h - 60),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
            
            # Display gesture info
            if hand_gesture_active:
                cv2.putText(frame, "Gesture Control: ACTIVE", (10, h - 30),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 255), 2)
        
        # Update system status periodically
        current_time = time.time()
        if connected and current_time - last_status_update > 2:
            system_status = get_status()
            if system_status:
                control_mode = system_status.get("controlMode", "IDLE")
            last_status_update = current_time
        
        # Update control mode display
        if keyboard_control_active:
            current_mode = "KEYBOARD"
        elif hand_gesture_active:
            current_mode = "GESTURE"
        else:
            current_mode = control_mode
        
        # Draw control panel
        frame = draw_control_panel(frame, w, h)
        
        # Draw gripper visualization
        gripper_width = 100
        gripper_height = 80
        gripper_x = w - gripper_width - 20
        gripper_y = h - gripper_height - 20
        frame = draw_gripper_visualization(frame, gripper_x, gripper_y, 
                                          gripper_width, gripper_height, gripper_state)
        
        # Draw gesture legend
        legend_x = gripper_x - 200
        cv2.putText(frame, "HAND GESTURES:", (legend_x, gripper_y - 60),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)
        cv2.putText(frame, "Open Hand = Open Gripper", (legend_x, gripper_y - 40),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)
        cv2.putText(frame, "Fist = Close Gripper", (legend_x, gripper_y - 20),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 0, 255), 1)
        cv2.putText(frame, "Thumb Up = Stop", (legend_x, gripper_y),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 0), 1)
        
        # Calculate FPS
        fps_frame_count += 1
        if time.time() - fps_start_time >= 1.0:
            fps = fps_frame_count
            fps_frame_count = 0
            fps_start_time = time.time()
        
        # Display FPS
        cv2.putText(frame, f"FPS: {fps}", (w - 100, 30),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 0), 2)
        
        # Display quit instruction
        cv2.putText(frame, "Press 'Q' to quit", (w - 150, h - 10),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1)
        
        cv2.imshow("SCORBOT-ER 2U - Dual Control", frame)
        
        # Check for quit
        key = cv2.waitKey(1) & 0xFF
        if key == ord('q') or key == 27:  # 'q' or ESC
            break
    
    # Cleanup
    video.release()
    cv2.destroyAllWindows()
    keyboard_listener.stop()
    
    # Send stop command before quitting
    if connected:
        emergency_stop()
    
    print("\n✅ System shutdown complete")

if __name__ == "__main__":
    main()
