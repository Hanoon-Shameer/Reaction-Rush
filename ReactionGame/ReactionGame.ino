/*
 * Reaction Rush
 * -------------
 * Three LEDs (blue, red, green), three matching buttons, and a 16x2 I2C LCD.
 *
 * Gameplay:
 *   1. Press any button to start.
 *   2. After a short random delay, one LED lights up.
 *   3. Press that LED's matching button as fast as you can.
 *   4. Wrong button, timeout, or pressing during the random delay
 *      ("false start") costs one of your three lives.
 *   5. Every 5 hits increases the level: the reaction window and the
 *      random delay both shrink.
 *   6. Game over at 0 lives. The high score is kept in EEPROM.
 *
 * Pin map (Arduino Uno R3):
 *   Blue LED  -> D9  -> 1K resistor -> GND
 *   Red LED   -> D10 -> 1K resistor -> GND
 *   Green LED -> D11 -> 1K resistor -> GND
 *   Blue button  -> D2 -> GND (internal pull-up enabled)
 *   Red button   -> D3 -> GND (internal pull-up enabled)
 *   Green button -> D4 -> GND (internal pull-up enabled)
 *   I2C LCD  -> A4 (SDA), A5 (SCL), 5V, GND
 *
 * The LCD uses the hd44780 library with an I2C expander backpack
 * (PCF8574/MCP23008). The backpack address is auto-detected, so both
 * common addresses (0x3F and 0x27) work.
 *
 * Serial Monitor: 115200 baud.
 */

#include <Wire.h>
#include <EEPROM.h>
#include <stdio.h>

#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>

// ---------------------------------------------------------------------------
// Pins
// ---------------------------------------------------------------------------
const uint8_t BUTTON_PINS[3] = {2, 3, 4};   // Blue, red, green
const uint8_t LED_PINS[3]    = {9, 10, 11}; // Blue, red, green
const char* COLOR_NAMES[3]   = {"BLUE", "RED", "GREEN"};

// ---------------------------------------------------------------------------
// LCD settings
// ---------------------------------------------------------------------------
const uint8_t LCD_COLS = 16;
const uint8_t LCD_ROWS = 2;

hd44780_I2Cexp lcd;
bool lcdReady = false;
uint8_t lastLcdCountdownStep = 255;

// ---------------------------------------------------------------------------
// Tunable game settings
// ---------------------------------------------------------------------------
const unsigned long DEBOUNCE_MS = 25;

const uint8_t START_LIVES = 3;
const unsigned int HITS_PER_LEVEL = 5;

const unsigned int REACTION_WINDOW_START_MS = 1200;
const unsigned int REACTION_WINDOW_MIN_MS   = 450;
const unsigned int REACTION_WINDOW_STEP_MS  = 80;

// Random pre-light delay shrinks as the level rises (level 1 -> level 10+).
const unsigned long DELAY_MIN_LEVEL1_MS = 700;
const unsigned long DELAY_MAX_LEVEL1_MS = 1500;
const unsigned long DELAY_MIN_MAX_LEVEL = 300;
const unsigned long DELAY_MAX_MAX_LEVEL = 700;
const uint8_t DELAY_RAMP_LEVEL = 10;

// Scoring: 100 base + up to 100 speed bonus + 10 per streak hit (max +50).
const int BASE_POINTS = 100;
const int MAX_SPEED_BONUS = 100;
const int STREAK_POINTS = 10;
const int MAX_STREAK_BONUS = 50;

// Feedback timing (milliseconds).
const unsigned long COUNTDOWN_STEP_MS = 250;   // 3-step LED chase
const unsigned long HIT_FLASH_MS      = 140;   // all LEDs on briefly
const unsigned long MISS_BLINK_HALF_MS = 90;   // 3 short blinks
const uint8_t MISS_BLINKS = 3;
const unsigned long GAMEOVER_BLINK_HALF_MS = 200; // 3 slower blinks
const uint8_t GAMEOVER_BLINKS = 3;

// EEPROM storage for the high score.
const uint32_t HIGH_SCORE_MAGIC = 0x52525347; // "RRSG"
const uint16_t HIGH_SCORE_VERSION = 1;
const int HIGH_SCORE_EEPROM_ADDR = 0;

// ---------------------------------------------------------------------------
// Game state
// ---------------------------------------------------------------------------
enum GameState {
  READY,
  COUNTDOWN,
  ROUND_WAIT,      // random delay before the LED lights up
  ROUND_ACTIVE,    // LED is on, waiting for the matching button
  HIT_FEEDBACK,
  MISS_FEEDBACK,
  GAMEOVER_FEEDBACK
};

struct Button {
  uint8_t pin;
  bool lastRawPressed;
  bool stablePressed;
  bool prevStablePressed;
  unsigned long lastChangeMs;
  bool pressedEvent;
};

Button buttons[3];
GameState state = READY;
unsigned long stateStartMs = 0;

int level = 1;
unsigned int hitsThisLevel = 0;
unsigned long score = 0;
uint8_t lives = START_LIVES;
uint8_t streak = 0;

int targetIndex = -1;
int lastTargetIndex = -1;
unsigned int reactionWindowMs = REACTION_WINDOW_START_MS;
unsigned long roundStartUs = 0;
unsigned long roundDelayMs = 0;
unsigned long roundDelayStartMs = 0;
bool awaitingRelease = false;

unsigned long reactionSumMs = 0;
unsigned int reactionCount = 0;
unsigned int bestReactionMs = 0;
unsigned long highScore = 0;

// ---------------------------------------------------------------------------
// LED helpers
// ---------------------------------------------------------------------------
void writeLeds(uint8_t mask) {
  for (uint8_t i = 0; i < 3; i++) {
    digitalWrite(LED_PINS[i], (mask & (1 << i)) ? HIGH : LOW);
  }
}

void setLed(uint8_t index, bool on) {
  digitalWrite(LED_PINS[index], on ? HIGH : LOW);
}

void allLedsOff() {
  writeLeds(0);
}

// ---------------------------------------------------------------------------
// LCD helpers
// ---------------------------------------------------------------------------
bool initLcd() {
  int status = lcd.begin(LCD_COLS, LCD_ROWS);

  if (status != 0) {
    Serial.print(F("LCD init failed (status "));
    Serial.print(status);
    Serial.println(F("). Continuing without LCD."));
    return false;
  }

  lcd.backlight();
  return true;
}

void lcdShow(const char* line1, const char* line2) {
  if (!lcdReady) return;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

void lcdShowReady() {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "REACTION RUSH");
  snprintf(line2, sizeof(line2), "HS:%lu Press!", highScore);
  lcdShow(line1, line2);
}

void lcdShowCountdown(uint8_t step) {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "GET READY...");
  snprintf(line2, sizeof(line2), "%u", (unsigned int)(3 - step));
  lcdShow(line1, line2);
}

void lcdShowWait() {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "WAIT FOR IT...");
  snprintf(line2, sizeof(line2), "S:%lu L:%u Lv%u",
           score, (unsigned int)lives, (unsigned int)level);
  lcdShow(line1, line2);
}

void lcdShowActive() {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "PRESS: %s", COLOR_NAMES[targetIndex]);
  snprintf(line2, sizeof(line2), "S:%lu L:%u Lv%u",
           score, (unsigned int)lives, (unsigned int)level);
  lcdShow(line1, line2);
}

void lcdShowHit(int points, unsigned long reactionMs) {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "HIT +%d %lums", points, reactionMs);
  snprintf(line2, sizeof(line2), "S:%lu L:%u Lv%u",
           score, (unsigned int)lives, (unsigned int)level);
  lcdShow(line1, line2);
}

void lcdShowMiss(const char* reason) {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "MISS: %s", reason);
  snprintf(line2, sizeof(line2), "S:%lu L:%u Lv%u",
           score, (unsigned int)lives, (unsigned int)level);
  lcdShow(line1, line2);
}

void lcdShowGameOver() {
  char line1[17];
  char line2[17];

  snprintf(line1, sizeof(line1), "GAME OVER");
  snprintf(line2, sizeof(line2), "S:%lu  HI:%lu", score, highScore);
  lcdShow(line1, line2);
}

// ---------------------------------------------------------------------------
// Button helpers
// ---------------------------------------------------------------------------
void initButtons() {
  for (uint8_t i = 0; i < 3; i++) {
    buttons[i].pin = BUTTON_PINS[i];
    pinMode(buttons[i].pin, INPUT_PULLUP);
    buttons[i].lastRawPressed = (digitalRead(buttons[i].pin) == LOW);
    buttons[i].stablePressed = buttons[i].lastRawPressed;
    buttons[i].prevStablePressed = buttons[i].stablePressed;
    buttons[i].lastChangeMs = millis();
    buttons[i].pressedEvent = false;
  }
}

void updateButtons(unsigned long now) {
  for (uint8_t i = 0; i < 3; i++) {
    Button& b = buttons[i];
    bool rawPressed = (digitalRead(b.pin) == LOW);

    if (rawPressed != b.lastRawPressed) {
      b.lastRawPressed = rawPressed;
      b.lastChangeMs = now;
    }

    if ((now - b.lastChangeMs) >= DEBOUNCE_MS && rawPressed != b.stablePressed) {
      b.prevStablePressed = b.stablePressed;
      b.stablePressed = rawPressed;
      if (b.stablePressed && !b.prevStablePressed) {
        b.pressedEvent = true;
      }
    }
  }
}

bool anyPressEvent() {
  for (uint8_t i = 0; i < 3; i++) {
    if (buttons[i].pressedEvent) return true;
  }
  return false;
}

bool takePressEvent(uint8_t index) {
  bool event = buttons[index].pressedEvent;
  buttons[index].pressedEvent = false;
  return event;
}

void clearAllPressEvents() {
  for (uint8_t i = 0; i < 3; i++) {
    buttons[i].pressedEvent = false;
  }
}

bool allButtonsReleased() {
  for (uint8_t i = 0; i < 3; i++) {
    if (buttons[i].stablePressed) return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// High score storage
// ---------------------------------------------------------------------------
struct HighScoreData {
  uint32_t magic;
  uint16_t version;
  uint32_t score;
};

void loadHighScore() {
  HighScoreData data;
  EEPROM.get(HIGH_SCORE_EEPROM_ADDR, data);

  if (data.magic == HIGH_SCORE_MAGIC && data.version == HIGH_SCORE_VERSION) {
    highScore = data.score;
  } else {
    highScore = 0;
  }
}

void saveHighScore() {
  HighScoreData data;
  data.magic = HIGH_SCORE_MAGIC;
  data.version = HIGH_SCORE_VERSION;
  data.score = (uint32_t)constrain(score, 0UL, 0xFFFFFFFFUL);
  EEPROM.put(HIGH_SCORE_EEPROM_ADDR, data);
}

// ---------------------------------------------------------------------------
// Game logic
// ---------------------------------------------------------------------------
unsigned int reactionWindowForLevel(uint8_t currentLevel) {
  unsigned int decrease =
      (unsigned int)(currentLevel - 1) * REACTION_WINDOW_STEP_MS;

  if (decrease >= (REACTION_WINDOW_START_MS - REACTION_WINDOW_MIN_MS)) {
    return REACTION_WINDOW_MIN_MS;
  }

  return REACTION_WINDOW_START_MS - decrease;
}

unsigned long randomDelayForLevel(uint8_t currentLevel) {
  uint8_t rampLevel = constrain((int)currentLevel, 1, DELAY_RAMP_LEVEL);
  unsigned long minMs = map(
      (long)rampLevel, 1, DELAY_RAMP_LEVEL,
      DELAY_MIN_LEVEL1_MS, DELAY_MIN_MAX_LEVEL);
  unsigned long maxMs = map(
      (long)rampLevel, 1, DELAY_RAMP_LEVEL,
      DELAY_MAX_LEVEL1_MS, DELAY_MAX_MAX_LEVEL);

  if (maxMs <= minMs) return minMs;
  return random(minMs, maxMs + 1);
}

int randomTargetExcludingLast() {
  if (lastTargetIndex < 0) {
    return (int)random(0, 3);
  }

  uint8_t choice = (uint8_t)random(0, 2); // 0 or 1
  return (choice >= (uint8_t)lastTargetIndex) ? choice + 1 : choice;
}

void printReadyScreen() {
  Serial.println();
  Serial.println(F("=== REACTION RUSH ==="));
  Serial.print(F("High score: "));
  Serial.println(highScore);
  Serial.println(F("Press any button to start."));

  lcdShowReady();
}

void startNewGame(unsigned long now) {
  score = 0;
  lives = START_LIVES;
  level = 1;
  hitsThisLevel = 0;
  streak = 0;
  reactionSumMs = 0;
  reactionCount = 0;
  bestReactionMs = 0;
  targetIndex = -1;
  lastTargetIndex = -1;
  reactionWindowMs = REACTION_WINDOW_START_MS;
  awaitingRelease = false;
  lastLcdCountdownStep = 255;
  clearAllPressEvents();
  allLedsOff();

  state = COUNTDOWN;
  stateStartMs = now;

  Serial.println();
  Serial.println(F("Get ready..."));
}

void startRoundWait(unsigned long now) {
  state = ROUND_WAIT;
  stateStartMs = now;
  awaitingRelease = true;
  roundDelayMs = 0;
  roundDelayStartMs = 0;
  targetIndex = -1;
  allLedsOff();
  clearAllPressEvents();

  lcdShowWait();
}

void startRoundActive(unsigned long now) {
  targetIndex = randomTargetExcludingLast();
  lastTargetIndex = targetIndex;
  reactionWindowMs = reactionWindowForLevel(level);

  allLedsOff();
  setLed((uint8_t)targetIndex, true);

  roundStartUs = micros();
  state = ROUND_ACTIVE;
  stateStartMs = now;

  lcdShowActive();
}

void registerHit(unsigned long now) {
  unsigned long reactionMs = (micros() - roundStartUs) / 1000UL;
  if (reactionMs > reactionWindowMs) {
    reactionMs = reactionWindowMs;
  }

  hitsThisLevel++;
  if (hitsThisLevel >= HITS_PER_LEVEL) {
    hitsThisLevel = 0;
    level++;
    Serial.print(F("Level up! Level "));
    Serial.println(level);
  }

  streak++;
  if (streak > 250) streak = 250; // keep the bonus calculation sane

  int speedBonus = MAX_SPEED_BONUS -
                   (int)((reactionMs * 100UL) / reactionWindowMs);
  speedBonus = constrain(speedBonus, 0, MAX_SPEED_BONUS);

  int streakBonus = (int)min((unsigned int)STREAK_POINTS * (streak - 1),
                             (unsigned int)MAX_STREAK_BONUS);
  int points = BASE_POINTS + speedBonus + streakBonus;

  score += (unsigned long)points;
  reactionSumMs += reactionMs;
  reactionCount++;

  if (reactionCount == 1 || reactionMs < bestReactionMs) {
    bestReactionMs = (unsigned int)reactionMs;
  }

  Serial.print(F("HIT  "));
  Serial.print(COLOR_NAMES[targetIndex]);
  Serial.print(F("  "));
  Serial.print(reactionMs);
  Serial.print(F(" ms  +"));
  Serial.print(points);
  Serial.print(F(" pts  (score "));
  Serial.print(score);
  Serial.print(F(", streak "));
  Serial.print(streak);
  Serial.println(F(")"));

  lcdShowHit(points, reactionMs);

  state = HIT_FEEDBACK;
  stateStartMs = now;
}

void registerMiss(const char* reason, unsigned long now) {
  streak = 0;
  lives--;

  Serial.print(F("MISS - "));
  Serial.print(reason);
  Serial.print(F("  Lives: "));
  Serial.println(lives);

  lcdShowMiss(reason);

  state = MISS_FEEDBACK;
  stateStartMs = now;
}

void enterGameOver(unsigned long now) {
  state = GAMEOVER_FEEDBACK;
  stateStartMs = now;
  allLedsOff();
  clearAllPressEvents();

  Serial.println();
  Serial.println(F("GAME OVER"));

  lcdShowGameOver();
}

void finishGameOver(unsigned long now) {
  if (score > highScore) {
    highScore = score;
    saveHighScore();
    Serial.println(F("New high score!"));
  }

  Serial.print(F("Final score: "));
  Serial.println(score);
  Serial.print(F("Best reaction: "));
  Serial.print(bestReactionMs);
  Serial.println(F(" ms"));

  if (reactionCount > 0) {
    Serial.print(F("Average reaction: "));
    Serial.print(reactionSumMs / reactionCount);
    Serial.println(F(" ms"));
  }

  Serial.print(F("High score: "));
  Serial.println(highScore);
  Serial.println(F("Press any button to play again."));

  state = READY;
  stateStartMs = now;
  allLedsOff();
  clearAllPressEvents();

  lcdShowReady();
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------
void updateReady(unsigned long now) {
  if (anyPressEvent()) {
    startNewGame(now);
  }
}

void updateCountdown(unsigned long now) {
  unsigned long elapsed = now - stateStartMs;
  uint8_t step = (uint8_t)(elapsed / COUNTDOWN_STEP_MS);

  if (step < 3) {
    writeLeds((uint8_t)(1 << step));

    if (step != lastLcdCountdownStep) {
      lastLcdCountdownStep = step;
      lcdShowCountdown(step);
    }
  } else {
    allLedsOff();
    if (allButtonsReleased()) {
      startRoundWait(now);
    }
  }
}

void updateRoundWait(unsigned long now) {
  // Do not start the random delay while a button is still held down.
  if (awaitingRelease) {
    clearAllPressEvents();

    if (allButtonsReleased()) {
      roundDelayMs = randomDelayForLevel(level);
      roundDelayStartMs = now;
      awaitingRelease = false;
    }
    return;
  }

  if (anyPressEvent()) {
    clearAllPressEvents();
    registerMiss("TOO EARLY", now);
    return;
  }

  if ((now - roundDelayStartMs) >= roundDelayMs) {
    startRoundActive(now);
  }
}

void updateRoundActive(unsigned long now) {
  for (uint8_t i = 0; i < 3; i++) {
    if (takePressEvent(i)) {
      if ((int)i == targetIndex) {
        registerHit(now);
      } else {
        registerMiss("WRONG", now);
      }
      return;
    }
  }

  if ((now - stateStartMs) >= reactionWindowMs) {
    registerMiss("TOO SLOW", now);
  }
}

void updateHitFeedback(unsigned long now) {
  unsigned long elapsed = now - stateStartMs;

  if (elapsed < HIT_FLASH_MS) {
    writeLeds(0b111);
  } else {
    allLedsOff();
    startRoundWait(now);
  }
}

void updateMissFeedback(unsigned long now) {
  unsigned long elapsed = now - stateStartMs;
  unsigned long totalMs =
      (unsigned long)MISS_BLINKS * 2UL * MISS_BLINK_HALF_MS;

  if (elapsed >= totalMs) {
    allLedsOff();

    if (lives == 0) {
      enterGameOver(now);
    } else {
      startRoundWait(now);
    }
    return;
  }

  bool on = ((elapsed / MISS_BLINK_HALF_MS) % 2) == 0;
  writeLeds(on ? 0b111 : 0);
}

void updateGameOverFeedback(unsigned long now) {
  unsigned long elapsed = now - stateStartMs;
  unsigned long totalMs =
      (unsigned long)GAMEOVER_BLINKS * 2UL * GAMEOVER_BLINK_HALF_MS;

  if (elapsed >= totalMs) {
    finishGameOver(now);
    return;
  }

  bool on = ((elapsed / GAMEOVER_BLINK_HALF_MS) % 2) == 0;
  writeLeds(on ? 0b111 : 0);
}

void updateGame(unsigned long now) {
  updateButtons(now);

  switch (state) {
    case READY:
      updateReady(now);
      break;
    case COUNTDOWN:
      updateCountdown(now);
      break;
    case ROUND_WAIT:
      updateRoundWait(now);
      break;
    case ROUND_ACTIVE:
      updateRoundActive(now);
      break;
    case HIT_FEEDBACK:
      updateHitFeedback(now);
      break;
    case MISS_FEEDBACK:
      updateMissFeedback(now);
      break;
    case GAMEOVER_FEEDBACK:
      updateGameOverFeedback(now);
      break;
  }
}

// ---------------------------------------------------------------------------
// Setup / loop
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);

  for (uint8_t i = 0; i < 3; i++) {
    pinMode(LED_PINS[i], OUTPUT);
  }
  allLedsOff();

  initButtons();
  lcdReady = initLcd();
  loadHighScore();

  // A0 is intentionally left unconnected; its noise helps seed randomness.
  randomSeed((unsigned long)analogRead(A0) ^ (unsigned long)micros());

  printReadyScreen();
}

void loop() {
  updateGame(millis());
}