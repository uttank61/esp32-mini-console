# ESP32-C6 Mini Console & Smart Clock
> [!WARNING]
> **PROTOTYPE PROJECT — NOT A FINAL OR PRODUCTION-READY PRODUCT**
>
> This project is currently an experimental prototype under active development. Hardware connections, firmware, wireless communication, and individual features may be incomplete, unstable, or untested.
>
> - Features described in this README may be planned rather than fully implemented.
> - Bugs, unexpected behavior, and connection issues may occur.
> - Hardware wiring and pin configurations may change during development.
> - ESP-NOW communication and device pairing are still subject to testing.
> - Do not assume the firmware is reliable enough for critical applications.
>
> **Use at your own discretion. Expect changes, bugs, and incomplete functionality.**
A dual-device embedded systems project built around the **ESP32-C6 Zero**, combining wireless communication, sensor-based interaction, OLED graphics, time synchronization, and a multi-function firmware system.

The project explores how two compact microcontrollers can communicate and coordinate in real time using ESP-NOW, while independently handling displays, physical inputs, sensors, and system utilities.

> **Status:** Under development. Some features are planned and may not yet be fully implemented or verified.

## ⚡ Core Technologies

- **Microcontroller:** ESP32-C6 Zero
- **Wireless protocol:** ESP-NOW
- **Network connectivity:** Wi-Fi
- **Display interface:** SPI
- **Display controller:** SSD1306
- **Sensor input:** Hall-effect magnetic sensor
- **Input system:** GPIO with internal pull-up resistors
- **Time synchronization:** NTP
- **Development environment:** Arduino IDE
- **Programming language:** C++

---

## 🧠 System Architecture

The project consists of two independent ESP32-C6 devices running the same firmware.

Each device manages its own:
- OLED display
- Physical button inputs
- Hall-effect sensor
- Interface and application state
- Wireless communication
- Clock and timer functions

The devices communicate directly through ESP-NOW, allowing information to be exchanged without depending on a wireless router for device-to-device communication.

### System Overview

```text
             ESP32-C6 DEVICE A
        ┌─────────────────────────┐
        │       Main Firmware     │
        │                         │
        │  Display Manager        │
        │  Button Handler         │
        │  Sensor Handler         │
        │  Application Manager    │
        │  Wireless Communication │
        └────────────┬────────────┘
                     │
                  ESP-NOW
                     │
        ┌────────────┴────────────┐
        │       Main Firmware     │
        │                         │
        │  Display Manager        │
        │  Button Handler         │
        │  Sensor Handler         │
        │  Application Manager    │
        │  Wireless Communication │
        └─────────────────────────┘
             ESP32-C6 DEVICE B
```

## 📡 Wireless Communication — ESP-NOW

ESP-NOW is the main communication technology used between the two devices.

Unlike conventional client-server communication over a Wi-Fi router, ESP-NOW supports direct communication between compatible ESP devices.

### Communication Features

- Device discovery and pairing.
- Exchange of device information.
- Transmission of player input and position data.
- Exchange of game events.
- Synchronization of multiplayer state.
- Health and match-result updates.

### Network Design

The firmware is designed around structured data packets containing information such as:

- Packet type
- Device identity
- Player state
- Position information
- Health information
- Game status

A packet-based approach makes it easier to extend communication without redesigning the entire application.

**Reliability considerations:** ESP-NOW delivery is not guaranteed. Important events such as pairing, hits, and match results should use acknowledgements, sequence numbers, and retransmission handling.

---

## 🧲 Hall-Effect Sensor Integration

Each device includes a Hall-effect sensor for magnetic detection.

The sensor detects a nearby magnetic field and provides a digital or analog signal, depending on the sensor module.

### Intended Applications

- Detecting when another console is brought nearby.
- Triggering the wireless pairing process.
- Providing physical interaction without an additional button.
- Supporting future proximity-based features.

The Hall-effect sensor acts as a physical trigger. It does not transmit data between devices; wireless communication is handled by ESP-NOW.

---

## 🖥️ OLED Display System

The project uses a 0.96-inch SSD1306 OLED display connected through SPI.

### Display Capabilities

- Text rendering.
- Menu navigation.
- Pixel-based graphics.
- Clock and date display.
- Timer interfaces.
- Game graphics.
- Wireless connection status.
- System notifications.

### Display Communication

The display uses the SPI interface with dedicated GPIO pins for:

- Serial clock (SCLK)
- Master-out data (MOSI)
- Chip select (CS)
- Data/command (DC)
- Reset (RES)

The Adafruit GFX and SSD1306 libraries provide the graphics and display-control functionality.

---

## 🔘 GPIO Input System

Three physical buttons provide user input.

The buttons use the ESP32's internal pull-up resistors, reducing the need for external resistors in the basic circuit.

| GPIO | Function |
|---|---|
| GPIO 15 | Left |
| GPIO 22 | OK |
| GPIO 19 | Right |

The input system is used for menu navigation, application control, and game interaction.

Future firmware improvements can include software debouncing, long-press detection, and configurable button mappings.

**Boot note:** GPIO 15 is a strapping pin, so avoid holding its button while resetting or powering on the board.

---

## 🌐 Wi-Fi and NTP Time Synchronization

The ESP32-C6 can connect to a Wi-Fi network to synchronize its internal time using Network Time Protocol.

### Clock Features

- Wi-Fi network connection.
- NTP time synchronization.
- Current time display.
- Date display.
- Automatic time updates.
- Screen-based alarm notifications.

NTP allows the clock to obtain accurate time from an internet-accessible time server rather than relying only on a manually configured clock.

The clock should also handle temporary Wi-Fi disconnections gracefully by continuing to use its previously synchronized system time.

---

## ⏱️ Embedded Utility Applications

Alongside the wireless system, the firmware is designed to support several independent applications.

### Pomodoro Timer
- Configurable focus duration.
- Configurable break duration.
- Start, pause, and resume controls.
- Countdown display.
- On-screen session notifications.

### Stopwatch
- Elapsed-time tracking.
- Start and pause operations.
- Resume functionality.
- Reset functionality.

### Screen-Based Alarm
- Configurable alarm time.
- On-screen notifications.
- Customizable alarm settings.
- No external buzzer required.

---

## 🕹️ Application and Firmware Architecture

The firmware combines multiple applications inside one embedded program.

The intended architecture separates different responsibilities:

| Module | Responsibility |
|---|---|
| Display Manager | OLED rendering and screen updates |
| Input Manager | Button reading and input processing |
| Sensor Manager | Hall-effect sensor detection |
| Network Manager | ESP-NOW initialization and communication |
| Wi-Fi Manager | Wi-Fi connection and network state |
| Clock Manager | NTP synchronization and timekeeping |
| Timer Manager | Stopwatch, Pomodoro, and alarms |
| Game Manager | Game selection and game logic |
| Menu Manager | Main menu and navigation |

This modular approach makes the firmware easier to maintain and expand.

### Planned Design Improvements

- Non-blocking application loops.
- Event-driven input handling.
- Structured network packets.
- Wireless communication error handling.
- Display refresh optimization.
- Persistent configuration storage.
- Improved device reconnection handling.

---

## 🔌 Hardware Configuration

### Components

| Component | Quantity |
|---|---:|
| ESP32-C6 Zero | 2 |
| SPI SSD1306 OLED | 2 |
| Push buttons | 6 |
| Hall-effect sensors | 2 |
| Magnets | 2 |
| USB data cables | 2 |

### Pin Mapping

Both devices use the same pin configuration.

| Component | GPIO |
|---|---:|
| OLED SCLK (D0) | 0 |
| OLED MOSI (D1) | 1 |
| OLED RESET (RES) | 2 |
| OLED DC | 3 |
| OLED CS | 4 |
| Left Button | 15 |
| OK Button | 22 |
| Right Button | 19 |
| Hall Sensor | 20 |

OLED power:
- VCC → 3.3V
- GND → GND

Button connections:
- One side → GPIO.
- Other side → GND.

Check the Hall sensor module's pinout and 3.3V compatibility before connecting it.

---

## 💻 Development Environment

### Required Software

- Arduino IDE
- Espressif ESP32 board package
- Adafruit SSD1306 Library
- Adafruit GFX Library

### ESP32 Libraries

```cpp
#include <WiFi.h>
#include <SPI.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <time.h>
```

### Display Libraries

```cpp
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
```

---

## 🚀 Installation and Setup

1. Install Arduino IDE.
2. Install ESP32 board support through Boards Manager.
3. Install the required Adafruit libraries.
4. Clone this repository.
5. Open the Arduino `.ino` file.
6. Select the appropriate ESP32-C6 board.
7. Select the correct serial port.
8. Compile and upload the firmware.
9. Repeat for the second device.
10. Test the display, buttons, sensor, and wireless communication.

Both devices are designed to use the same firmware.

---

## 📂 Repository Structure

```text
ESP32-C6-Mini-Console/
│
├── ESP32_C6_Mini_Console.ino
├── README.md
├── LICENSE
└── .gitignore
```

---

## 🔮 Future Development

Potential technical improvements include:

- Persistent settings using NVS.
- More robust ESP-NOW pairing.
- Packet acknowledgement and retransmission.
- Wireless connection monitoring.
- Better clock synchronization.
- Configurable display themes.
- Low-power operation.
- Modular source files.
- Firmware version exchange between devices.
- Improved input debouncing.
- OTA firmware update support.

---

## 🎯 Project Goals

This project is intended to explore:

- Embedded C++ development.
- ESP32-C6 microcontroller programming.
- Wireless peer-to-peer communication.
- Sensor integration.
- SPI display communication.
- Real-time application design.
- Network packet structures.
- Hardware and software integration.

## 📜 License

MIT License.

---

**Built with ESP32-C6 · ESP-NOW · Arduino · C++**

*Exploring wireless embedded systems through a compact dual-device platform.*
