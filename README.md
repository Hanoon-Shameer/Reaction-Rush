# Reaction Rush — Arduino Uno R3 + 16×2 I2C LCD

A fast reaction game with three LEDs (blue, red, green), three matching buttons,
and a 16×2 character LCD on an I2C backpack.

An LED lights up at random; press its button before the window closes. Wrong
buttons, slow reactions, and false starts cost lives. The LCD shows what to do,
your score, lives, level, and round results. The high score is saved in EEPROM.

## Parts

- Arduino Uno R3
- 3 × LEDs (blue, red, green)
- 3 × 1K resistors, one per LED
- 3 × tactile buttons (or momentary switches)
- 16×2 LCD with I2C backpack (PCF8574 or MCP23008, usually address `0x3F` or `0x27`)
- Breadboard and jumper wires

## Wiring

### LEDs and buttons

| Component | Arduino Uno pin | Connection |
|---|---|---|
| Blue LED | D9 | D9 → LED anode (+, longer leg); LED cathode (−) → 1K resistor → GND |
| Red LED | D10 | D10 → LED anode; LED cathode → 1K resistor → GND |
| Green LED | D11 | D11 → LED anode; LED cathode → 1K resistor → GND |
| Blue button | D2 | D2 → button → GND |
| Red button | D3 | D3 → button → GND |
| Green button | D4 | D4 → button → GND |

Notes:

- Use **one resistor per LED**. A shared resistor is fine for single-LED rounds,
  but the game flashes all three LEDs together for feedback.
- The buttons use the Uno's internal pull-ups, so they connect straight to GND.
  No external button resistors are needed.
- Keep D0/D1 free for USB Serial.
- 1K resistors are safe; the LEDs will be a little dimmer than with 220–330 Ω.

For a 4-pin tactile button, place it across the breadboard's center gap and
connect one side to the digital pin and the opposite side to GND.

### I2C LCD

Connect the 4 pins on the LCD's I2C backpack to the Uno:

| LCD backpack pin | Arduino Uno pin |
|---|---|
| GND | GND |
| VCC | 5V |
| SDA | A4 |
| SCL | A5 |

Notes:

- The sketch uses the `hd44780` library with auto address detection, so you do
  **not** need to know whether the backpack is at `0x3F`, `0x27`, or another
  common address.
- If the LCD is blank but the backlight is on, adjust the small blue contrast
  potentiometer on the back of the LCD/backpack with a small screwdriver.
- If the backlight is off, check VCC/GND and the backpack jumper (if present).
- The game still runs with Serial-only output if the LCD is not connected or
  fails to initialize; the Serial Monitor will report the LCD status.

## Arduino library

The sketch needs the `hd44780` library installed. It was installed here with:

```powershell
& "C:\Program Files\Arduino CLI\arduino-cli.exe" lib install hd44780
```

In the Arduino IDE, install it from **Sketch → Include Library → Manage
Libraries… → search "hd44780" → Install**.

## Game rules

1. Press any button to start.
2. After a short random delay, one LED lights up.
3. Press the matching button as fast as you can.
4. You lose a life when you:
   - press the wrong button (`WRONG`),
   - run out of time (`TOO SLOW`), or
   - press a button during the random pre-light delay (`TOO EARLY` / false start).
5. You start with 3 lives. Every 5 hits increases the level:
   - reaction window starts at 1200 ms and shrinks by 80 ms per level,
     down to 450 ms,
   - the random pre-light delay also gets shorter.
6. At 0 lives, the game ends. Press any button to play again.

### Scoring

Each hit is worth:

- 100 base points
- up to 100 speed bonus points (faster = more)
- streak bonus: +10 per consecutive hit, capped at +50

A miss resets the streak.

## LCD screen guide

| LCD line 1 | LCD line 2 | Meaning |
|---|---|---|
| `REACTION RUSH` | `HS:0 Press!` | Ready. `HS` is the saved high score. Press any button to start. |
| `GET READY...` | `3` / `2` / `1` | Countdown. The LEDs chase blue → red → green. |
| `WAIT FOR IT...` | `S:0 L:3 Lv1` | Random delay. Do **not** press yet. `S` = score, `L` = lives, `Lv` = level. |
| `PRESS: BLUE` | `S:0 L:3 Lv1` | The blue LED is on. Press the blue button now. Same for `RED` and `GREEN`. |
| `HIT +184 218ms` | `S:184 L:3 Lv1` | Correct press. Points earned and reaction time in ms. |
| `MISS: WRONG` | `S:0 L:2 Lv1` | Wrong button. Lives update immediately. |
| `MISS: TOO SLOW` | `S:0 L:2 Lv1` | The reaction window ran out. |
| `MISS: TOO EARLY` | `S:0 L:2 Lv1` | You pressed during the random delay (false start). |
| `GAME OVER` | `S:123  HI:456` | Final score and current high score. Press any button to return to the ready screen. |

## Serial Monitor

Open the Serial Monitor at **115200 baud**. It shows the same events plus more
detail: high score, level ups, full hit results with streaks, misses, game over
stats, and the new high score when one is set. If the LCD fails to initialize,
the status is printed here.

## Build with Arduino CLI

From this folder:

```powershell
& "C:\Program Files\Arduino CLI\arduino-cli.exe" compile --fqbn arduino:avr:uno ReactionGame
```

If a COM port is connected, upload with:

```powershell
& "C:\Program Files\Arduino CLI\arduino-cli.exe" upload --fqbn arduino:avr:uno -p COM5 ReactionGame
```

Replace `COM5` with the actual port. Find ports with:

```powershell
& "C:\Program Files\Arduino CLI\arduino-cli.exe" board list
```

The sketch can also be opened directly in the Arduino IDE:
`ReactionGame/ReactionGame.ino`.

## Hardware test checklist

- [ ] Each LED lights when its state is reached during a game.
- [ ] Each button is detected only once per press (no double counting).
- [ ] Holding a button through the end of a round does not cause an instant
      press in the next round.
- [ ] Correct button before the window closes scores points.
- [ ] Wrong button costs a life and resets the streak.
- [ ] Waiting too long costs a life.
- [ ] Pressing during the random delay is treated as a false start.
- [ ] The reaction window visibly shortens as levels increase.
- [ ] Three misses end the game and blink the LEDs.
- [ ] A new high score survives power cycling the Uno.
- [ ] LCD shows the ready screen on boot.
- [ ] LCD shows the target color during each round.
- [ ] LCD shows hit points, reaction time, misses, and lives correctly.
- [ ] LCD shows game over and returns to the ready screen after a button press.

## Troubleshooting

- **LCD is completely blank:** check GND/VCC/SDA/SCL wiring, then adjust the
  contrast pot. Make sure SDA is on A4 and SCL is on A5.
- **LCD backlight on but no characters:** almost always the contrast pot.
- **Serial says `LCD init failed`:** the backpack was not found on the I2C bus.
  Check wiring and power. The game will still run with Serial output.
- **Game does not start:** confirm a button is wired between its digital pin
  (D2/D3/D4) and GND, and that the matching LED is on D9/D10/D11 through its
  1K resistor.
- **A color is wrong:** the code maps blue → D9/D2, red → D10/D3, green →
  D11/D4. Swap the wire if your physical layout differs.