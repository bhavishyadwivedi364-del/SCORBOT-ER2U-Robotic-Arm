#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// ================= WIFI =================
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

WebServer server(80);

// ================= MOTOR PIN DEFINITIONS =================
// BTS7960 Pins (Motors 1-3)
#define ENABLE_PIN 13

#define M1_RPWM 25  // Base
#define M1_LPWM 26

#define M2_RPWM 27  // Shoulder
#define M2_LPWM 14

#define M3_RPWM 12  // Elbow
#define M3_LPWM 15

// L298N Pins (Motors 4-6)
#define M4_EN  32   // Wrist Pitch
#define M4_IN1 33
#define M4_IN2 21

#define M5_EN  23   // Wrist Roll
#define M5_IN1 17
#define M5_IN2 16

#define M6_EN  18   // Gripper
#define M6_IN1 19
#define M6_IN2 22

// ================= GLOBAL VARIABLES =================
int motorPWM[6] = {100, 80, 90, 160, 180, 200}; // Base, Shoulder, Elbow, Wrist Pitch, Wrist Roll, Gripper
bool motorsMoving[6] = {false, false, false, false, false, false};
int motorDirections[6] = {0, 0, 0, 0, 0, 0}; // 0=stop, 1=forward/CW/Up/Open, -1=reverse/CCW/Down/Close

// Current state variables for API
String controlMode = "IDLE";  // "WEB", "KEYBOARD", "GESTURE"
unsigned long lastControlTime = 0;
bool emergencyStopActive = false;

// ================= SETUP PINS =================
void setupPins() {
  // Enable BTS7960
  pinMode(ENABLE_PIN, OUTPUT);
  digitalWrite(ENABLE_PIN, HIGH);
  
  // Set BTS7960 pins as outputs
  pinMode(M1_RPWM, OUTPUT);
  pinMode(M1_LPWM, OUTPUT);
  pinMode(M2_RPWM, OUTPUT);
  pinMode(M2_LPWM, OUTPUT);
  pinMode(M3_RPWM, OUTPUT);
  pinMode(M3_LPWM, OUTPUT);
  
  // Set L298N pins as outputs
  pinMode(M4_EN, OUTPUT);
  pinMode(M4_IN1, OUTPUT);
  pinMode(M4_IN2, OUTPUT);
  pinMode(M5_EN, OUTPUT);
  pinMode(M5_IN1, OUTPUT);
  pinMode(M5_IN2, OUTPUT);
  pinMode(M6_EN, OUTPUT);
  pinMode(M6_IN1, OUTPUT);
  pinMode(M6_IN2, OUTPUT);
  
  // Initialize all motors to stop
  stopAllMotors();
}

// ================= MOTOR CONTROL FUNCTIONS =================
void stopAllMotors() {
  // Stop BTS7960 motors
  analogWrite(M1_RPWM, 0);
  analogWrite(M1_LPWM, 0);
  analogWrite(M2_RPWM, 0);
  analogWrite(M2_LPWM, 0);
  analogWrite(M3_RPWM, 0);
  analogWrite(M3_LPWM, 0);
  
  // Stop L298N motors
  analogWrite(M4_EN, 0);
  analogWrite(M5_EN, 0);
  analogWrite(M6_EN, 0);
  
  // Set direction pins for L298N to brake
  digitalWrite(M4_IN1, LOW);
  digitalWrite(M4_IN2, LOW);
  digitalWrite(M5_IN1, LOW);
  digitalWrite(M5_IN2, LOW);
  digitalWrite(M6_IN1, LOW);
  digitalWrite(M6_IN2, LOW);
  
  // Reset movement states
  for(int i = 0; i < 6; i++) {
    motorsMoving[i] = false;
    motorDirections[i] = 0;
  }
  
  emergencyStopActive = true;
  Serial.println("All motors stopped");
}

void controlMotor(int motor, int direction, String source = "WEB") {
  if(motor < 1 || motor > 6) return;
  
  // Update control mode
  controlMode = source;
  lastControlTime = millis();
  
  int pwmValue = motorPWM[motor-1];
  
  // Stop motor first
  switch(motor) {
    case 1: // Base (BTS7960)
      analogWrite(M1_RPWM, 0);
      analogWrite(M1_LPWM, 0);
      break;
    case 2: // Shoulder (BTS7960)
      analogWrite(M2_RPWM, 0);
      analogWrite(M2_LPWM, 0);
      break;
    case 3: // Elbow (BTS7960)
      analogWrite(M3_RPWM, 0);
      analogWrite(M3_LPWM, 0);
      break;
    case 4: // Wrist Pitch (L298N)
      analogWrite(M4_EN, 0);
      digitalWrite(M4_IN1, LOW);
      digitalWrite(M4_IN2, LOW);
      break;
    case 5: // Wrist Roll (L298N)
      analogWrite(M5_EN, 0);
      digitalWrite(M5_IN1, LOW);
      digitalWrite(M5_IN2, LOW);
      break;
    case 6: // Gripper (L298N)
      analogWrite(M6_EN, 0);
      digitalWrite(M6_IN1, LOW);
      digitalWrite(M6_IN2, LOW);
      break;
  }
  
  // Update movement states
  if(direction == 0) {
    motorsMoving[motor-1] = false;
    motorDirections[motor-1] = 0;
    Serial.printf("[%s] Motor %d stopped\n", source.c_str(), motor);
    return;
  }
  
  motorsMoving[motor-1] = true;
  motorDirections[motor-1] = direction;
  
  // Apply movement based on direction
  switch(motor) {
    case 1: // Base: CW=Right, CCW=Left
      if(direction == 1) { // CW
        analogWrite(M1_RPWM, pwmValue);
        analogWrite(M1_LPWM, 0);
        Serial.printf("[%s] Motor 1 (Base) CW at PWM: %d\n", source.c_str(), pwmValue);
      } else { // CCW
        analogWrite(M1_RPWM, 0);
        analogWrite(M1_LPWM, pwmValue);
        Serial.printf("[%s] Motor 1 (Base) CCW at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
      
    case 2: // Shoulder: Up, Down
      if(direction == 1) { // Up
        analogWrite(M2_RPWM, pwmValue);
        analogWrite(M2_LPWM, 0);
        Serial.printf("[%s] Motor 2 (Shoulder) UP at PWM: %d\n", source.c_str(), pwmValue);
      } else { // Down
        analogWrite(M2_RPWM, 0);
        analogWrite(M2_LPWM, pwmValue);
        Serial.printf("[%s] Motor 2 (Shoulder) DOWN at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
      
    case 3: // Elbow: Up, Down
      if(direction == 1) { // Up
        analogWrite(M3_RPWM, pwmValue);
        analogWrite(M3_LPWM, 0);
        Serial.printf("[%s] Motor 3 (Elbow) UP at PWM: %d\n", source.c_str(), pwmValue);
      } else { // Down
        analogWrite(M3_RPWM, 0);
        analogWrite(M3_LPWM, pwmValue);
        Serial.printf("[%s] Motor 3 (Elbow) DOWN at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
      
    case 4: // Wrist Pitch: Up, Down
      analogWrite(M4_EN, pwmValue);
      if(direction == 1) { // Up
        digitalWrite(M4_IN1, HIGH);
        digitalWrite(M4_IN2, LOW);
        Serial.printf("[%s] Motor 4 (Wrist Pitch) UP at PWM: %d\n", source.c_str(), pwmValue);
      } else { // Down
        digitalWrite(M4_IN1, LOW);
        digitalWrite(M4_IN2, HIGH);
        Serial.printf("[%s] Motor 4 (Wrist Pitch) DOWN at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
      
    case 5: // Wrist Roll: CW, CCW
      analogWrite(M5_EN, pwmValue);
      if(direction == 1) { // CW
        digitalWrite(M5_IN1, HIGH);
        digitalWrite(M5_IN2, LOW);
        Serial.printf("[%s] Motor 5 (Wrist Roll) CW at PWM: %d\n", source.c_str(), pwmValue);
      } else { // CCW
        digitalWrite(M5_IN1, LOW);
        digitalWrite(M5_IN2, HIGH);
        Serial.printf("[%s] Motor 5 (Wrist Roll) CCW at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
      
    case 6: // Gripper: Open, Close
      analogWrite(M6_EN, pwmValue);
      if(direction == 1) { // Open
        digitalWrite(M6_IN1, HIGH);
        digitalWrite(M6_IN2, LOW);
        Serial.printf("[%s] Motor 6 (Gripper) OPEN at PWM: %d\n", source.c_str(), pwmValue);
      } else { // Close
        digitalWrite(M6_IN1, LOW);
        digitalWrite(M6_IN2, HIGH);
        Serial.printf("[%s] Motor 6 (Gripper) CLOSE at PWM: %d\n", source.c_str(), pwmValue);
      }
      break;
  }
  
  emergencyStopActive = false;
}

void setMotorPWM(int motor, int pwmValue) {
  if(motor >= 1 && motor <= 6 && pwmValue >= 0 && pwmValue <= 255) {
    motorPWM[motor-1] = pwmValue;
    // Update motor if it's currently running
    if(motorsMoving[motor-1]) {
      controlMotor(motor, motorDirections[motor-1], "PWM_UPDATE");
    }
    Serial.printf("Motor %d PWM set to: %d\n", motor, pwmValue);
  }
}

// ================= WEB SERVER ROUTES =================
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>SCORBOT-ER 2u Control Dashboard</title>
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<style>
:root{
  --bg:#f4f1ff;
  --card:#ffffff;
  --border:#e6e6f0;
  --violet:#7c4dff;
  --yellow:#ff2600;
  --cyan:#38bdf8;
  --orange:#ff8017;
  --green:#22c55e;
  --pink:#ec4899;
  --text:#1f2937;
}
*{box-sizing:border-box}
body{
  margin:0;
  font-family:"Inter",Segoe UI,sans-serif;
  background:var(--bg);
  color:var(--text);
}
.container{
  max-width:1400px;
  margin:auto;
  padding:24px;
}
/* HEADER */
.header{
  display:flex;
  justify-content:space-between;
  align-items:center;
  margin-bottom:26px;
}
.dash{
  display:flex;
  gap:8px;
  font-weight:600;
  background: #1f2937;
  color: #f4f1ff;
  box-shadow:0 5px 20px color-mix(in srgb, var(--violet) 45%, transparent);
  padding:4px 10px;
  border-radius:5px;
}
.dot{
  width:10px;height:10px;
  border-radius:50%;
  background:var(--green);
  box-shadow:0 0 10px var(--green);
}
/* DASHBOARD */
.dashboard{
  display:grid;
  grid-template-columns: 3fr 1.2fr;
  gap:24px;
}
@media(max-width:900px){
  .dashboard{grid-template-columns:1fr;}
}
/* MOTOR GRID – 3 × 2 */
.grid{
  display:grid;
  grid-template-columns:repeat(3, minmax(220px, 1fr));
  gap:22px;
}
@media(max-width:900px){
  .grid{grid-template-columns:repeat(2,1fr);}
}
@media(max-width:600px){
  .grid{grid-template-columns:1fr;}
}
/* MOTOR CARD */
.motor{
  background:var(--card);
  border:1px solid var(--border);
  border-radius:18px;
  padding:18px;
  color:var(--violet);
  transition:transform .25s ease;
  position: relative;
}
.motor.active{
  transform:translateY(-6px);
  color:#fff;
}
.motor h3{margin:0 0 10px;font-size:.95rem;color: #1e40af;}
.motor.active h3{color: #fff;}
/* VISUAL */
.visual{
  height:105px;
  display:flex;
  justify-content:center;
  align-items:center;
}
.rotor{
  width:54px;height:54px;
  border:3px solid currentColor;
  border-radius:50%;
  position:relative;
  transition:transform 1s ease;
}
.rotor::after{
  content:"";
  width:3px;height:16px;
  background:currentColor;
  position:absolute;
  top:6px;left:50%;
  transform:translateX(-50%);
}
.arm{
  height:6px;
  background:currentColor;
  border-radius:6px;
  transform-origin:left center;
  transition:transform 1s ease;
}
/* GRIPPER */
.gripper{width:60px;height:40px;position:relative}
.finger{
  width:6px;height:30px;
  background:currentColor;
  position:absolute;
  top:5px;
  transition:transform .8s ease;
}
.left{left:18px}
.right{right:18px}
/* KEYS */
.keys{display:flex;gap:6px;margin-top:10px}
.key{
  background:#ede9ff;
  color:#4c1d95;
  font-size:.9rem;
  padding:4px 7px;
  border-radius:6px;
  font-family:monospace;
  font-weight: 550;
}
.motor.active .key{background:rgba(255,255,255,.25);color:#fff}
/* STATES */
.state{
  position:absolute;
  right:18px;
  background:#fff;
  padding:4px 10px;
  border-radius:999px;
  color: var(--violet);
  margin-top:10px;
  font-size: .9rem;
  font-weight:400;
}
.motor.active .state{
  color:var(--active);
  font-weight: 600;
}
/* COLORS */
.base{--active:var(--violet)}
.shoulder{--active:var(--yellow)}
.elbow{--active:var(--cyan)}
.wristp{--active:var(--orange)}
.wristr{--active:var(--pink)}
.grip{--active:var(--green)}
.motor.active{
  background:var(--active);
  box-shadow:0 18px 40px color-mix(in srgb, var(--active) 45%, transparent);
}
/* RPM PANEL */
.rpm-panel{
  background:#fff;
  border:1px solid var(--border);
  border-radius:18px;
  padding:18px;
  display:flex;
  flex-direction:column;
  gap:14px;
}
.rpm-panel h3{
    margin: 0 0 10px;
    text-align: center;
}
.rpm{font-size:.85rem;font-weight:600}
.rpm input{width:100%}
/* RPM HEAD */
.rpm-head{
  display:flex;
  justify-content:space-between;
  align-items:center;
  font-size:.85rem;
  font-weight:600;
}
/* RPM VALUE BADGE */
.rpm-value{
  padding:3px 10px;
  border-radius:999px;
  font-size:.75rem;
  color:#fff;
  background:var(--active);
}
/* SLIDER WRAP */
.slider-wrap{
  position:relative;
  margin-top:6px;
}
/* RANGE INPUT */
.rpm input[type=range]{
  width:100%;
  appearance:none;
  height:8px;
  border-radius:999px;
  outline:none;
  background:#e5e7eb;
}
/* THUMB */
.rpm input[type=range]::-webkit-slider-thumb{
  appearance:none;
  width:18px;
  height:18px;
  border-radius:50%;
  background:var(--active);
  border:3px solid #fff;
  box-shadow:0 4px 10px rgba(0,0,0,.2);
  cursor:pointer;
}
/* EMERGENCY */
.emergency{
  margin-top:20px;
  padding:14px 22px;
  border-radius:14px;
  background:#fff;
  border:1px solid var(--border);
  font-weight:600;
}
/* STATUS PANEL */
.status-panel {
  background: #fff;
  border: 1px solid var(--border);
  border-radius: 18px;
  padding: 18px;
  margin-top: 24px;
}
.status-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  margin-bottom: 16px;
}
.status-item {
  display: flex;
  justify-content: space-between;
  padding: 8px 0;
  border-bottom: 1px solid #eee;
}
.status-label {
  color: #666;
}
.status-value {
  font-weight: 600;
}
.status-good {
  color: var(--green);
}
.status-warning {
  color: var(--orange);
}
.status-danger {
  color: var(--yellow);
}
</style>
</head>
<body>
<div class="container">
<div class="header">
  <h1 style="
    padding: 2px 10px;
    border-radius: 8px;
    border-bottom: 3px solid #1e40af;
    box-shadow: 0 5px 2px color-mix(in srgb, var(--violet) 45%, transparent);
  ">SCORBOT-ER 2U</h1>
  <div class="dash">CONTROL PANEL</div>
</div>
<div class="dashboard">
<div class="grid" id="motors"></div>
<div class="rpm-panel">
  <h3>⚙ Motor PWM</h3>
  <div class="rpm base">
    <div class="rpm-head">
      <span>Base</span>
      <span class="rpm-value">100</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="100" id="pwm1">      
    </div>
  </div>
  <div class="rpm shoulder">
    <div class="rpm-head">
      <span>Shoulder</span>
      <span class="rpm-value">80</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="80" id="pwm2">      
    </div>
  </div>
  <div class="rpm elbow">
    <div class="rpm-head">
      <span>Elbow</span>
      <span class="rpm-value">90</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="90" id="pwm3">      
    </div>
  </div>
  <div class="rpm wristp">
    <div class="rpm-head">
      <span>Wrist Pitch</span>
      <span class="rpm-value">160</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="160" id="pwm4">      
    </div>
  </div>
  <div class="rpm wristr">
    <div class="rpm-head">
      <span>Wrist Roll</span>
      <span class="rpm-value">180</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="180" id="pwm5">      
    </div>
  </div>
  <div class="rpm grip">
    <div class="rpm-head">
      <span>Gripper</span>
      <span class="rpm-value">200</span>
    </div>
    <div class="slider-wrap">
      <input type="range" min="0" max="255" step="5" value="200" id="pwm6">      
    </div>
  </div>
</div>
</div>
<div class="status-panel">
  <div class="status-header">
    <h3>📊 System Status</h3>
    <button id="refreshStatus" style="
      background: var(--violet);
      color: white;
      border: none;
      padding: 8px 16px;
      border-radius: 8px;
      cursor: pointer;
    ">🔄 Refresh</button>
  </div>
  <div id="statusContent">
    <div class="status-item">
      <span class="status-label">Control Mode:</span>
      <span class="status-value" id="statusMode">Loading...</span>
    </div>
    <div class="status-item">
      <span class="status-label">Emergency Stop:</span>
      <span class="status-value" id="statusEmergency">Loading...</span>
    </div>
    <div class="status-item">
      <span class="status-label">Active Motors:</span>
      <span class="status-value" id="statusMotors">Loading...</span>
    </div>
    <div class="status-item">
      <span class="status-label">WiFi Strength:</span>
      <span class="status-value" id="statusWiFi">Loading...</span>
    </div>
  </div>
</div>
<div class="emergency" id="emergencyBtn">🛑 Emergency Stop → <span class="key">SPACE</span></div>
</div>
<script>
const motors = Array(7).fill("STOP");
const pwmValues = [0, 100, 80, 90, 160, 180, 200];

const config=[
  null,
  {name:"BASE",cls:"base"},
  {name:"SHOULDER",cls:"shoulder"},
  {name:"ELBOW",cls:"elbow"},
  {name:"WRIST PITCH",cls:"wristp"},
  {name:"WRIST ROLL",cls:"wristr"},
  {name:"GRIPPER",cls:"grip"}
];

const keys=[
  null,
  ["←","→"],
  ["W","S"],
  ["E","D"],
  ["R","F"],
  ["T","G"],
  ["V","C"]
];

const root=document.getElementById("motors");

for(let i=1;i<=6;i++){
  root.innerHTML+=`
    <div class="motor ${config[i].cls}" id="M${i}">
      <h3>${config[i].name}</h3>
      <div class="visual">
        ${i===1||i===5?`<div class="rotor" id="V${i}"></div>`:""}
        ${i>=2&&i<=4?`<div class="arm" id="V${i}" style="width:${90 - i*12}px"></div>`:""}
        ${i===6?`<div class="gripper">
          <div class="finger left" id="L6"></div>
          <div class="finger right" id="R6"></div>
        </div>`:""}
      </div>
      <div class="state" id="S${i}">IDLE</div>
      <div class="keys">${keys[i].map(k=>`<span class="key">${k}</span>`).join("")}</div>
    </div>`;
}

const M=i=>document.getElementById("M"+i);
const V=i=>document.getElementById("V"+i);
const S=i=>document.getElementById("S"+i);

function updateUI(){
  for(let i=1;i<=6;i++){
    const s = motors[i];
    M(i).classList.toggle("active", s !== "STOP");
    
    if(s === "STOP"){
      if(V(i)) V(i).style.transform = "rotate(0)";
      if(i === 6){
        L6.style.transform = "translateX(0)";
        R6.style.transform = "translateX(0)";
      }
    }else{
      animate(i, s);
    }
    
    S(i).textContent = s === "STOP" ? "IDLE" : s;
  }
}

function animate(i, s){
  if(i === 1 || i === 5){
    V(i).style.transform =
      `rotate(${s.includes("CCW") ? -140 : 140}deg)`;
  }
  
  if(i >= 2 && i <= 4){
    V(i).style.transform =
      s.includes("LIFTING") ? "rotate(-25deg)" : "rotate(25deg)";
  }
  
  if(i === 6){
    if(s.includes("OPENING")){
      L6.style.transform = "translateX(-8px)";
      R6.style.transform = "translateX(8px)";
    }
    if(s.includes("CLOSING")){
      L6.style.transform = "translateX(0)";
      R6.style.transform = "translateX(0)";
    }
  }
}

// Send motor control command to ESP32
function sendMotorCommand(motor, direction) {
  const xhr = new XMLHttpRequest();
  xhr.open('GET', `/control?motor=${motor}&dir=${direction}&source=WEB`, true);
  xhr.send();
  
  console.log(`Motor ${motor} ${direction}`);
}

// Send PWM value to ESP32
function sendPWM(motor, value) {
  const xhr = new XMLHttpRequest();
  xhr.open('GET', `/pwm?motor=${motor}&value=${value}`, true);
  xhr.send();
  
  console.log(`Motor ${motor} PWM: ${value}`);
}

// Emergency stop
function emergencyStop() {
  const xhr = new XMLHttpRequest();
  xhr.open('GET', '/stop', true);
  xhr.send();
  
  console.log('Emergency stop');
  for(let i=1;i<=6;i++) motors[i]="STOP";
  updateUI();
  updateStatus();
}

// Update system status
function updateStatus() {
  const xhr = new XMLHttpRequest();
  xhr.open('GET', '/status', true);
  xhr.onload = function() {
    if(xhr.status === 200) {
      const data = JSON.parse(xhr.responseText);
      document.getElementById('statusMode').textContent = data.controlMode;
      document.getElementById('statusMode').className = 'status-value ' + 
        (data.controlMode === 'IDLE' ? 'status-good' : 
         data.controlMode === 'WEB' ? 'status-warning' : 'status-danger');
      
      document.getElementById('statusEmergency').textContent = 
        data.emergencyStop ? 'ACTIVE' : 'INACTIVE';
      document.getElementById('statusEmergency').className = 'status-value ' + 
        (data.emergencyStop ? 'status-danger' : 'status-good');
      
      const activeMotors = data.activeMotors;
      document.getElementById('statusMotors').textContent =
        (Array.isArray(activeMotors) ? activeMotors.join(', ') :
         String(activeMotors || '').split(',').filter(Boolean).join(', ')) || 'None';
      
      document.getElementById('statusWiFi').textContent = 
        data.wifiStrength + ' dBm';
      document.getElementById('statusWiFi').className = 'status-value ' + 
        (data.wifiStrength > -60 ? 'status-good' : 
         data.wifiStrength > -70 ? 'status-warning' : 'status-danger');
    }
  };
  xhr.send();
}

// Keyboard control mapping
const keyMap = {
  'ArrowLeft':  {motor:1, dir:'CCW'},
  'ArrowRight': {motor:1, dir:'CW'},
  'KeyW':       {motor:2, dir:'UP'},
  'KeyS':       {motor:2, dir:'DOWN'},
  'KeyE':       {motor:3, dir:'UP'},
  'KeyD':       {motor:3, dir:'DOWN'},
  'KeyR':       {motor:4, dir:'UP'},
  'KeyF':       {motor:4, dir:'DOWN'},
  'KeyT':       {motor:5, dir:'CW'},
  'KeyG':       {motor:5, dir:'CCW'},
  'KeyV':       {motor:6, dir:'OPEN'},
  'KeyC':       {motor:6, dir:'CLOSE'}
};

const displayMap = {
  'CW': {1:'ROLLING CW',5:'ROLLING CW'},
  'CCW': {1:'ROLLING CCW',5:'ROLLING CCW'},
  'UP': {2:'LIFTING',3:'LIFTING',4:'LIFTING'},
  'DOWN': {2:'LOWERING',3:'LOWERING',4:'LOWERING'},
  'OPEN': {6:'OPENING'},
  'CLOSE': {6:'CLOSING'}
};

document.addEventListener("keydown", e=>{
  if(e.repeat) return;
  
  if(e.code === "Space"){
    emergencyStop();
    e.preventDefault();
    return;
  }
  
  if(keyMap[e.code]){
    const {motor, dir} = keyMap[e.code];
    sendMotorCommand(motor, dir);
    motors[motor] = displayMap[dir][motor] || dir;
    updateUI();
  }
});

document.addEventListener("keyup", e=>{
  if(keyMap[e.code]){
    const {motor} = keyMap[e.code];
    sendMotorCommand(motor, 'STOP');
    motors[motor] = "STOP";
    updateUI();
  }
});

// PWM slider events
for(let i=1;i<=6;i++){
  const slider = document.getElementById(`pwm${i}`);
  const valueSpan = slider.parentElement.parentElement.querySelector('.rpm-value');
  
  slider.addEventListener('input', function() {
    const val = this.value;
    pwmValues[i] = val;
    valueSpan.textContent = val;
    
    // Update slider visual
    const percent = (val / 255) * 100;
    const activeColor = getComputedStyle(document.querySelector(`.${config[i].cls}`)).getPropertyValue('--active');
    this.style.background = `
      linear-gradient(to right,
        ${activeColor} 0%,
        ${activeColor} ${percent}%,
        #e5e7eb ${percent}%,
        #e5e7eb 100%
      )
    `;
    
    // Send PWM to ESP32
    sendPWM(i, val);
  });
  
  // Initialize slider visual
  slider.dispatchEvent(new Event('input'));
}

// Prevent arrow keys from moving sliders
document.querySelectorAll('input[type="range"]').forEach(slider=>{
  slider.addEventListener('keydown', e=>{
    if(['ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(e.key)){
      e.preventDefault();
    }
  });
});

// Emergency button click
document.getElementById('emergencyBtn').addEventListener('click', emergencyStop);

// Refresh status button
document.getElementById('refreshStatus').addEventListener('click', updateStatus);

// Auto-update status every 3 seconds
setInterval(updateStatus, 3000);

// Initial updates
updateUI();
updateStatus();
</script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleControl() {
  if(server.hasArg("motor") && server.hasArg("dir")) {
    int motor = server.arg("motor").toInt();
    String dir = server.arg("dir");
    String source = server.hasArg("source") ? server.arg("source") : "UNKNOWN";
    
    int direction = 0;
    if(dir == "CW" || dir == "UP" || dir == "OPEN") direction = 1;
    else if(dir == "CCW" || dir == "DOWN" || dir == "CLOSE") direction = -1;
    else if(dir == "STOP") direction = 0;
    
    controlMotor(motor, direction, source);
    server.send(200, "text/plain", "OK");
  }
}

void handlePWM() {
  if(server.hasArg("motor") && server.hasArg("value")) {
    int motor = server.arg("motor").toInt();
    int value = server.arg("value").toInt();
    
    setMotorPWM(motor, value);
    server.send(200, "text/plain", "OK");
  }
}

void handleStop() {
  stopAllMotors();
  server.send(200, "text/plain", "All motors stopped");
}

void handleStatus() {
  StaticJsonDocument<512> doc;
  
  // Get active motors
  String activeMotors = "";
  int activeCount = 0;
  for(int i = 0; i < 6; i++) {
    if(motorsMoving[i]) {
      if(activeCount > 0) activeMotors += ",";
      activeMotors += String(i+1);
      activeCount++;
    }
  }
  
  doc["controlMode"] = controlMode;
  doc["emergencyStop"] = emergencyStopActive;
  doc["activeMotors"] = activeMotors;
  doc["wifiStrength"] = WiFi.RSSI();
  doc["uptime"] = millis() / 1000;
  doc["ipAddress"] = WiFi.localIP().toString();
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(2000);
  
  Serial.println("\n===== SCORBOT-ER 2U Control System =====");
  
  // Initialize pins and motors
  setupPins();
  
  // ===== WIFI =====
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(1000);
  
  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  
  Serial.println("\n✅ WIFI CONNECTED");
  Serial.print("📡 IP ADDRESS: ");
  Serial.println(WiFi.localIP());
  Serial.print("📶 WiFi Strength: ");
  Serial.print(WiFi.RSSI());
  Serial.println(" dBm");
  
  // ===== ROUTES =====
  server.on("/", handleRoot);
  server.on("/control", handleControl);
  server.on("/pwm", handlePWM);
  server.on("/stop", handleStop);
  server.on("/status", handleStatus);
  
  server.begin();
  Serial.println("🌐 WEB SERVER STARTED");
  Serial.println("\n=== CONTROL METHODS ===");
  Serial.println("1. Web Dashboard: http://" + WiFi.localIP().toString());
  Serial.println("2. Python Script: Keyboard + Hand Gesture");
  Serial.println("3. Emergency Stop: Spacebar or /stop endpoint");
  Serial.println("=====================================\n");
}

// ================= LOOP =================
void loop() {
  server.handleClient();
  
  // Auto-reset control mode to IDLE if no activity for 5 seconds
  if(millis() - lastControlTime > 5000 && controlMode != "IDLE") {
    controlMode = "IDLE";
    Serial.println("Control mode reset to IDLE (timeout)");
  }
}
