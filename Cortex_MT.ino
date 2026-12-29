#include <LiquidCrystal.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <string.h>
#include "SimpleClock.h"

// LCD pins: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(7, 8, 9, 10, 11, 12);

// Hardware pins
const uint8_t TRIG_PIN = 2;
const uint8_t ECHO_PIN = 3;
const uint8_t BUTTON_PIN = 4;
const uint8_t JOY_X = A0;
const uint8_t JOY_Y = A1;

const char menu_0[] PROGMEM = "Distance";
const char menu_1[] PROGMEM = "Light meter";
const char menu_2[] PROGMEM = "Sounds";
const char menu_3[] PROGMEM = "Game";
const char menu_4[] PROGMEM = "Clock";
const char menu_5[] PROGMEM = "Wi-Fi scan";
const char menu_6[] PROGMEM = "Servo";

const char* const MENU_ITEMS[] PROGMEM = {
  menu_0, menu_1, menu_2, menu_3, menu_4, menu_5, menu_6
};
const uint8_t MENU_COUNT = 7;

const char clock_menu_0[] PROGMEM = "Time";
const char clock_menu_1[] PROGMEM = "Timer";
const char clock_menu_2[] PROGMEM = "Stopwatch";
const char clock_menu_3[] PROGMEM = "Alarm";
const char clock_menu_4[] PROGMEM = "Tone";
const char* const CLOCK_MENU_ITEMS[] PROGMEM = {
  clock_menu_0, clock_menu_1, clock_menu_2, clock_menu_3, clock_menu_4
};
const uint8_t CLOCK_MENU_COUNT = 5;

const char game_menu_0[] PROGMEM = "DOOM";
const char game_menu_1[] PROGMEM = "Snake";
const char* const GAME_MENU_ITEMS[] PROGMEM = {
  game_menu_0, game_menu_1
};
const uint8_t GAME_MENU_COUNT = 2;

// Persistent UI/input state (always needed)
uint8_t selected = 0;
bool inMenu = true;
bool inGameMenu = false;
uint8_t gameMenuSelected = 0;
bool gameMenuNameVisible = true;
unsigned long gameMenuLastBlink = 0;
bool gameMenuPressPending = false;
bool lastRawButton = HIGH;
bool buttonState = HIGH;
const bool soundOn = true;
const uint8_t BUZZER_PIN = 5;
unsigned long lastBeepAt = 0;
void playTone(unsigned int freq, unsigned long duration);
void updateClockScreen();
int nonGameJoystickStep();
SimpleClock clock;
uint8_t lastClockMinute = 255;
bool gameResultPressPending = false;

const uint16_t HAPPY_BIRTHDAY_N[] PROGMEM = {
  392,250, 392,250, 440,500, 392,500, 523,500, 494,1000,
  392,250, 392,250, 440,500, 392,500, 587,500, 523,1000, // 67 :)
  392,250, 392,250, 784,500, 659,500, 523,500, 494,500, 440,1000,
  698,250, 698,250, 659,500, 523,500, 587,500, 523,1000
};
const uint16_t XMAS_N[] PROGMEM = {
  294,300, 392,300, 392,300, 440,300, 392,300, 370,300, 330,300,
  330,300, 440,300, 440,300, 494,300, 440,300, 392,300, 370,300,
  294,300, 294,300, 330,300, 440,300, 370,300, 392,600
};
const uint16_t ODE_N[] PROGMEM = {
  330,300, 330,300, 349,300, 392,300, 392,300, 349,300, 330,300, 294,300,
  262,300, 262,300, 294,300, 330,300, 330,300, 294,300, 294,600
};
const uint16_t TWINKLE_N[] PROGMEM = {
  262,300, 262,300, 392,300, 392,300, 440,300, 440,300, 392,600,
  349,300, 349,300, 330,300, 330,300, 294,300, 294,300, 262,600
};
const uint16_t JINGLE_N[] PROGMEM = {
  330,300, 330,300, 330,600, 330,300, 330,300, 330,600,
  330,300, 392,300, 262,300, 294,300, 330,1200
};
const uint16_t MARY_N[] PROGMEM = {
  330,300, 294,300, 262,300, 294,300, 330,300, 330,300, 330,600,
  294,300, 294,300, 294,600, 330,300, 392,300, 392,600,
  330,300, 294,300, 262,300, 294,300, 330,300, 330,300, 330,300, 330,300,
  294,300, 294,300, 330,300, 294,300, 262,900
};
const uint16_t ROW_N[] PROGMEM = {
  262,300, 262,300, 262,600, 294,300, 330,600,
  330,300, 294,300, 330,300, 349,300, 392,900,
  523,300, 523,300, 523,450, 392,150, 392,300, 330,300, 330,300, 262,600,
  392,300, 392,300, 392,450, 330,150, 330,300, 294,300, 294,300, 262,600
};
const uint16_t LONDON_N[] PROGMEM = {
  392,300, 440,300, 392,300, 349,300, 330,300, 349,300, 392,600,
  294,300, 330,300, 349,600, 330,300, 349,300, 392,600,
  392,300, 440,300, 392,300, 349,300, 330,300, 349,300, 392,600,
  294,300, 392,300, 330,300, 349,300, 392,300, 294,300, 262,600
};

struct Song {
  const uint16_t* notes;
  uint8_t count;
  const char* name;
};
const Song SONGS[] = {
  { HAPPY_BIRTHDAY_N, 25, "Happy Birthday" },
  { XMAS_N, 20, "Merry Christmas" },
  { ODE_N, 15, "Ode to Joy" },
  { TWINKLE_N, 14, "Twinkle Twinkle" },
  { JINGLE_N, 11, "Jingle Bells" },
  { MARY_N, 26, "Mary Had a Lamb" },
  { ROW_N, 26, "Row Your Boat" },
  { LONDON_N, 27, "London Bridge" }
};
const uint8_t SONG_COUNT = 8;
const char* const SONG_SHORT_NAMES[] = {
  "HBday", "Xmas", "Ode", "Twinkle",
  "Jingle", "Mary", "Row", "London"
};
uint8_t songIndex = 0;
bool songPlaying = false;
bool soundNameVisible = true;
unsigned long soundLastBlink = 0;
uint8_t songNote = 0;
unsigned long noteEndAt = 0;
int songJoyHeld = 0;
unsigned long songNextMoveAt = 0;
unsigned long rawChangedAt = 0;
unsigned long buttonDownAt = 0;
bool buttonReleasedEvent = false;
bool buttonHoldTriggered = false;
bool mainMenuPressPending = false;
bool soundPressPending = false;

const unsigned long BUTTON_HOLD_TO_EXIT = 1000;

// -------------------- Dynamic App States --------------------

struct MenuState {
  bool nameVisible = true;
  int8_t heldDirection = 0;
  unsigned long nextMoveAt = 0;
  unsigned long lastBlink = 0;
};

uint8_t clockSelected = 0;
bool inClockMenu = false;
bool clockMenuNameVisible = true;
int8_t clockMenuHeldDirection = 0;
unsigned long clockMenuNextMoveAt = 0;
unsigned long clockMenuLastBlink = 0;
uint8_t clockMode = 0;
bool clockMenuPressPending = false;
bool clockToolPressPending = false;
int8_t clockToolHeldDirection = 0;
unsigned long clockToolNextMoveAt = 0;

unsigned long timerSeconds = 60;
unsigned long timerLastTick = 0;
bool timerRunning = false;
int8_t timerAdjustHeldDirection = 0;

unsigned long stopwatchStartedAt = 0;
unsigned long stopwatchElapsedMillis = 0;
bool stopwatchRunning = false;

uint8_t alarmHour = 0;
uint8_t alarmMinute = 0;
bool alarmEnabled = false;
bool alarmTriggered = false;
bool alarmInitialized = false;
uint8_t clockToneIndex = 0;

struct DistanceState {
  uint16_t readings[5];
  uint8_t sampleCount = 0;
  unsigned long lastSample = 0;
};

// Game map can grow to 19 by 13.
// Keeping the maximum product below 256 lets the pathfinding queue store each map cell in one byte.
const int MAX_MAP_W = 19;
const int MAX_MAP_H = 13;
const int GAME_COLS = 12;
const float FOV = 60.0;
const float VIEW_DISTANCE = 8.0;
const int MAX_ENEMIES = 8;

const unsigned long FIRST_SPAWN_DELAY = 5000;
const unsigned long ENEMY_UPDATE_DELAY = 220;
const unsigned long DAMAGE_DELAY = 800;
const unsigned long FIRE_DELAY = 200;
const unsigned long FRAME_INTERVAL = 75;

struct Enemy {
  float x;
  float y;
  int8_t health;
  bool active;
};

struct GameState {
  // One bit per map cell instead of one byte + NUL terminator; saves 229 bytes of SRAM.
  uint8_t gameMap[(MAX_MAP_W * MAX_MAP_H + 7) / 8];
  uint8_t mapW = 11;
  uint8_t mapH = 9;

  uint8_t navigation[MAX_MAP_H][MAX_MAP_W];

  float playerX = 1.5;
  float playerY = 1.5;
  float playerDirection = 0.0;

  Enemy enemies[MAX_ENEMIES];

  uint8_t currentRound = 1;
  uint8_t enemyCount = 0;
  uint8_t killsThisRound = 0;
  int8_t gameHealth = 100;
  int8_t armor = 50;

  bool enemiesSpawned = false;
  bool roundWon = false;
  bool gameFinished = false;
  bool playerDead = false;
  bool endScreenVisible = false;
  uint8_t lastWeaponState = 255;
  uint8_t hudAlertType = 0; // 0=none, 1=hit, 2=kill, 3=damage

  unsigned long roundStartAt = 0;
  unsigned long lastEnemyUpdate = 0;
  unsigned long lastDamageAt = 0;
  unsigned long lastFireAt = 0;
  unsigned long weaponRaisedUntil = 0;
  unsigned long winMessageAt = 0;
  unsigned long lastFrameAt = 0;
  unsigned long hudAlertUntil = 0;
};

MenuState* menu = nullptr;
DistanceState* dist = nullptr;
GameState* game = nullptr;

const uint8_t SNAKE_MAX_CELLS = 32;
uint8_t snakeBody[SNAKE_MAX_CELLS];
uint8_t snakeLength = 0;
uint8_t snakeDirection = 0; // 0=right, 1=down, 2=left, 3=up
uint8_t snakeFood = 0;
bool snakeActive = false;
bool snakeGameOver = false;
unsigned long snakeLastStep = 0;
const unsigned long SNAKE_STEP_DELAY = 350;

void unloadAllApps() {
  if (menu) { delete menu; menu = nullptr; }
  if (dist) { delete dist; dist = nullptr; }
  if (game) { delete game; game = nullptr; }
  snakeActive = false;
}

// -------------------- General helpers --------------------

float degreesToRadians(float degrees) {
  return degrees * PI / 180.0;
}

void printLine(int row, const char* text) {
  lcd.setCursor(0, row);
  int length = lcd.print(text);
  while (length++ < 16) lcd.print(' ');
}

void printLine_P(int row, const char* progmemStr) {
  char buf[17];
  strncpy_P(buf, progmemStr, 16);
  buf[16] = '\0';
  printLine(row, buf);
}

void drawMenuName() {
  lcd.setCursor(2, 0);
  int length = 0;
  if (menu && menu->nameVisible) {
    char buf[15];
    const char* ptr = (const char*)pgm_read_ptr(&MENU_ITEMS[selected]);
    strncpy_P(buf, ptr, 14);
    buf[14] = '\0';
    length = lcd.print(buf);
  }
  while (length++ < 14) lcd.print(' ');
}

void showMenu() {
  noTone(BUZZER_PIN);
  if (!menu) {
    unloadAllApps();
    menu = new MenuState();
    if (!menu) return;
  }
  inMenu = true;
  inClockMenu = false;
  inGameMenu = false;
  menu->nameVisible = true;
  menu->lastBlink = millis();
  buttonDownAt = 0;

  printLine_P(0, PSTR(">"));
  drawMenuName();

  if (selected <= 4) {
    printLine_P(1, PSTR("Push to open"));
  } else {
    printLine_P(1, PSTR("Coming soon"));
  }
}

bool buttonPressed() {
  bool buttonRaw = digitalRead(BUTTON_PIN) == LOW;
  bool raw = !buttonRaw;
  buttonReleasedEvent = false;

  if (raw != lastRawButton) {
    lastRawButton = raw;
    rawChangedAt = millis();
  }

  if (millis() - rawChangedAt > 25 && raw != buttonState) {
    buttonState = raw;
    if (buttonState == LOW) return true;
    buttonReleasedEvent = true;
  }

  return false;
}

// Non-game controls use both joystick axes:
// up or right = +1, down or left = -1.
int nonGameJoystickStep() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);

  // This joystick's raw axis polarity is reversed from its physical labels.
  if (y > 750 || x < 250) return 1;
  if (y < 250 || x > 750) return -1;
  return 0;
}

// Main Menu and Clock Menu use the opposite raw polarity from the other
// clock tools on this joystick.
int menuClockJoystickStep() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);
  int8_t rawDirection = 0;

  if (y < 250 || x > 750) rawDirection = 1;
  else if (y > 750 || x < 250) rawDirection = -1;

  static int8_t lastRawDirection = 0;
  static int8_t stableDirection = 0;
  static int8_t repeatingDirection = 0;
  static unsigned long rawChangedAt = 0;
  static unsigned long nextMoveAt = 0;
  unsigned long now = millis();

  if (rawDirection != lastRawDirection) {
    lastRawDirection = rawDirection;
    rawChangedAt = now;
  }

  // Ignore short analog glitches before accepting a direction change.
  if (now - rawChangedAt < 60) return 0;

  if (stableDirection != rawDirection) {
    stableDirection = rawDirection;
    repeatingDirection = 0;
    if (stableDirection == 0) return 0;

    // A tap moves exactly one option as soon as the direction is stable.
    repeatingDirection = stableDirection;
    nextMoveAt = now + 400;
    return stableDirection;
  }

  if (stableDirection == 0) return 0;

  if ((long)(now - nextMoveAt) >= 0) {
    nextMoveAt = now + 400;
    return stableDirection;
  }

  return 0;
}

// -------------------- Menu controls --------------------

int menuJoystickStep() {
  if (!menu) return 0;
  return menuClockJoystickStep();
}

void updateMenu() {
  if (!menu) return;
  int next = (int)selected + menuJoystickStep();

  if (next >= 0 && next < MENU_COUNT && next != selected) {
    selected = (uint8_t)next;
    showMenu();
  }

  if (millis() - menu->lastBlink >= 500) {
    menu->lastBlink = millis();
    menu->nameVisible = !menu->nameVisible;
    drawMenuName();
  }
}

void drawClockMenuName() {
  lcd.setCursor(2, 0);
  int length = 0;
  if (clockMenuNameVisible) {
    char buf[15];
    const char* ptr = (const char*)pgm_read_ptr(&CLOCK_MENU_ITEMS[clockSelected]);
    strncpy_P(buf, ptr, 14);
    buf[14] = '\0';
    length = lcd.print(buf);
  }
  while (length++ < 14) lcd.print(' ');
}

void showClockMenu() {
  inMenu = false;
  inClockMenu = true;
  clockMenuNameVisible = true;
  clockMenuLastBlink = millis();
  clockMenuHeldDirection = 0;
  clockMenuPressPending = false;
  buttonDownAt = 0;

  printLine_P(0, PSTR(">"));
  drawClockMenuName();
  printLine_P(1, PSTR("Push to open"));
}

int clockMenuJoystickStep() {
  return menuClockJoystickStep();
}

void updateClockMenu() {
  int next = (int)clockSelected + clockMenuJoystickStep();

  if (next >= 0 && next < CLOCK_MENU_COUNT && next != clockSelected) {
    clockSelected = (uint8_t)next;
    clockMenuNameVisible = true;
    clockMenuLastBlink = millis();
    clockMenuNextMoveAt = millis() + 400;
    printLine_P(0, PSTR(">"));
    drawClockMenuName();
    printLine_P(1, PSTR("Push to open"));
  }

  if (millis() - clockMenuLastBlink >= 500) {
    clockMenuLastBlink = millis();
    clockMenuNameVisible = !clockMenuNameVisible;
    drawClockMenuName();
  }
}

void drawGameMenuName() {
  lcd.setCursor(2, 0);
  int length = 0;
  if (gameMenuNameVisible) {
    char buf[15];
    const char* ptr = (const char*)pgm_read_ptr(&GAME_MENU_ITEMS[gameMenuSelected]);
    strncpy_P(buf, ptr, 14);
    buf[14] = '\0';
    length = lcd.print(buf);
  }
  while (length++ < 14) lcd.print(' ');
}

void showGameMenu() {
  inMenu = false;
  inClockMenu = false;
  inGameMenu = true;
  gameMenuSelected = 0;
  gameMenuNameVisible = true;
  gameMenuLastBlink = millis();
  gameMenuPressPending = false;
  buttonDownAt = 0;
  printLine_P(0, PSTR(">"));
  drawGameMenuName();
  printLine_P(1, PSTR("Push to open"));
}

int gameMenuJoystickStep() {
  return menuClockJoystickStep();
}

void updateGameMenu() {
  int next = (int)gameMenuSelected + gameMenuJoystickStep();
  if (next >= 0 && next < GAME_MENU_COUNT && next != gameMenuSelected) {
    gameMenuSelected = (uint8_t)next;
    gameMenuNameVisible = true;
    gameMenuLastBlink = millis();
    drawGameMenuName();
  }

  if (millis() - gameMenuLastBlink >= 500) {
    gameMenuLastBlink = millis();
    gameMenuNameVisible = !gameMenuNameVisible;
    drawGameMenuName();
  }
}

const uint16_t CLOCK_TONE_FREQUENCIES[] = {880, 1200, 1600};
const uint8_t CLOCK_TONE_COUNT = 3;

void playClockAlert() {
  tone(BUZZER_PIN, CLOCK_TONE_FREQUENCIES[clockToneIndex], 900);
}

int clockToolJoystickStep() {
  unsigned long now = millis();
  int8_t direction = nonGameJoystickStep();

  if (direction == 0) {
    clockToolHeldDirection = 0;
  } else if (direction != clockToolHeldDirection) {
    clockToolHeldDirection = direction;
    clockToolNextMoveAt = now + 400;
    return direction;
  } else if ((long)(now - clockToolNextMoveAt) >= 0) {
    clockToolNextMoveAt = now + 250;
    return direction;
  }

  return 0;
}

int clockHorizontalStep() {
  return nonGameJoystickStep();
}

// Timer adjustment: physical up/right increases, physical down/left decreases.
// Each movement changes exactly 10 seconds. The joystick must return to its
// neutral position before another movement is accepted, so holding it cannot
// repeatedly add time.
int timerJoystickStep() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);
  int8_t direction = 0;

  if (y < 250 || x < 250) direction = 1;
  else if (y > 750 || x > 750) direction = -1;

  if (direction == 0) {
    timerAdjustHeldDirection = 0;
    return 0;
  }

  if (timerAdjustHeldDirection == 0) {
    timerAdjustHeldDirection = direction;
    return direction;
  }

  return 0;
}

void drawTimerScreen() {
  char line[17];
  unsigned long minutes = timerSeconds / 60;
  unsigned long seconds = timerSeconds % 60;
  snprintf(line, sizeof(line), "TIMER %02lu:%02lu", minutes, seconds);
  printLine(0, line);
  printLine_P(1, timerRunning ? PSTR("Running") : PSTR("Click:Start"));
}

void updateTimer() {
  unsigned long now = millis();

  if (timerRunning && now - timerLastTick >= 1000) {
    unsigned long elapsed = (now - timerLastTick) / 1000;
    timerLastTick += elapsed * 1000;

    if (elapsed >= timerSeconds) {
      timerSeconds = 0;
      timerRunning = false;
      playClockAlert();
    } else {
      timerSeconds -= elapsed;
    }
  }

  int step = timerJoystickStep();
  if (!timerRunning && step != 0) {
    long adjusted = (long)timerSeconds + step * 10L;
    if (adjusted < 0) adjusted = 0;
    if (adjusted > 5999) adjusted = 5999;
    timerSeconds = (unsigned long)adjusted;
  }

  drawTimerScreen();
}

void drawStopwatchScreen() {
  unsigned long elapsedMillis = stopwatchElapsedMillis;
  if (stopwatchRunning) {
    elapsedMillis += millis() - stopwatchStartedAt;
  }

  unsigned int minutes = (unsigned int)((elapsedMillis / 60000UL) % 100UL);
  unsigned int seconds = (unsigned int)((elapsedMillis / 1000UL) % 60UL);
  unsigned int milliseconds = (unsigned int)(elapsedMillis % 1000UL);
  char line[17];
  line[0] = '0' + (minutes / 10);
  line[1] = '0' + (minutes % 10);
  line[2] = ':';
  line[3] = '0' + (seconds / 10);
  line[4] = '0' + (seconds % 10);
  line[5] = '.';
  line[6] = '0' + (milliseconds / 100);
  line[7] = '0' + ((milliseconds / 10) % 10);
  line[8] = '0' + (milliseconds % 10);
  line[9] = '\0';
  printLine(0, line);
  printLine_P(1, stopwatchRunning ? PSTR("Running") : PSTR("Click:Start"));
}

void updateStopwatch() {
  clockToolJoystickStep();
  drawStopwatchScreen();
}

void drawAlarmScreen() {
  char line[17];
  snprintf(line, sizeof(line), "ALARM %02u:%02u",
           (unsigned)alarmHour, (unsigned)alarmMinute);
  printLine(0, line);
  printLine_P(1, alarmEnabled ? PSTR("ON") : PSTR("OFF"));
}

void updateAlarm() {
  int step = clockHorizontalStep();
  if (step != 0) {
    int total = (int)alarmHour * 60 + alarmMinute + step;
    total %= 1440;
    if (total < 0) total += 1440;
    alarmHour = (uint8_t)(total / 60);
    alarmMinute = (uint8_t)(total % 60);
    alarmTriggered = false;
  }

  SimpleClock::Time current = clock.now();
  if (alarmEnabled && !alarmTriggered &&
      current.hour == alarmHour && current.minute == alarmMinute) {
    alarmTriggered = true;
    alarmEnabled = false;
    playClockAlert();
  }

  drawAlarmScreen();
}

void updateToneScreen() {
  int step = clockToolJoystickStep();
  if (step != 0) {
    int next = (int)clockToneIndex + step;
    if (next < 0) next = 0;
    if (next >= CLOCK_TONE_COUNT) next = CLOCK_TONE_COUNT - 1;
    clockToneIndex = (uint8_t)next;
  }

  char line[17];
  snprintf(line, sizeof(line), "TONE %u", (unsigned)(clockToneIndex + 1));
  printLine(0, line);
  printLine_P(1, PSTR("Click:Test"));
}

void handleClockToolClick() {
  if (clockMode == 1) {
    if (timerRunning) {
      timerRunning = false;
    } else {
      if (timerSeconds == 0) timerSeconds = 60;
      timerRunning = true;
      timerLastTick = millis();
    }
  } else if (clockMode == 2) {
    if (stopwatchRunning) {
      stopwatchElapsedMillis += millis() - stopwatchStartedAt;
      stopwatchRunning = false;
    } else {
      stopwatchStartedAt = millis();
      stopwatchRunning = true;
    }
  } else if (clockMode == 3) {
    alarmEnabled = !alarmEnabled;
    alarmTriggered = false;
  } else if (clockMode == 4) {
    playClockAlert();
  }
}

void updateClockTool(bool pressed) {
  if (pressed) {
    clockToolPressPending = true;
  } else if (buttonReleasedEvent && clockToolPressPending && !buttonHoldTriggered) {
    clockToolPressPending = false;
    handleClockToolClick();
  }

  if (clockMode == 0) {
    updateClockScreen();
  } else if (clockMode == 1) {
    updateTimer();
  } else if (clockMode == 2) {
    updateStopwatch();
  } else if (clockMode == 3) {
    updateAlarm();
  } else {
    updateToneScreen();
  }
}

void openClockItem() {
  inClockMenu = false;
  clockMode = clockSelected;
  clockToolPressPending = false;
  clockToolHeldDirection = 0;

  if (clockSelected == 0) {
    lastClockMinute = 255;
    updateClockScreen();
  } else if (clockSelected == 1) {
    timerSeconds = 60;
    timerRunning = false;
    drawTimerScreen();
  } else if (clockSelected == 2) {
    stopwatchElapsedMillis = 0;
    stopwatchRunning = false;
    drawStopwatchScreen();
  } else if (clockSelected == 3) {
    if (!alarmInitialized) {
      SimpleClock::Time current = clock.now();
      unsigned int total = (unsigned)current.hour * 60 + current.minute + 1;
      total %= 1440;
      alarmHour = total / 60;
      alarmMinute = total % 60;
      alarmEnabled = false;
      alarmTriggered = false;
      alarmInitialized = true;
    }
    drawAlarmScreen();
  } else {
    updateToneScreen();
  }
}

// -------------------- Distance sensor --------------------

void updateDistance() {
  if (!dist) return;
  if (millis() - dist->lastSample < 200) return;
  dist->lastSample = millis();

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  uint16_t value = (uint16_t)pulseIn(ECHO_PIN, HIGH, 30000);
  unsigned long cm = value / 58;
  if (value != 0 && cm < 40) {
    unsigned long interval = constrain(cm * 12, 100, 500);
    if (millis() - lastBeepAt >= interval) {
      lastBeepAt = millis();
      playTone(1200, 60);
    }
  }

  uint8_t i = dist->sampleCount;
  while (i > 0 && dist->readings[i - 1] > value) {
    dist->readings[i] = dist->readings[i - 1];
    i--;
  }
  dist->readings[i] = value;
  dist->sampleCount++;

  if (dist->sampleCount >= 5) {
    char text[17];

    if (dist->readings[2] == 0) {
      printLine_P(1, PSTR("No echo"));
  } else {
      snprintf_P(text, sizeof(text), PSTR("%u cm"), dist->readings[2] / 58);
      printLine(1, text);
    }

    dist->sampleCount = 0;
  }
}

// -------------------- Map and rounds --------------------

bool isWall(int x, int y) {
  if (!game) return true;
  int index = y * game->mapW + x;
  return (game->gameMap[index >> 3] & (1 << (index & 7))) != 0;
}

void setWall(int x, int y, bool wall) {
  if (!game) return;
  int index = y * game->mapW + x;
  uint8_t mask = (uint8_t)(1 << (index & 7));
  if (wall) game->gameMap[index >> 3] |= mask;
  else game->gameMap[index >> 3] &= (uint8_t)~mask;
}

void buildMap(int roundNumber) {
  // Map grows from 10x9 to 19x13 across the ten rounds.
  game->mapW = 9 + roundNumber;
  game->mapH = 8 + (roundNumber + 1) / 2;

  if (game->mapW > MAX_MAP_W) game->mapW = MAX_MAP_W;
  if (game->mapH > MAX_MAP_H) game->mapH = MAX_MAP_H;

  for (int y = 0; y < game->mapH; y++) {
    for (int x = 0; x < game->mapW; x++) {
      if (x == 0 || y == 0 || x == game->mapW - 1 || y == game->mapH - 1) {
        setWall(x, y, true);
      } else {
        setWall(x, y, false);
      }
    }
  }

  // 4 distinct DOOM-inspired map layouts cycling across rounds.
  int layout = (roundNumber - 1) % 4;

  if (layout == 0) {
    // Pillars: open room with spaced cover pillars for strafing.
    for (int y = 2; y < game->mapH - 2; y += 2) {
      for (int x = 3; x < game->mapW - 2; x += 3) {
        setWall(x, y, true);
      }
    }
  } else if (layout == 1) {
    // Bunker: central room with 4 doorways.
    int midX = game->mapW / 2;
    int midY = game->mapH / 2;
    for (int x = midX - 2; x <= midX + 2; x++) {
      if (x > 1 && x < game->mapW - 2 && x != midX) {
        if (midY - 2 > 1) setWall(x, midY - 2, true);
        if (midY + 2 < game->mapH - 2) setWall(x, midY + 2, true);
      }
    }
    for (int y = midY - 2; y <= midY + 2; y++) {
      if (y > 1 && y < game->mapH - 2 && y != midY) {
        if (midX - 2 > 1) setWall(midX - 2, y, true);
        if (midX + 2 < game->mapW - 2) setWall(midX + 2, y, true);
      }
    }
  } else if (layout == 2) {
    // Corridors: alternating vertical walls with flanking gaps.
    for (int x = 4; x < game->mapW - 2; x += 3) {
      for (int y = 2; y < game->mapH - 1; y++) {
        if ((x + y + roundNumber) % 4 != 0) {
          setWall(x, y, true);
        }
      }
    }
  } else {
    // Arena: wide open center with corner cover walls.
    if (game->mapW > 8 && game->mapH > 6) {
      setWall(3, 3, true);
      setWall(4, 3, true);
      setWall(game->mapW - 4, 3, true);
      setWall(game->mapW - 5, 3, true);
      setWall(3, game->mapH - 4, true);
      setWall(4, game->mapH - 4, true);
      setWall(game->mapW - 4, game->mapH - 4, true);
      setWall(game->mapW - 5, game->mapH - 4, true);
    }
  }

  // Keep the player's starting area open.
  for (int y = 1; y <= 2 && y < game->mapH - 1; y++) {
    for (int x = 1; x <= 3 && x < game->mapW - 1; x++) {
      setWall(x, y, false);
    }
  }
}

bool spawnSpotVisible(float x, float y) {
  float dx = x - game->playerX;
  float dy = y - game->playerY;
  float distance = sqrt(dx * dx + dy * dy);
  if (distance < 2.5) return true; // Too close to player.

  float angle = atan2(dy, dx) * 180.0 / PI;
  float relative = angle - game->playerDirection;
  while (relative > 180) relative -= 360;
  while (relative < -180) relative += 360;

  if (fabs(relative) < FOV * 0.5 + 10.0) {
    float wallDist = castRay(degreesToRadians(angle));
    if (distance < wallDist + 0.45) {
      return true; // Directly in player's view.
    }
  }
  return false;
}

void spawnEnemies() {
  // Default positions across the map, away from the player's starting view.
  const int candidateX[MAX_ENEMIES] = {
    game->mapW - 2, game->mapW - 2, game->mapW - 4, game->mapW / 2,
    game->mapW / 2 + 2, game->mapW - 2, game->mapW / 2, game->mapW - 4
  };

  const int candidateY[MAX_ENEMIES] = {
    game->mapH - 2, game->mapH - 3, game->mapH - 2, game->mapH - 2,
    game->mapH - 3, game->mapH / 2 + 1, game->mapH / 2 + 1, game->mapH / 2 + 1
  };

  game->enemyCount = 2 + game->currentRound / 2;
  if (game->enemyCount > MAX_ENEMIES) game->enemyCount = MAX_ENEMIES;

  // Enemies take 2 to 5 bullets to kill across rounds 1-10.
  int enemyHealth = 2 + (game->currentRound - 1) / 3;
  if (enemyHealth > 5) enemyHealth = 5;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    game->enemies[i].active = false;
    game->enemies[i].health = enemyHealth;
  }

  for (int i = 0; i < game->enemyCount; i++) {
    int x = candidateX[i];
    int y = candidateY[i];

    if (x < 2) x = 2;
    if (x >= game->mapW - 1) x = game->mapW - 2;
    if (y < 2) y = 2;
    if (y >= game->mapH - 1) y = game->mapH - 2;

    // Never pop an enemy in front of the player's camera.
    if (spawnSpotVisible(x + 0.5, y + 0.5) || isWall(x, y)) {
      int bestX = x, bestY = y;
      float bestDist = -1;
      for (int cy = game->mapH - 2; cy >= 1; cy--) {
        for (int cx = game->mapW - 2; cx >= 1; cx--) {
          if (isWall(cx, cy)) continue;
          float sx = cx + 0.5;
          float sy = cy + 0.5;
          if (spawnSpotVisible(sx, sy)) continue;
          // Avoid spawning directly on top of another enemy.
          bool taken = false;
          for (int k = 0; k < i; k++) {
            float ex = game->enemies[k].x - sx;
            float ey = game->enemies[k].y - sy;
            if (ex * ex + ey * ey < 0.8 * 0.8) { taken = true; break; }
          }
          if (taken) continue;
          float d = (sx - game->playerX) * (sx - game->playerX) +
                    (sy - game->playerY) * (sy - game->playerY);
          if (d > bestDist) {
            bestDist = d;
            bestX = cx;
            bestY = cy;
          }
        }
      }
      x = bestX;
      y = bestY;
    }

    // Ensure the spawn cell is open.
    setWall(x, y, false);

    game->enemies[i].x = x + 0.5;
    game->enemies[i].y = y + 0.5;
    // Heavy enemy on every 5th round (+1 HP, capped at 5).
    int hp = enemyHealth;
    if (i == 0 && (game->currentRound % 5 == 0) && hp < 5) hp++;
    game->enemies[i].health = hp;
    game->enemies[i].active = true;
  }

  game->enemiesSpawned = true;
}

void beginRound(int roundNumber, bool delayFirstSpawn) {
  game->currentRound = roundNumber;
  game->killsThisRound = 0;
  game->roundWon = false;
  game->gameFinished = false;
  game->playerDead = false;
  game->endScreenVisible = false;

  buildMap(game->currentRound);

  game->playerX = 1.5;
  game->playerY = 1.5;
  game->playerDirection = 0.0;

  game->roundStartAt = millis();
  game->lastEnemyUpdate = millis();
  game->lastDamageAt = millis();
  game->lastFireAt = 0;
  game->weaponRaisedUntil = 0;
  game->lastFrameAt = 0;
  game->lastWeaponState = 255;
  buttonDownAt = 0;

  if (delayFirstSpawn) {
    game->enemiesSpawned = false;
    for (int i = 0; i < MAX_ENEMIES; i++) {
      game->enemies[i].active = false;
    }
  } else {
    spawnEnemies();
  }
}

void startGame() {
  gameResultPressPending = false;
  game->gameHealth = 100;
  game->armor = 50;
  game->hudAlertType = 0;
  game->hudAlertUntil = 0;
  beginRound(1, true);
}

// -------------------- Player and enemy movement --------------------

float castRay(float angle) {
  float rayX = game->playerX;
  float rayY = game->playerY;
  float rayDX = cos(angle);
  float rayDY = sin(angle);

  for (float distance = 0; distance < VIEW_DISTANCE; distance += 0.1) {
    rayX += rayDX * 0.1;
    rayY += rayDY * 0.1;

    if (rayX < 0 || rayX >= game->mapW || rayY < 0 || rayY >= game->mapH) {
      return VIEW_DISTANCE;
    }

    if (isWall((int)rayX, (int)rayY)) {
      return distance;
    }
  }

  return VIEW_DISTANCE;
}

bool canStandAt(float x, float y) {
  const float pad = 0.2;
  if (x - pad < 0 || x + pad >= game->mapW ||
      y - pad < 0 || y + pad >= game->mapH) {
    return false;
  }
  return !isWall((int)(x - pad), (int)(y - pad)) &&
         !isWall((int)(x + pad), (int)(y - pad)) &&
         !isWall((int)(x - pad), (int)(y + pad)) &&
         !isWall((int)(x + pad), (int)(y + pad));
}

void movePlayer() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);

  // Joystick Y turns.
  if (y < 350) game->playerDirection += 2.5;
  if (y > 650) game->playerDirection -= 2.5;

  if (game->playerDirection >= 360) game->playerDirection -= 360;
  if (game->playerDirection < 0) game->playerDirection += 360;

  // Joystick X walks forward and backward.
  float amount = 0;
  if (x < 350) amount = 0.10;
  if (x > 650) amount = -0.10;

  if (amount != 0) {
    float rad = degreesToRadians(game->playerDirection);
    float nextX = game->playerX + amount * cos(rad);
    float nextY = game->playerY + amount * sin(rad);

    // Check X and Y separately so the player slides smoothly along walls.
    if (canStandAt(nextX, game->playerY)) {
      game->playerX = nextX;
    }
    if (canStandAt(game->playerX, nextY)) {
      game->playerY = nextY;
    }
  }
}

// Build a distance field from the player's tile.
// Every open tile learns its shortest route to the player.
void buildNavigationMap() {
  int head = 0;
  int tail = 0;

  for (int y = 0; y < game->mapH; y++) {
    for (int x = 0; x < game->mapW; x++) {
      game->navigation[y][x] = 255;
    }
  }

  int playerTileX = (int)game->playerX;
  int playerTileY = (int)game->playerY;

  if (playerTileX < 1 || playerTileX >= game->mapW - 1 ||
      playerTileY < 1 || playerTileY >= game->mapH - 1) {
    return;
  }

  // Allocate the BFS queue only for the duration of pathfinding.
  uint8_t* navigationQueue = (uint8_t*)malloc((size_t)game->mapW * (size_t)game->mapH);
  if (!navigationQueue) return;

  game->navigation[playerTileY][playerTileX] = 0;
  navigationQueue[tail] = (uint8_t)(playerTileY * game->mapW + playerTileX);
  tail++;

  const int8_t stepX[4] = {1, -1, 0, 0};
  const int8_t stepY[4] = {0, 0, 1, -1};

  while (head < tail) {
    uint8_t cell = navigationQueue[head];
    head++;
    int x = cell % game->mapW;
    int y = cell / game->mapW;

    for (int direction = 0; direction < 4; direction++) {
      int nx = x + stepX[direction];
      int ny = y + stepY[direction];

      if (nx < 1 || nx >= game->mapW - 1 ||
          ny < 1 || ny >= game->mapH - 1) {
        continue;
      }

      if (isWall(nx, ny) || game->navigation[ny][nx] != 255) {
        continue;
      }

      game->navigation[ny][nx] = game->navigation[y][x] + 1;
      navigationQueue[tail] = (uint8_t)(ny * game->mapW + nx);
      tail++;
    }
  }

  free(navigationQueue);
}

bool hitsOtherEnemy(int enemyIndex, float x, float y, float minSep) {
  float minSepSq = minSep * minSep;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (i == enemyIndex || !game->enemies[i].active) continue;
    float dx = x - game->enemies[i].x;
    float dy = y - game->enemies[i].y;
    if (dx * dx + dy * dy < minSepSq) {
      return true;
    }
  }
  return false;
}

void moveEnemyTowardPlayer(Enemy& enemy, int enemyIndex) {
  int tileX = (int)enemy.x;
  int tileY = (int)enemy.y;

  if (tileX < 1 || tileX >= game->mapW - 1 ||
      tileY < 1 || tileY >= game->mapH - 1) {
    return;
  }

  int bestX = tileX;
  int bestY = tileY;
  int bestDistance = game->navigation[tileY][tileX];

  const int8_t stepX[4] = {1, -1, 0, 0};
  const int8_t stepY[4] = {0, 0, 1, -1};

  // Pick the neighboring open tile with the shortest route to the player.
  for (int direction = 0; direction < 4; direction++) {
    int nx = tileX + stepX[direction];
    int ny = tileY + stepY[direction];

    if (nx < 1 || nx >= game->mapW - 1 ||
        ny < 1 || ny >= game->mapH - 1) {
      continue;
    }

    if (isWall(nx, ny) || game->navigation[ny][nx] == 255) {
      continue;
    }

    if (bestDistance == 255 || game->navigation[ny][nx] < bestDistance) {
      bestDistance = game->navigation[ny][nx];
      bestX = nx;
      bestY = ny;
    }
  }

  if (bestX == tileX && bestY == tileY) return;

  float targetX = bestX + 0.5;
  float targetY = bestY + 0.5;
  float dx = targetX - enemy.x;
  float dy = targetY - enemy.y;
  float distance = sqrt(dx * dx + dy * dy);

  if (distance < 0.01) return;

  // Balanced chase speed across rounds.
  float speed = 0.065 + game->currentRound * 0.005;
  if (speed > 0.11) speed = 0.11;

  float moveX = (dx / distance) * speed;
  float moveY = (dy / distance) * speed;

  const float MIN_ENEMY_SEP = 0.65;

  float nextX = enemy.x + moveX;
  if (nextX > 0 && nextX < game->mapW &&
      !isWall((int)nextX, (int)enemy.y) &&
      !hitsOtherEnemy(enemyIndex, nextX, enemy.y, MIN_ENEMY_SEP)) {
    enemy.x = nextX;
  }

  float nextY = enemy.y + moveY;
  if (nextY > 0 && nextY < game->mapH &&
      !isWall((int)enemy.x, (int)nextY) &&
      !hitsOtherEnemy(enemyIndex, enemy.x, nextY, MIN_ENEMY_SEP)) {
    enemy.y = nextY;
  }
}

bool enemyCanReachPlayer(float enemyAngle, float enemyDistance) {
  float wallDistance = castRay(degreesToRadians(enemyAngle));
  return enemyDistance < wallDistance + 0.25;
}

void updateEnemies() {
  if (!game->enemiesSpawned) {
    if (millis() - game->roundStartAt >= FIRST_SPAWN_DELAY) {
      spawnEnemies();
    } else {
      return;
    }
  }

  if (millis() - game->lastEnemyUpdate < ENEMY_UPDATE_DELAY) return;
  game->lastEnemyUpdate = millis();

  buildNavigationMap();

  bool enemyCloseEnoughToAttack = false;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;

    float dx = game->enemies[i].x - game->playerX;
    float dy = game->enemies[i].y - game->playerY;
    float distance = sqrt(dx * dx + dy * dy);
    float angle = atan2(dy, dx) * 180.0 / PI;

    // Enemies attack when close and in line of sight (not behind a wall).
    if (distance < 1.1 && enemyCanReachPlayer(angle, distance)) {
      enemyCloseEnoughToAttack = true;
    } else {
      moveEnemyTowardPlayer(game->enemies[i], i);
    }
  }

  // Gently push apart any enemies that overlap (e.g. if squeezed in a corridor).
  const float MIN_ENEMY_SEP = 0.65;
  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;
    for (int j = i + 1; j < MAX_ENEMIES; j++) {
      if (!game->enemies[j].active) continue;
      float dx = game->enemies[j].x - game->enemies[i].x;
      float dy = game->enemies[j].y - game->enemies[i].y;
      float d = sqrt(dx * dx + dy * dy);
      if (d < MIN_ENEMY_SEP) {
        float push = (MIN_ENEMY_SEP - d) * 0.5;
        float nx = (d > 0.001) ? (dx / d) : 1.0;
        float ny = (d > 0.001) ? (dy / d) : 0.0;

        float ax = game->enemies[i].x - nx * push;
        float ay = game->enemies[i].y - ny * push;
        if (ax > 0 && ax < game->mapW && !isWall((int)ax, (int)game->enemies[i].y)) {
          game->enemies[i].x = ax;
        }
        if (ay > 0 && ay < game->mapH && !isWall((int)game->enemies[i].x, (int)ay)) {
          game->enemies[i].y = ay;
        }

        float bx = game->enemies[j].x + nx * push;
        float by = game->enemies[j].y + ny * push;
        if (bx > 0 && bx < game->mapW && !isWall((int)bx, (int)game->enemies[j].y)) {
          game->enemies[j].x = bx;
        }
        if (by > 0 && by < game->mapH && !isWall((int)game->enemies[j].x, (int)by)) {
          game->enemies[j].y = by;
        }
      }
    }
  }

  // Enemy attack: DOOM-style armor absorbs 50% of incoming damage.
  if (enemyCloseEnoughToAttack &&
      millis() - game->lastDamageAt >= DAMAGE_DELAY) {
    game->lastDamageAt = millis();

    int damage = 6 + game->currentRound;
    if (game->armor > 0) {
      int absorbed = damage / 2;
      if (absorbed > game->armor) absorbed = game->armor;
      game->armor -= absorbed;
      damage -= absorbed;
    }
    game->gameHealth -= damage;
    game->hudAlertType = 3; // damage
    game->hudAlertUntil = millis() + 450;
    playDamage();

    if (game->gameHealth <= 0) {
      game->gameHealth = 0;
      game->playerDead = true;
    }
  }
}

void fireWeapon() {
  if (game->roundWon || game->playerDead || game->gameFinished) return;
  if (millis() - game->lastFireAt < FIRE_DELAY) return;

  game->lastFireAt = millis();
  game->weaponRaisedUntil = millis() + 180;
  playShoot();

  const float AIM_TOLERANCE = 12.0;
  int target = -1;
  float nearestDistance = VIEW_DISTANCE;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    if (!game->enemies[i].active) continue;

    float dx = game->enemies[i].x - game->playerX;
    float dy = game->enemies[i].y - game->playerY;
    float distance = sqrt(dx * dx + dy * dy);
    float enemyAngle = atan2(dy, dx) * 180.0 / PI;
    float difference = enemyAngle - game->playerDirection;

    while (difference > 180) difference -= 360;
    while (difference < -180) difference += 360;

    if (fabs(difference) > AIM_TOLERANCE) continue;
    if (distance >= nearestDistance) continue;
    if (!enemyCanReachPlayer(enemyAngle, distance)) continue;

    target = i;
    nearestDistance = distance;
  }

  if (target >= 0) {
    game->enemies[target].health--;

    if (game->enemies[target].health <= 0) {
      game->enemies[target].active = false;
      game->killsThisRound++;
      playKill();
      // DOOM-style health & armor drop on kill (capped at 100).
      game->gameHealth += 10;
      if (game->gameHealth > 100) game->gameHealth = 100;
      game->armor += 10;
      if (game->armor > 100) game->armor = 100;
      game->hudAlertType = 2; // kill + pickup
      game->hudAlertUntil = millis() + 650;

      if (game->killsThisRound >= game->enemyCount) {
        game->roundWon = true;
        playWin();
        game->winMessageAt = millis();
        if (game->currentRound >= 10) {
          game->gameFinished = true;
        }
      }
    } else {
      game->hudAlertType = 1; // hit marker
      game->hudAlertUntil = millis() + 250;
      playHit();
    }
  }
}

// -------------------- Game graphics --------------------

// HD44780 LCD supports exactly 8 custom characters (slots 0..7):
//   0..2 = top-row partial wall heights (2, 4, 6 rows growing up from bottom)
//   3..5 = bottom-row partial wall heights (2, 4, 6 rows growing down from top)
//   6    = enemy silhouette
//   7    = weapon sprite (updated only when lowered/raised/flash changes)
// Built-in ' ' (0x20) = empty, 0xFF = full solid wall.
// Bold full-width 5x8 enemy sprite shared between slot 6 and weapon composite.
static const uint8_t ENEMY_CHAR[8] PROGMEM = {
  0x1B, 0x1F, 0x15, 0x1F, 0x1F, 0x0E, 0x1B, 0x11
};

void loadGameChars() {
  static const uint8_t CHARS[6][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F }, // 0: top wall 2
    { 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F, 0x1F, 0x1F }, // 1: top wall 4
    { 0x00, 0x00, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F }, // 2: top wall 6
    { 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 3: bottom wall 2
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00 }, // 4: bottom wall 4
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x00, 0x00 }  // 5: bottom wall 6
  };

  uint8_t buf[8];
  for (uint8_t slot = 0; slot < 6; slot++) {
    for (uint8_t r = 0; r < 8; r++) {
      buf[r] = pgm_read_byte(&CHARS[slot][r]);
    }
    lcd.createChar(slot, buf);
  }
  for (uint8_t r = 0; r < 8; r++) {
    buf[r] = pgm_read_byte(&ENEMY_CHAR[r]);
  }
  lcd.createChar(6, buf);
  game->lastWeaponState = 255;
}

int snapWallHeight(int h) {
  if (h <= 0) return 0;
  if (h <= 2) return 2;
  if (h <= 4) return 4;
  if (h <= 6) return 6;
  return 8;
}

void updateWeaponChar(int wallH, bool enemyBehind) {
  unsigned long now = millis();
  bool raised = now < game->weaponRaisedUntil;
  uint8_t state = 0; // lowered
  if (raised) {
    state = ((game->weaponRaisedUntil - now) > 110) ? 2 : 1; // flash or raised
  }

  // Snap to the exact same 0/2/4/6/8 wall heights as wallChar() so col 6 aligns cleanly.
  int snappedH = snapWallHeight(wallH);
  uint8_t key = (uint8_t)((state << 5) | (enemyBehind ? 0x10 : 0) | snappedH);
  if (key == game->lastWeaponState) return;
  game->lastWeaponState = key;

  // Centered triangle weapon.
  static const uint8_t WEAPON_FRAMES[3][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F }, // 0: lowered
    { 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 }, // 1: raised
    { 0x00, 0x04, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 }  // 2: raised + flash
  };

  uint8_t buf[8];
  for (uint8_t r = 0; r < 8; r++) {
    uint8_t bg = enemyBehind ? pgm_read_byte(&ENEMY_CHAR[r]) : ((r < snappedH) ? 0x1F : 0x00);
    uint8_t w = pgm_read_byte(&WEAPON_FRAMES[state][r]);
    uint8_t wBelow = (r < 7) ? pgm_read_byte(&WEAPON_FRAMES[state][r + 1]) : 0;
    // Clean 1px gap horizontally and above the weapon so it never merges into the wall.
    uint8_t halo = w | (w << 1) | (w >> 1) | wBelow;
    buf[r] = (uint8_t)(((bg & ~halo) | w) & 0x1F);
  }
  lcd.createChar(7, buf);
}

uint8_t wallChar(int h, bool isTopRow) {
  if (h <= 0) return ' ';
  if (h >= 7) return 0xFF;
  if (h <= 2) return isTopRow ? 0 : 3;
  if (h <= 4) return isTopRow ? 1 : 4;
  return isTopRow ? 2 : 5;
}

void renderHud() {
  char buf[5];
  bool alertActive = (millis() < game->hudAlertUntil);

  // Top-right 4 chars (cols 12..15): Health, or briefly Armor on damage/kill.
  if (alertActive && (game->hudAlertType == 2 || game->hudAlertType == 3)) {
    snprintf_P(buf, sizeof(buf), PSTR("A%3d"), (int)game->armor);
  } else {
    snprintf_P(buf, sizeof(buf), PSTR("H%3d"), (int)game->gameHealth);
  }
  lcd.setCursor(12, 0);
  lcd.print(buf);

  // Bottom-right 4 chars (cols 12..15): Countdown, hit/kill alert, or Kills.
  if (!game->enemiesSpawned) {
    int secondsLeft = 5 - (int)((millis() - game->roundStartAt) / 1000);
    if (secondsLeft < 0) secondsLeft = 0;
    snprintf_P(buf, sizeof(buf), PSTR(" %ds "), secondsLeft);
  } else if (alertActive && game->hudAlertType == 1) {
    strcpy_P(buf, PSTR("HIT!"));
  } else if (alertActive && game->hudAlertType == 3) {
    strcpy_P(buf, PSTR("OW! "));
  } else {
    snprintf_P(buf, sizeof(buf), PSTR("K%3d"), (int)game->killsThisRound);
  }
  lcd.setCursor(12, 1);
  lcd.print(buf);
}

void renderGame() {
  if (game->roundWon || game->playerDead || game->gameFinished) {
    if (!game->endScreenVisible) {
      lcd.clear();
      if (game->playerDead) {
        printLine_P(0, PSTR("YOU LOSE!"));
        printLine_P(1, PSTR("Click=again"));
      } else if (game->gameFinished) {
        printLine_P(0, PSTR("GAME COMPLETE"));
        printLine_P(1, PSTR("Click=again"));
      } else {
        char line[17];
        snprintf_P(line, sizeof(line), PSTR("ROUND %u WIN!"), (unsigned)game->currentRound);
        printLine(0, line);
        printLine_P(1, PSTR("Click=next"));
      }
      game->endScreenVisible = true;
    }
    return;
  }

  if (game->lastWeaponState == 255) {
    loadGameChars();
  }

  const int WEAPON_COL = GAME_COLS / 2;
  uint8_t topRow[GAME_COLS];
  uint8_t botRow[GAME_COLS];
  int weaponWallH = 0;

  for (int col = 0; col < GAME_COLS; col++) {
    // Cast ray at exact column center.
    float angleOffset = -FOV * 0.5 + (col + 0.5) * (FOV / GAME_COLS);
    float rawDistance = castRay(degreesToRadians(game->playerDirection + angleOffset));

    int h = 0;
    if (rawDistance < VIEW_DISTANCE) {
      float distance = rawDistance * cos(degreesToRadians(angleOffset));
      if (distance < 0.05) distance = 0.05;
      h = (int)(6.0 / (distance + 0.15));
      if (h < 1) h = 1; // Never let a wall within VIEW_DISTANCE vanish.
      if (h > 8) h = 8;
    }

    if (col == WEAPON_COL) {
      weaponWallH = h;
    }

    topRow[col] = wallChar(h, true);
    botRow[col] = wallChar(h, false);
  }

  bool enemyAtWeapon = false;

  if (game->enemiesSpawned) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
      if (!game->enemies[i].active) continue;

      float dx = game->enemies[i].x - game->playerX;
      float dy = game->enemies[i].y - game->playerY;
      float distance = sqrt(dx * dx + dy * dy);
      float enemyAngle = atan2(dy, dx) * 180.0 / PI;
      float relative = enemyAngle - game->playerDirection;

      while (relative > 180) relative -= 360;
      while (relative < -180) relative += 360;

      if (fabs(relative) >= FOV / 2 || distance >= VIEW_DISTANCE) {
        continue;
      }

      int col = (int)((relative + FOV / 2) * GAME_COLS / FOV);
      if (col < 0 || col >= GAME_COLS) continue;

      // Cast directly to the enemy's angle so a nearby pillar in the same 5-deg column
      // can never make a visible enemy disappear.
      if (distance < castRay(degreesToRadians(enemyAngle)) + 0.45) {
        botRow[col] = 6;
        if (col == WEAPON_COL) {
          enemyAtWeapon = true;
        }
      }
    }
  }

  updateWeaponChar(weaponWallH, enemyAtWeapon);

  // Draw centered triangle weapon (with enemy composited behind it if present).
  botRow[WEAPON_COL] = 7;

  lcd.setCursor(0, 0);
  for (int col = 0; col < GAME_COLS; col++) {
    lcd.write(topRow[col]);
  }
  lcd.setCursor(0, 1);
  for (int col = 0; col < GAME_COLS; col++) {
    lcd.write(botRow[col]);
  }

  renderHud();
}

// -------------------- Game input and flow --------------------

void updateGame(bool pressed) {
  if (!game) return;
  if (game->roundWon) {
    if (pressed) {
      // Wait for release so a held button can still trigger menu exit.
      gameResultPressPending = true;
    } else if (gameResultPressPending && buttonReleasedEvent && !buttonHoldTriggered) {
      gameResultPressPending = false;
      if (game->currentRound < 10) {
        beginRound(game->currentRound + 1, false);
      } else {
        startGame();
      }
    }
  } else if (buttonReleasedEvent && !buttonHoldTriggered) {
    if (game->gameFinished || game->playerDead) {
      startGame();
    } else {
      fireWeapon();
    }
  }

  unsigned long now = millis();
  if (game->lastFrameAt != 0 && now - game->lastFrameAt < FRAME_INTERVAL) {
    return;
  }
  game->lastFrameAt = now;

  if (!game->roundWon && !game->playerDead && !game->gameFinished) {
    movePlayer();
    updateEnemies();
  }

  renderGame();
}

// -------------------- Snake --------------------

void placeSnakeFood() {
  uint8_t start = (uint8_t)((millis() / SNAKE_STEP_DELAY + snakeLength * 7) % SNAKE_MAX_CELLS);
  for (uint8_t offset = 0; offset < SNAKE_MAX_CELLS; offset++) {
    uint8_t candidate = (uint8_t)((start + offset) % SNAKE_MAX_CELLS);
    bool occupied = false;
    for (uint8_t i = 0; i < snakeLength; i++) {
      if (snakeBody[i] == candidate) {
        occupied = true;
        break;
      }
    }
    if (!occupied) {
      snakeFood = candidate;
      return;
    }
  }
  snakeGameOver = true;
}

void renderSnake() {
  char top[17];
  char bottom[17];
  for (uint8_t i = 0; i < 16; i++) {
    top[i] = ' ';
    bottom[i] = ' ';
  }
  top[16] = '\0';
  bottom[16] = '\0';

  if (snakeGameOver) {
    if (snakeLength == SNAKE_MAX_CELLS) {
      printLine_P(0, PSTR("Snake complete!"));
      printLine_P(1, PSTR("Click: restart"));
    } else {
      printLine_P(0, PSTR("Snake game over"));
      printLine_P(1, PSTR("Click: restart"));
    }
    return;
  }

  top[snakeFood % 16] = (snakeFood < 16) ? '*' : top[snakeFood % 16];
  bottom[snakeFood % 16] = (snakeFood >= 16) ? '*' : bottom[snakeFood % 16];

  for (int i = snakeLength - 1; i >= 0; i--) {
    uint8_t cell = snakeBody[i];
    char value = 'o';
    if (cell < 16) top[cell] = value;
    else bottom[cell - 16] = value;
  }

  printLine(0, top);
  printLine(1, bottom);
}

void startSnake() {
  snakeActive = true;
  snakeGameOver = false;
  snakeLength = 3;
  snakeDirection = 0;
  snakeBody[0] = 7;
  snakeBody[1] = 6;
  snakeBody[2] = 5;
  snakeLastStep = millis();
  placeSnakeFood();
  renderSnake();
}

void updateSnakeDirection() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);
  int8_t next = -1;

  // On this joystick the physical horizontal axis is read on JOY_Y,
  // and the physical vertical axis is read on JOY_X.
  if (y < 350) next = 0;       // physical right
  else if (x > 650) next = 1;  // physical down
  else if (y > 650) next = 2;  // physical left
  else if (x < 350) next = 3;  // physical up

  if (next >= 0 && ((next + 2) % 4) != snakeDirection) {
    snakeDirection = (uint8_t)next;
  }
}

void stepSnake() {
  uint8_t head = snakeBody[0];
  uint8_t x = head % 16;
  uint8_t y = head / 16;

  if (snakeDirection == 0) x = (uint8_t)((x + 1) % 16);
  else if (snakeDirection == 1) y = (uint8_t)((y + 1) % 2);
  else if (snakeDirection == 2) x = (uint8_t)((x + 15) % 16);
  else y = (uint8_t)((y + 1) % 2);

  uint8_t newHead = (uint8_t)(y * 16 + x);
  bool growing = newHead == snakeFood;
  uint8_t collisionLimit = growing ? snakeLength : (snakeLength - 1);

  for (uint8_t i = 0; i < collisionLimit; i++) {
    if (snakeBody[i] == newHead) {
      snakeGameOver = true;
      return;
    }
  }

  if (growing && snakeLength < SNAKE_MAX_CELLS) snakeLength++;
  for (int i = snakeLength - 1; i > 0; i--) snakeBody[i] = snakeBody[i - 1];
  snakeBody[0] = newHead;

  if (growing) {
    if (snakeLength == SNAKE_MAX_CELLS) snakeGameOver = true;
    else placeSnakeFood();
  }
}

void updateSnake() {
  if (!snakeActive) return;

  if (snakeGameOver) {
    if (buttonReleasedEvent && !buttonHoldTriggered) startSnake();
    renderSnake();
    return;
  }

  updateSnakeDirection();
  if (millis() - snakeLastStep >= SNAKE_STEP_DELAY) {
    snakeLastStep = millis();
    stepSnake();
  }
  renderSnake();
}

// -------------------- Main sketch --------------------

void playTone(unsigned int freq, unsigned long duration) {
  if (soundOn) tone(BUZZER_PIN, freq, duration);
}
void playShoot()  { playTone(1400, 40); }
void playHit()    { playTone(700, 80); }
void playKill()   { playTone(1000, 150); }
void playDamage() { playTone(200, 150); }
void playWin()    { playTone(880, 300); }

void stopSong() {
  songPlaying = false;
  noTone(BUZZER_PIN);
}

void startSong() {
  songPlaying = true;
  songNote = 0;
  noteEndAt = 0;
}

void drawSoundsScreen() {
  char line[17];
  if (songPlaying) {
    snprintf(line, sizeof(line), "%s", SONG_SHORT_NAMES[songIndex]);
  } else if (soundNameVisible) {
    snprintf(line, sizeof(line), "> %s", SONG_SHORT_NAMES[songIndex]);
  } else {
    snprintf(line, sizeof(line), "> ");
  }
  printLine(0, line);
  printLine_P(1, songPlaying ? PSTR("Playing...") : PSTR("Push to play"));
}

void updateSongPlayback() {
  if (!songPlaying) return;
  if (millis() < noteEndAt) return;
  const Song& s = SONGS[songIndex];
  if (songNote >= s.count) {
    stopSong();
    return;
  }
  uint16_t freq = pgm_read_word(&s.notes[songNote * 2]);
  uint16_t dur = pgm_read_word(&s.notes[songNote * 2 + 1]);
  tone(BUZZER_PIN, freq, dur);
  noteEndAt = millis() + dur + 40;
  songNote++;
}

// Up or right = next song, down or left = previous. Repeats when held.
void updateSoundsScreen() {
  int direction = menuClockJoystickStep();
  int next = (int)songIndex + direction;

  if (next >= 0 && next < SONG_COUNT && next != songIndex) {
    stopSong();
    songIndex = (uint8_t)next;
    soundNameVisible = true;
    soundLastBlink = millis();
    drawSoundsScreen();
  }

  if (millis() - soundLastBlink >= 500) {
    soundLastBlink = millis();
    soundNameVisible = !soundNameVisible;
    drawSoundsScreen();
  }
}

void updateClockScreen() {
  SimpleClock::Time current = clock.now();
  if (current.minute == lastClockMinute) return;

  lastClockMinute = current.minute;

  char line[6];
  snprintf(line, sizeof(line), "%02u:%02u",
           (unsigned)current.hour, (unsigned)current.minute);
  printLine_P(0, PSTR("Clock"));
  printLine(1, line);
}

void openGameItem() {
  inGameMenu = false;
  gameMenuPressPending = false;
  unloadAllApps();

  if (gameMenuSelected == 0) {
    game = new GameState();
    if (!game) {
      showMenu();
      return;
    }
    startGame();
    printLine_P(0, PSTR("Game loading"));
    printLine_P(1, PSTR("Enemies in 5s"));
  } else {
    startSnake();
  }
}

// -------------------- Light meter --------------------
const uint8_t LIGHT_PIN_A = A2;
const uint8_t LIGHT_PIN_B = A3;
unsigned long lastLightAt = 0;

void updateLightMeter() {
  if (millis() - lastLightAt < 300) return;
  lastLightAt = millis();

  int a = map(analogRead(LIGHT_PIN_A), 0, 1023, 0, 100);
  int b = map(analogRead(LIGHT_PIN_B), 0, 1023, 0, 100);
  int average = (a + b) / 2;

  const char* label = "Bright";
  if (average < 25) label = "Dark";
  else if (average < 60) label = "Dim";

  char line[17];
  printLine_P(0, PSTR("Light meter"));
  snprintf(line, sizeof(line), "Avg %d%% %s", average, label);
  printLine(1, line);
}

void openItem() {
  inMenu = false;
  unloadAllApps();

  if (selected == 0) {
    dist = new DistanceState();
    if (!dist) {
      showMenu();
      return;
    }
    printLine_P(0, PSTR("Distance:"));
    printLine_P(1, PSTR("Measuring..."));
  } else if (selected == 1) {
    lastLightAt = 0;
    printLine_P(0, PSTR("Light meter"));
    printLine_P(1, PSTR("Reading..."));
  } else if (selected == 2) {
    songIndex = 0;
    soundNameVisible = true;
    soundLastBlink = millis();
    stopSong();
    drawSoundsScreen();
  } else if (selected == 3) {
    showGameMenu();
  } else if (selected == 4) {
    clockSelected = 0;
    showClockMenu();
  } else {
    char buf[17];
    const char* ptr = (const char*)pgm_read_ptr(&MENU_ITEMS[selected]);
    strncpy_P(buf, ptr, 16);
    buf[16] = '\0';
    printLine(0, buf);
    printLine_P(1, PSTR("Coming soon"));
  }
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  lcd.begin(16, 2);
  clock.begin();
  showMenu();
}

void loop() {
  bool pressed = buttonPressed();

  if (pressed) {
    buttonDownAt = millis();
    buttonHoldTriggered = false;
  }
  if (buttonState == HIGH) {
    buttonDownAt = 0;
  }

  if (inMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      buttonHoldTriggered = true;
      mainMenuPressPending = false;
      return;
    }

    if (pressed) {
      mainMenuPressPending = true;
    } else if (buttonReleasedEvent && mainMenuPressPending && !buttonHoldTriggered) {
      mainMenuPressPending = false;
      openItem();
    } else {
      updateMenu();
    }
    return;
  }

  if (inGameMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      buttonHoldTriggered = true;
      gameMenuPressPending = false;
      showMenu();
      return;
    }

    if (pressed) {
      gameMenuPressPending = true;
    } else if (buttonReleasedEvent && gameMenuPressPending && !buttonHoldTriggered) {
      gameMenuPressPending = false;
      openGameItem();
    } else {
      updateGameMenu();
    }
    return;
  }

  if (inClockMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      buttonHoldTriggered = true;
      clockMenuPressPending = false;
      showMenu();
      return;
    }

    if (pressed) {
      clockMenuPressPending = true;
    } else if (clockMenuPressPending && buttonReleasedEvent && !buttonHoldTriggered) {
      clockMenuPressPending = false;
      openClockItem();
    } else {
      updateClockMenu();
    }
    return;
  }

  if (buttonState == LOW && buttonDownAt != 0 &&
      millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
    buttonHoldTriggered = true;
    gameResultPressPending = false;
    clockToolPressPending = false;
    soundPressPending = false;
    mainMenuPressPending = false;
    if (selected == 3) {
      unloadAllApps();
      showGameMenu();
    } else if (selected == 4) {
      showClockMenu();
    } else {
      showMenu();
    }
    return;
  }

  if (selected == 2) {
    if (pressed) {
      soundPressPending = true;
    } else if (buttonReleasedEvent && soundPressPending && !buttonHoldTriggered) {
      soundPressPending = false;
      if (songPlaying) stopSong();
      else startSong();
      drawSoundsScreen();
    }
    updateSoundsScreen();
    updateSongPlayback();
    drawSoundsScreen();
    return;
  }

  if (selected == 1) {
    updateLightMeter();
    return;
  }

  if (selected == 0) {
    updateDistance();
  } else if (selected == 3) {
    if (snakeActive) updateSnake();
    else updateGame(pressed);
  } else if (selected == 4) {
    updateClockTool(pressed);
  }
}
