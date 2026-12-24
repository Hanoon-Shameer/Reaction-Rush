# 🎮 Reaction Rush!

<p align="center">
  <b>A fast-paced reaction game for Arduino Uno R3</b> — with 3 LEDs, 3 matching buttons, an optional 16×2 I2C LCD, EEPROM high score, and difficulty ramping.
</p>

<p align="center">
  <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-/stargazers">
    <img src="https://img.shields.io/github/stars/Hanoon-Shameer/Reaction-Rush-?style=social" alt="GitHub stars" />
  </a>
  <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-/forks">
    <img src="https://img.shields.io/github/forks/Hanoon-Shameer/Reaction-Rush-?style=social" alt="GitHub forks" />
  </a>
  <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-/watchers">
    <img src="https://img.shields.io/github/watchers/Hanoon-Shameer/Reaction-Rush-?style=social" alt="GitHub watchers" />
  </a>
</p>

<p align="center">
  <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-/issues">
    <img src="https://img.shields.io/github/issues/Hanoon-Shameer/Reaction-Rush-?color=brightgreen" alt="Open issues" />
  </a>
  <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-/network/members">
    <img src="https://img.shields.io/github/repo-size/Hanoon-Shameer/Reaction-Rush-" alt="Repository size" />
  </a>
  <a href="LICENSE">
    <img src="https://img.shields.io/github/license/Hanoon-Shameer/Reaction-Rush-" alt="License" />
  </a>
  <a href="https://www.arduino.cc/en/software">
    <img src="https://img.shields.io/badge/Arduino-Uno%20R3-blue?logo=arduino" alt="Arduino Uno R3" />
  </a>
</p>

---

## 🎯 Overview

**Reaction Rush!** is a standalone Arduino game that tests your reflexes. One of three LEDs (blue, red, or green) lights up at random — press its matching button as fast as you can before the reaction window closes. Wrong buttons, timeouts, and false starts cost lives. Every 5 hits levels up, shrinking the window and speeding up the game.

Built with zero external libraries beyond a single LCD driver, runs entirely on the Arduino Uno's ATmega328P, and saves your high score in EEPROM so it survives power cycles.

## ✨ Features

- 🔴 🔵 🟢 **Three LEDs** (red, blue, green) with matching buttons
- ⚡ **Non-blocking game loop** — responsive, millisecond-accurate timing
- 📈 **Difficulty ramping** — reaction window shrinks every level
- 💾 **EEPROM high score** — persists across resets and power cycles
- 📺 **Optional 16×2 I2C LCD** — shows title, target color, score/lives/level, hits, misses, and game over
- 🖥️ **Serial Monitor output** — 115200 baud game log
- 🛡️ **Debounced inputs** — no false triggers
- 📄 **MIT licensed** — free to use, modify, and distribute

## 🔌 Wiring

### LEDs & Buttons

| Component | Uno Pin | Wiring |
|-----------|---------|--------|
| Blue LED  | D9      | D9 → LED anode → 1K resistor → GND |
| Red LED   | D10     | D10 → LED anode → 1K resistor → GND |
| Green LED | D11     | D11 → LED anode → 1K resistor → GND |
| Blue button | D2   | D2 → button → GND |
| Red button  | D3   | D3 → button → GND |
| Green button| D4   | D4 → button → GND |

Buttons use the Uno's internal pull-ups — connect straight to GND, no external resistors needed.

### I2C LCD (optional)

| LCD Backpack | Uno Pin |
|--------------|---------|
| GND          | GND     |
| VCC          | 5V      |
| SDA          | A4      |
| SCL          | A5      |

The sketch auto-detects the backpack address (`0x3F`, `0x27`, etc.). If the LCD shows white blocks only, press the Uno reset button once after wiring.

### Quick Wiring Diagram

```
      Uno R3                          LCD Backpack
  +------------------+       +-------------------+
  |                  |       |   GND   --- GND   |
  |  D9   ---[1K]--+--[LED]--|   VCC   --- 5V    |
  |  D10  ---[1K]--+--[LED]--|   SDA   --- A4    |
  |  D11  ---[1K]--+--[LED]--|   SCL   --- A5    |
  |  D2   ----o---|   |              Arduino IDE |
  |  D3   ----o---|   |       Serial Monitor:   |
  |  D4   ----o---|   |       115200 baud       |
  |                  |       +-------------------+
  +------------------+

o = button to GND   (internal pull-up enabled)
```

## 🎮 How to Play

1. **Start** — press any button.
2. **Countdown** — LEDs chase blue → red → green.
3. **Round** — after a short delay, one LED lights up. Press its matching button fast.
4. **Score** — each hit earns points: base + speed bonus + streak bonus.
5. **Lives** — wrong button, timeout, or pressing too early costs one of 3 lives.
6. **Level up** — every 5 hits increases the level; the window shrinks.
7. **Game over** — at 0 lives. Press any button to restart.

### Scoring

Each hit = **100 base** + **up to 100 speed bonus** (faster = more) + **streak bonus** (+10 per consecutive hit, capped at 50).

A miss resets the streak to zero.

### LCD Screen Guide

| Line 1 | Line 2 | Meaning |
|--------|--------|---------|
| `REACTION RUSH` | `HS:0 Press!` | Ready screen — press any button |
| `GET READY...` | `3` / `2` / `1` | Countdown |
| `WAIT FOR IT...` | `S:0 L:3 Lv1` | Random delay — don't press yet |
| `PRESS: BLUE` | `S:0 L:3 Lv1` | Target color active — press now! |
| `HIT +184 218ms` | `S:184 L:3 Lv1` | Correct press |
| `MISS: WRONG` | `S:0 L:2 Lv1` | Wrong button |
| `MISS: TOO SLOW` | `S:0 L:2 Lv1` | Timeout |
| `MISS: TOO EARLY` | `S:0 L:2 Lv1` | False start |
| `GAME OVER` | `S:123  HI:456` | Game over — press any button |

`S` = score · `L` = lives · `Lv` = level · `HS` / `HI` = high score

## 🛠️ Build & Upload

### Prerequisites

1. Install [Arduino CLI](https://github.com/arduino/arduino-cli) (v1.6.1+)
2. Install the AVR core:

```powershell
arduino-cli core update-index
arduino-cli core install arduino:avr
```

3. Install the LCD library:

```powershell
arduino-cli lib install hd44780
```

### Compile

```powershell
arduino-cli compile --fqbn arduino:avr:uno ReactionGame
```

### Upload

```powershell
arduino-cli board list          # find your COM port
arduino-cli upload --fqbn arduino:avr:uno -p COM5 ReactionGame
```

Replace `COM5` with your actual port.

Or open `ReactionGame/ReactionGame.ino` directly in the Arduino IDE and click **Upload**.

## 📁 Project Structure

```
Reaction Rush!/
├── ReactionGame/
│   └── ReactionGame.ino   # Main game sketch
├── LICENSE                # MIT License
└── README.md              # This file
```

## 🧪 Hardware Test Checklist

- [ ] Each LED lights during its round
- [ ] Each button registers once per press
- [ ] Holding a button doesn't auto-trigger the next round
- [ ] Correct button before timeout scores points
- [ ] Wrong button costs a life and resets streak
- [ ] Timeout costs a life
- [ ] Pressing during the random delay is a false start
- [ ] Reaction window shortens as level increases
- [ ] Three misses trigger game over
- [ ] High score survives power cycle
- [ ] LCD shows all screen states correctly
- [ ] Serial Monitor output matches LCD display

## 🐛 Troubleshooting

| Symptom | Fix |
|---------|-----|
| LCD shows white blocks only | Press Uno reset once; adjust contrast pot |
| `LCD init failed` in Serial | Check SDA→A4, SCL→A5 wiring; confirm VCC/GND |
| Game doesn't start | Verify buttons connect pin→GND; LEDs on D9/D10/D11 |
| Wrong color lights up | Swap LED/button wires to match D9/D2, D10/D3, D11/D4 |
| Serial Monitor blank | Set baud to 115200; press Uno reset |

## 📜 License

This project is licensed under the [MIT License](LICENSE) — see the `LICENSE` file for details.

## 🤝 Contributing

Contributions are welcome! Feel free to open issues or submit pull requests.

1. Fork the repo
2. Create your feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

---

<p align="center">
  Built with ❤️ and Arduino Uno R3 · <a href="https://github.com/Hanoon-Shameer/Reaction-Rush-">View on GitHub</a>
</p>