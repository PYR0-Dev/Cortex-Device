# 🧠 Cortex Device
**Cortex Device** is an **Arduino sketch** for a multi-purpose handheld device w/ a 16x2 LCD menu, joystick, distance sensor, and a built in 3D shooter game.  
It tries to use as little RAM as possible by only keeping the app u open in memory and putting static stuff in Flash (`PROGMEM`).

---

## ⚡ Features

- **LCD menu** w/ blinking text and joystick hold to scroll.
- **Dynamic RAM management**: only the active app (`Menu`, `Distance`, or `Game`) stays in RAM. When u exit an app it gets freed before loading the menu back.
- **Flash storage**: menu names, strings, and sprites live in `PROGMEM` / `F()` / `PSTR()` so they dont eat static SRAM.
- **Distance Meter**: takes 5 readings from the ultrasonic sensor, picks the middle one, and shows the distance in cm.
- **3D Shooter Game**: 12x2 raycasted view on a normal 16x2 LCD using custom characters (walls, enemies, and a centered triangle weapon w/ recoil and flash).
- **10 rounds** w/ bigger maps, stronger enemies, BFS pathfinding, enemy separate collision, wall sliding, and fisheye fix.
- **Clean HUD**: top right shows health (`H100`), bottom right shows the countdown / kills (`K  0`), and the round number only shows up when u beat a round.
- **Short press** does the app action, **hold for 1 sec** takes u back to the menu from anywhere.

---

## 🔌 Hardware & Pinout

| Component | Pin | Arduino Pin |
| :--- | :--- | :--- |
| **16x2 LCD** | `RS` | `7` |
| **16x2 LCD** | `E` | `8` |
| **16x2 LCD** | `D4` - `D7` | `9`, `10`, `11`, `12` |
| **Ultrasonic Sensor** | `TRIG` | `2` |
| **Ultrasonic Sensor** | `ECHO` | `3` |
| **Push Button** | `SIGNAL` | `4` (`INPUT_PULLUP`) |
| **Joystick** | `VRx` | `A0` |
| **Joystick** | `VRy` | `A1` |

---

## 📱 Menu Modes

- **Distance**: live ultrasonic distance meter (`cm`).
- **Wi-Fi scan**: *coming soon*
- **Temperature**: *coming soon*
- **Sounds**: *coming soon*
- **Light meter**: *coming soon*
- **Servo**: *coming soon*
- **Game**: 10 round 3D shooter.

---

## 🚀 Usage

1. Make sure u got the **Arduino IDE** installed.
2. Wire everything up using the pinout table above.
3. Open `Cortex_Device/Cortex_Device.ino` in Arduino IDE.
4. Pick ur board and COM port, then hit **Upload**.
5. Controls:
   - **Move joystick**: scroll through the menu, or walk and turn in the game.
   - **Short press**: open a menu item, shoot, or go to the next round / restart.
   - **Hold button (1s)**: leave any app and go back to the menu.
