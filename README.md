# BLE Retrofit for PS2 Compatible Controllers

Convert a **wired PS2/PSX compatible gamepad** into a modern **Bluetooth Low Energy (BLE) HID Gamepad** using an **ESP32-S3**.

The ESP32 communicates with the controller using the **PlayStation (PSX) Serial Protocol** and exposes it as either a **BLE HID Gamepad** or a **BLE HID Mouse**, enabling legacy controllers to work wirelessly with modern devices.

---

## Gallery

<p align="center">
  <img src="pics/1.jpeg" alt="Battery and Switch" width="32%">
  <img src="pics/2.jpeg" alt="ESP32 S3" width="32%">
  <img src="pics/3.jpeg" alt="Completed Build" width="32%">
</p>

---

## Features

- 🎮 BLE HID Gamepad
- 🖱️ BLE HID Mouse Mode
- 📡 Bluetooth Low Energy (BLE)
- ⚡ Low latency input
- 🔌 Simple wiring
- 🖥️ Plug-and-play with Windows, Linux, Android, macOS, and other BLE HID compatible devices

---

## Modes

### 🎮 Gamepad Mode (Default)

On normal power-up, the controller is detected as a standard BLE HID Gamepad.

Supported inputs:

- D-Pad
- Face Buttons
- Shoulder Buttons
- Start / Select
- Left Analog Stick
- Right Analog Stick

---

### 🖱️ Mouse Mode

Mouse mode is intended for navigating a PC or tablet without needing a separate mouse.

**Boot into Mouse Mode**

Hold the **✕ (Cross)** button while powering on the controller.

#### Controls

| PS2 Control | Mouse Action |
| ------------ | ---------------- |
| Left Analog Stick | Cursor Movement |
| South Button | Right Click |
| East Button | Left Click |
| D-Pad (Hat Switch) | Vertical Scrolling |

> Mouse mode is selected only during boot. Restart the device normally to return to Gamepad Mode.

---

## Status LED

The onboard LED indicates the current operating state.

| LED Status | Meaning |
|------------|---------|
| Slow Blink | Gamepad Mode (Advertising / Pairing) |
| Fast Blink | Mouse Mode (Advertising / Pairing) |
| Steady ON | BLE Connected |

---

## How it Works

```text
PS2 Compatible Controller
          │
          │ PSX Serial Protocol (SPI-like)
          ▼
+------------------------+
|       ESP32-S3         |
|------------------------|
| PSX Driver             |
| Input Processing       |
| BLE HID Gamepad/Mouse  |
+------------------------+
          │
          │ Bluetooth LE
          ▼
PC • Android • Tablet • Laptop
```

---

## Wiring

| PS2 Controller | ESP32-S3 GPIO |
|---------------|---------------|
| CLK | GPIO 10 |
| DAT | GPIO 11 *(INPUT_PULLUP)* |
| CMD | GPIO 12 |
| ATT | GPIO 13 |

---

## Future Improvements

- Battery monitoring
- Deep Sleep mode
- Turbo / Macro support
- Rumble support
- OTA firmware updates
