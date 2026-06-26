/*
 * PS2 Controller -> BLE HID Gamepad / Mouse
 * ESP32-S3 Zero / Waveshare ESP32-S3-Zero
 *
 * Wiring:
 * PS2_CLK -> GPIO 10
 * PS2_DAT -> GPIO 11  (INPUT_PULLUP)
 * PS2_CMD -> GPIO 12
 * PS2_ATT -> GPIO 13
 */

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>

// ── Pins ──────────────────────────────────────────────────────
#define STATUS_LED 48
#define PS2_CLK    10
#define PS2_DAT    11
#define PS2_CMD    12
#define PS2_ATT    13

// ── Stick calibration ─────────────────────────────────────────
#define LX_CENTER 123
#define LY_CENTER 134
#define RX_CENTER 123
#define RY_CENTER 123
#define DEADZONE  8

bool mouseMode = false;

// ── HID Report Descriptors ────────────────────────────────────
const uint8_t hidReportDescriptor[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x05,        // Usage (Gamepad)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID (1)

  // 4 axes: LX, LY, RX, RY
  0x09, 0x01,        //   Usage (Pointer)
  0xA1, 0x00,        //   Collection (Physical)
  0x09, 0x30,        //     Usage (X)
  0x09, 0x31,        //     Usage (Y)
  0x09, 0x32,        //     Usage (Z)
  0x09, 0x35,        //     Usage (Rz)
  0x15, 0x81,        //     Logical Min (-127)
  0x25, 0x7F,        //     Logical Max ( 127)
  0x75, 0x08,        //     Report Size (8)
  0x95, 0x04,        //     Report Count (4)
  0x81, 0x02,        //     Input (Data, Var, Abs)
  0xC0,              //   End Collection

  // Hat switch
  0x05, 0x01,        //   Usage Page (Generic Desktop)
  0x09, 0x39,        //   Usage (Hat switch)
  0x15, 0x00,        //   Logical Min (0)
  0x25, 0x07,        //   Logical Max (7)
  0x35, 0x00,        //   Physical Min (0)
  0x46, 0x3B, 0x01,  //   Physical Max (315 degrees)
  0x65, 0x14,        //   Unit (Eng Rot: Angular Pos)
  0x75, 0x04,        //   Report Size (4)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x42,        //   Input (Data, Var, Abs, Null)
  0x65, 0x00,        //   Unit (None)

  // 12 buttons
  0x05, 0x09,        //   Usage Page (Button)
  0x19, 0x01,        //   Usage Min (Button 1)
  0x29, 0x0C,        //   Usage Max (Button 12)
  0x15, 0x00,        //   Logical Min (0)
  0x25, 0x01,        //   Logical Max (1)
  0x75, 0x01,        //   Report Size (1)
  0x95, 0x0C,        //   Report Count (12)
  0x81, 0x02,        //   Input (Data, Var, Abs)

  // 4-bit padding
  0x75, 0x04,        //   Report Size (4)
  0x95, 0x01,        //   Report Count (1)
  0x81, 0x03,        //   Input (Const, Var, Abs)

  0xC0               // End Collection
};

const uint8_t mouseReportDescriptor[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x02,        // Usage (Mouse)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID (1)
  0x09, 0x01,        //   Usage (Pointer)
  0xA1, 0x00,        //   Collection (Physical)

  // 3 Mouse Buttons
  0x05, 0x09,        //     Usage Page (Button)
  0x19, 0x01,        //     Usage Min (Button 1)
  0x29, 0x03,        //     Usage Max (Button 3)
  0x15, 0x00,        //     Logical Min (0)
  0x25, 0x01,        //     Logical Max (1)
  0x95, 0x03,        //     Report Count (3)
  0x75, 0x01,        //     Report Size (1)
  0x81, 0x02,        //     Input (Data, Var, Abs)

  // 5-bit padding for buttons
  0x95, 0x01,        //     Report Count (1)
  0x75, 0x05,        //     Report Size (5)
  0x81, 0x03,        //     Input (Const, Var, Abs)

  // X, Y, and Scroll Wheel Axes
  0x05, 0x01,        //     Usage Page (Generic Desktop)
  0x09, 0x30,        //     Usage (X)
  0x09, 0x31,        //     Usage (Y)
  0x09, 0x38,        //     Usage (Wheel)
  0x15, 0x81,        //     Logical Min (-127)
  0x25, 0x7F,        //     Logical Max (127)
  0x75, 0x08,        //     Report Size (8)
  0x95, 0x03,        //     Report Count (3)
  0x81, 0x06,        //     Input (Data, Var, Rel)

  0xC0,              //   End Collection
  0xC0               // End Collection
};

// ── Structs ───────────────────────────────────────────────────
struct PS2State {
  byte b1, b2;
  byte lx, ly, rx, ry;
  bool valid;
};

// ── BLE Globals ───────────────────────────────────────────────
BLEHIDDevice      *hid;
BLECharacteristic *inputGamepad;
BLEServer         *server;
bool               deviceConnected = false;

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *) override {
    deviceConnected = true;
    Serial.println("[BLE] Connected");
  }
  void onDisconnect(BLEServer *) override {
    deviceConnected = false;
    Serial.println("[BLE] Disconnected, restarting adv");
    BLEDevice::startAdvertising();
  }
};

class SecurityCallbacks : public BLESecurityCallbacks {
  bool     onSecurityRequest() override { return true; }
  uint32_t onPassKeyRequest()  override { return 0; }
  void     onPassKeyNotify(uint32_t) override {}
  bool     onConfirmPIN(uint32_t) override { return true; }
  void     onAuthenticationComplete(ble_gap_conn_desc *) override {}
};

// ── PS2 SPI Bit-Bang ──────────────────────────────────────────
static byte shiftInOut(byte cmd) {
  byte rx = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(PS2_CMD, (cmd >> i) & 1 ? HIGH : LOW);
    digitalWrite(PS2_CLK, LOW);
    delayMicroseconds(18);
    if (digitalRead(PS2_DAT)) rx |= (1 << i);
    digitalWrite(PS2_CLK, HIGH);
    delayMicroseconds(18);
  }
  return rx;
}

static void ps2Handshake() {
  // Enter config mode
  digitalWrite(PS2_ATT, LOW); delayMicroseconds(20);
  shiftInOut(0x01); shiftInOut(0x43); shiftInOut(0x00);
  shiftInOut(0x01); shiftInOut(0x00);
  digitalWrite(PS2_ATT, HIGH); delay(10);

  // Enable analog mode (0x44), lock = 0x03
  digitalWrite(PS2_ATT, LOW); delayMicroseconds(20);
  shiftInOut(0x01); shiftInOut(0x44); shiftInOut(0x00);
  shiftInOut(0x01); shiftInOut(0x03);
  shiftInOut(0x00); shiftInOut(0x00); shiftInOut(0x00); shiftInOut(0x00);
  digitalWrite(PS2_ATT, HIGH); delay(10);

  // Exit config mode
  digitalWrite(PS2_ATT, LOW); delayMicroseconds(20);
  shiftInOut(0x01); shiftInOut(0x43); shiftInOut(0x00);
  shiftInOut(0x00); shiftInOut(0x5A);
  shiftInOut(0x5A); shiftInOut(0x5A); shiftInOut(0x5A); shiftInOut(0x5A);
  digitalWrite(PS2_ATT, HIGH);
}

static PS2State readPS2() {
  PS2State s{};
  digitalWrite(PS2_ATT, LOW);
  delayMicroseconds(20);
  shiftInOut(0x01);
  byte id = shiftInOut(0x42);
  shiftInOut(0x00);
  s.b1 = shiftInOut(0x00);
  s.b2 = shiftInOut(0x00);
  s.rx = shiftInOut(0x00);
  s.ry = shiftInOut(0x00);
  s.lx = shiftInOut(0x00);
  s.ly = shiftInOut(0x00);
  digitalWrite(PS2_ATT, HIGH);
  s.valid = (id == 0x73 || id == 0xF3);
  return s;
}

// ── Axis Scaling ──────────────────────────────────────────────
static int8_t processAxis(uint8_t raw, int16_t center, bool invert) {
  int16_t delta = (int16_t)raw - center;
  if (abs(delta) < DEADZONE) return 0;

  int16_t scaled;
  if (delta > 0) {
    int16_t halfRange = 255 - center - DEADZONE;
    scaled = (halfRange > 0) ? map(delta, DEADZONE, DEADZONE + halfRange, 0, 127) : 127;
  } else {
    int16_t halfRange = center - DEADZONE;
    scaled = (halfRange > 0) ? map(delta, -(DEADZONE + halfRange), -DEADZONE, -127, 0) : -127;
  }
  scaled = constrain(scaled, -127, 127);
  return (int8_t)(invert ? -scaled : scaled);
}

// ── Status LED Handler ────────────────────────────────────────
void statusLED() {
  static bool ledState = false;
  static uint32_t lastBlink = 0;

  // Solid ON when connected
  if (deviceConnected) {
    digitalWrite(STATUS_LED, HIGH);
    return;
  }

  // Set blink rate dynamic interval: Mouse Mode = 250ms, Gamepad Mode = 500ms
  uint32_t interval = mouseMode ? 250 : 500;

  if (millis() - lastBlink > interval) {
    lastBlink = millis();
    ledState = !ledState;
    digitalWrite(STATUS_LED, ledState ? HIGH : LOW);
  }
}

// ── Setup ─────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  pinMode(STATUS_LED, OUTPUT);
  pinMode(PS2_CLK, OUTPUT);
  pinMode(PS2_CMD, OUTPUT);
  pinMode(PS2_ATT, OUTPUT);
  pinMode(PS2_DAT, INPUT_PULLUP);

  digitalWrite(STATUS_LED, LOW);
  digitalWrite(PS2_CLK, HIGH);
  digitalWrite(PS2_CMD, HIGH);
  digitalWrite(PS2_ATT, HIGH);

  delay(300);
  ps2Handshake();
  delay(50);

  PS2State boot = readPS2();
  if (boot.valid) {
    byte b2 = ~boot.b2;
    if (b2 & 0x40) { // Cross button held down at boot
      mouseMode = true;
    }
  }

  if (mouseMode) {
    BLEDevice::init("Repulse Pad [Mouse Mode]");
  } else {
    BLEDevice::init("Repulse Pad");
  }

  BLESecurity *sec = new BLESecurity();
  sec->setCapability(ESP_IO_CAP_NONE);
  sec->setAuthenticationMode(true, false, true);
  BLEDevice::setSecurityCallbacks(new SecurityCallbacks());

  server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  hid = new BLEHIDDevice(server);
  hid->manufacturer()->setValue("Generic");
  hid->pnp(0x02, 0x05ac, 0x820a, 0x0110);
  hid->hidInfo(0x00, 0x01);

  if (mouseMode) {
    hid->reportMap((uint8_t*)mouseReportDescriptor, sizeof(mouseReportDescriptor));
  } else {
    hid->reportMap((uint8_t*)hidReportDescriptor, sizeof(hidReportDescriptor));
  }

  inputGamepad = hid->inputReport(1); 
  hid->setBatteryLevel(100);
  hid->startServices();

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->setAppearance(mouseMode ? 0x03C2 : 0x03C4); // Mouse vs Gamepad appearance
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("Initialization complete.");
}

// ── Loop ──────────────────────────────────────────────────────
void loop() {
  static uint32_t lastReport   = 0;
  static uint16_t handshakeCnt = 0;
  static uint32_t lastPrint    = 0;

  if (millis() - lastReport < 20) return;
  lastReport = millis();

  PS2State ps = readPS2();

  if (++handshakeCnt > 500) {
    handshakeCnt = 0;
    ps2Handshake();
    return;
  }

  statusLED();

  if (!deviceConnected) return;
  if (!ps.valid) return;

  byte b1 = ~ps.b1;
  byte b2 = ~ps.b2;

  bool up    = b1 & 0x10;  
  bool right = b1 & 0x20;
  bool down  = b1 & 0x40;  
  bool left  = b1 & 0x80;

  // ── Mouse Logic Execution Block ─────────────────────────────
  if (mouseMode) {
    uint8_t mouseButtons = 0;

    if (b2 & 0x20) mouseButtons |= 1; // Circle -> Left Click
    if (b2 & 0x40) mouseButtons |= 2; // Cross -> Right Click

    int8_t mx = processAxis(ps.lx, LX_CENTER, false) / 15;
    int8_t my = processAxis(ps.ly, LY_CENTER, false) / 15;
    int8_t wheel = 0;

    if (up)   wheel = 1;
    if (down) wheel = -1;

    uint8_t mouseReport[4];
    mouseReport[0] = mouseButtons;
    mouseReport[1] = mx;
    mouseReport[2] = my;
    mouseReport[3] = wheel;

    inputGamepad->setValue(mouseReport, sizeof(mouseReport));
    inputGamepad->notify();
  } 
  // ── Gamepad Logic Execution Block ───────────────────────────
  else {
    uint8_t hat = 8;
    if      (up    && right) hat = 1;
    else if (right && down ) hat = 3;
    else if (down  && left ) hat = 5;
    else if (left  && up   ) hat = 7;
    else if (up)             hat = 0;
    else if (right)          hat = 2;
    else if (down)           hat = 4;
    else if (left)           hat = 6;

    uint16_t buttons = 0;
    if (b2 & 0x40) buttons |= (1 <<  0);  // Cross     → BTN_SOUTH
    if (b2 & 0x20) buttons |= (1 <<  1);  // Circle    → BTN_EAST
    if (b2 & 0x10) buttons |= (1 <<  3);  // Triangle  → BTN_NORTH
    if (b2 & 0x80) buttons |= (1 <<  4);  // Box/Sq    → BTN_WEST
    if (b2 & 0x01) buttons |= (1 <<  6);  // L1        → BTN_TL
    if (b2 & 0x02) buttons |= (1 <<  7);  // R1        → BTN_TR
    if (b2 & 0x04) buttons |= (1 <<  8);  // L2        → BTN_TL2
    if (b2 & 0x08) buttons |= (1 <<  9);  // R2        → BTN_TR2
    if (b1 & 0x01) buttons |= (1 << 10);  // Select    → BTN_SELECT
    if (b1 & 0x08) buttons |= (1 << 11);  // Start     → BTN_START

    int8_t lx = processAxis(ps.lx, LX_CENTER, false);
    int8_t ly = processAxis(ps.ly, LY_CENTER, false);
    int8_t rx = processAxis(ps.rx, RX_CENTER, false);
    int8_t ry = processAxis(ps.ry, RY_CENTER, false);

    uint8_t payload[7];
    payload[0] = (uint8_t)lx;
    payload[1] = (uint8_t)ly;
    payload[2] = (uint8_t)rx;
    payload[3] = (uint8_t)ry;
    payload[4] = (hat & 0x0F) | ((buttons & 0x0F) << 4);
    payload[5] = (buttons >> 4) & 0xFF;
    payload[6] = 0x00;

    inputGamepad->setValue(payload, sizeof(payload));
    inputGamepad->notify();

    // Debug print
    if (millis() - lastPrint >= 500) {
      lastPrint = millis();
      Serial.printf("LX=%4d LY=%4d RX=%4d RY=%4d | hat=%d | btn=%03X\n", lx, ly, rx, ry, hat, buttons);
    }
  }
}
