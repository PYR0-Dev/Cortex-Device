#include <LiquidCrystal.h>
#include <avr/pgmspace.h>
#include <EEPROM.h>
#include <math.h>
#include <string.h>
#include <new.h>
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
const char menu_3[] PROGMEM = "Games";
const char menu_4[] PROGMEM = "Clock";

const char* const MENU_ITEMS[] PROGMEM = {
  menu_0, menu_1, menu_2, menu_3, menu_4
};
const uint8_t MENU_COUNT = 5;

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
const char game_menu_2[] PROGMEM = "Reaction";
const char game_menu_3[] PROGMEM = "Jump";
const char game_menu_4[] PROGMEM = "Dice";
const char* const GAME_MENU_ITEMS[] PROGMEM = {
  game_menu_0, game_menu_1, game_menu_2, game_menu_3, game_menu_4
};
const uint8_t GAME_MENU_COUNT = 5;

// Persistent UI/input state (always needed)
uint8_t selected = 0;
bool inMenu = true;
bool inGameMenu = false;
uint8_t gameMenuSelected = 0;
bool gameMenuNameVisible = true;
unsigned long gameMenuLastBlink = 0;
bool lastRawButton = HIGH;
bool buttonState = HIGH;
const uint8_t BUZZER_PIN = 5;
unsigned long lastBeepAt = 0;
// Non-blocking multi-note SFX sequencer state (zero delay(), priority-aware)
const uint8_t SFX_MAX_STEPS = 4;
uint16_t sfxFreqs[SFX_MAX_STEPS];
uint16_t sfxDurs[SFX_MAX_STEPS];
uint8_t sfxCount = 0;
uint8_t sfxIndex = 0;
uint8_t sfxPriority = 0;
unsigned long sfxNextAt = 0;

void playTone(unsigned int freq, unsigned long duration);
void playShoot();
void playHit();
void playKill();
void playDamage();
void playWin();
void playDeath();
void updateSfx();
float castRay(float angle);
void updateClockScreen();
SimpleClock clock;
uint8_t lastClockMinute = 255;

// ---------------------------------------------------------------------------
// Unified click model (used everywhere):
//   A "click" is a press FOLLOWED BY a release within BUTTON_HOLD_TO_EXIT.
//   A press alone never triggers an action; holding always exits to the
//   parent menu and its release is swallowed (never counts as a click).
// ---------------------------------------------------------------------------
bool clickPending = false;
bool clicked = false;

// Bit-exact 1-byte-per-note song compression: high nibble = note index, low nibble = duration index
const uint16_t NOTE_FREQS[] PROGMEM = { 262, 294, 330, 349, 370, 392, 440, 494, 523, 587, 659, 698, 784 };
const uint16_t NOTE_DURS[] PROGMEM  = { 150, 250, 300, 450, 500, 600, 900, 1000, 1200 };

const uint8_t HAPPY_BIRTHDAY_N[] PROGMEM = { 0x51, 0x51, 0x64, 0x54, 0x84, 0x77, 0x51, 0x51, 0x64, 0x54, 0x94, 0x87, 0x51, 0x51, 0xC4, 0xA4, 0x84, 0x74, 0x67, 0xB1, 0xB1, 0xA4, 0x84, 0x94, 0x87 };
const uint8_t XMAS_N[] PROGMEM           = { 0x12, 0x52, 0x52, 0x62, 0x52, 0x42, 0x22, 0x22, 0x62, 0x62, 0x72, 0x62, 0x52, 0x42, 0x12, 0x12, 0x22, 0x62, 0x42, 0x55 };
const uint8_t ODE_N[] PROGMEM            = { 0x22, 0x22, 0x32, 0x52, 0x52, 0x32, 0x22, 0x12, 0x02, 0x02, 0x12, 0x22, 0x22, 0x12, 0x15 };
const uint8_t TWINKLE_N[] PROGMEM        = { 0x02, 0x02, 0x52, 0x52, 0x62, 0x62, 0x55, 0x32, 0x32, 0x22, 0x22, 0x12, 0x12, 0x05 };
const uint8_t JINGLE_N[] PROGMEM         = { 0x22, 0x22, 0x25, 0x22, 0x22, 0x25, 0x22, 0x52, 0x02, 0x12, 0x28 };
const uint8_t MARY_N[] PROGMEM           = { 0x22, 0x12, 0x02, 0x12, 0x22, 0x22, 0x25, 0x12, 0x12, 0x15, 0x22, 0x52, 0x55, 0x22, 0x12, 0x02, 0x12, 0x22, 0x22, 0x22, 0x22, 0x12, 0x12, 0x22, 0x12, 0x06 };
const uint8_t ROW_N[] PROGMEM            = { 0x02, 0x02, 0x05, 0x12, 0x25, 0x22, 0x12, 0x22, 0x32, 0x56, 0x82, 0x82, 0x83, 0x50, 0x52, 0x22, 0x22, 0x05, 0x52, 0x52, 0x53, 0x20, 0x22, 0x12, 0x12, 0x05 };
const uint8_t LONDON_N[] PROGMEM         = { 0x52, 0x62, 0x52, 0x32, 0x22, 0x32, 0x55, 0x12, 0x22, 0x35, 0x22, 0x32, 0x55, 0x52, 0x62, 0x52, 0x32, 0x22, 0x32, 0x55, 0x12, 0x52, 0x22, 0x32, 0x52, 0x12, 0x05 };

struct Song {
  const uint8_t* notes;
  uint8_t count;
};
const Song SONGS[] = {
  { HAPPY_BIRTHDAY_N, 25 },
  { XMAS_N, 20 },
  { ODE_N, 15 },
  { TWINKLE_N, 14 },
  { JINGLE_N, 11 },
  { MARY_N, 26 },
  { ROW_N, 26 },
  { LONDON_N, 27 }
};
const uint8_t SONG_COUNT = 8;
const char song_name_0[] PROGMEM = "HBday";
const char song_name_1[] PROGMEM = "Xmas";
const char song_name_2[] PROGMEM = "Ode";
const char song_name_3[] PROGMEM = "Twinkle";
const char song_name_4[] PROGMEM = "Jingle";
const char song_name_5[] PROGMEM = "Mary";
const char song_name_6[] PROGMEM = "Row";
const char song_name_7[] PROGMEM = "London";
const char* const SONG_SHORT_NAMES[] PROGMEM = {
  song_name_0, song_name_1, song_name_2, song_name_3,
  song_name_4, song_name_5, song_name_6, song_name_7
};
uint8_t songIndex = 0;
bool songPlaying = false;
bool soundNameVisible = true;
bool soundsDirty = true;
unsigned long soundLastBlink = 0;
uint8_t songNote = 0;
unsigned long noteEndAt = 0;
unsigned long rawChangedAt = 0;
unsigned long buttonDownAt = 0;
bool buttonReleasedEvent = false;

const unsigned long BUTTON_HOLD_TO_EXIT = 1000;

// -------------------- Dynamic App States --------------------

struct MenuState {
  bool nameVisible = true;
  unsigned long lastBlink = 0;
};

uint8_t clockSelected = 0;
bool inClockMenu = false;
bool clockMenuNameVisible = true;
unsigned long clockMenuLastBlink = 0;
uint8_t clockMode = 0;

unsigned long timerSeconds = 60;
unsigned long timerLastTick = 0;
bool timerRunning = false;
int8_t timerAdjustHeldDirection = 0;
unsigned long lastTimerShownSeconds = 0xFFFFFFFFUL;
int8_t lastTimerShownRunning = -1;

unsigned long stopwatchStartedAt = 0;
unsigned long stopwatchElapsedMillis = 0;
bool stopwatchRunning = false;
bool stopwatchDirty = true;
unsigned long lastStopwatchDrawAt = 0;

uint8_t alarmHour = 0;
uint8_t alarmMinute = 0;
bool alarmEnabled = false;
bool alarmTriggered = false;
bool alarmInitialized = false;
bool alarmRinging = false;
unsigned long alarmStartedAt = 0;
unsigned long alarmBeepAt = 0;
uint8_t clockToneIndex = 0;
uint8_t lastAlarmShownHour = 255;
uint8_t lastAlarmShownMinute = 255;
int8_t lastAlarmShownEnabled = -1;
uint8_t lastToneShownIndex = 255;

struct DistanceState {
  uint16_t readings[5];
  uint8_t sampleCount = 0;
  unsigned long lastSample = 0;
};

// Game map can grow to 19 by 13.
const int MAX_MAP_W = 19;
const int MAX_MAP_H = 13;
const int GAME_COLS = 12;
const float FOV = 60.0;
const float VIEW_DISTANCE = 8.0;
const int MAX_ENEMIES = 8;

const unsigned long FIRST_SPAWN_DELAY = 5000;
const unsigned long ENEMY_UPDATE_DELAY = 100;  // small, frequent steps
const unsigned long DAMAGE_DELAY = 750;
const unsigned long FIRE_DELAY = 190;
const unsigned long FRAME_INTERVAL = 50; // ~20 FPS with DDA raycaster

struct Enemy {
  float x;
  float y;
  int8_t health;
  uint8_t flashFrames;
  bool active;
  uint8_t goalX;  // tile the enemy is walking to
  uint8_t goalY;
};

struct GameState {
  uint8_t gameMap[(MAX_MAP_W * MAX_MAP_H + 7) / 8];
  uint8_t mapW = 11;
  uint8_t mapH = 9;

  uint8_t navigation[MAX_MAP_H][MAX_MAP_W];
  uint8_t navigationQueue[MAX_MAP_W * MAX_MAP_H];

  float playerX = 1.5;
  float playerY = 1.5;
  float playerDirection = 0.0;

  Enemy enemies[MAX_ENEMIES];

  uint8_t currentRound = 1;
  uint8_t enemyCount = 0;
  uint8_t killsThisRound = 0;
  int8_t gameHealth = 100;
  int8_t armor = 50;
  uint8_t streak = 0;

  bool enemiesSpawned = false;
  bool roundWon = false;
  bool gameFinished = false;
  bool playerDead = false;
  bool endScreenVisible = false;
  bool aimLocked = false;
  uint8_t lastWeaponState = 255;
  uint8_t hudAlertType = 0; // 0=none, 1=hit, 2=kill, 3=damage, 4=streak

  unsigned long roundStartAt = 0;
  unsigned long lastEnemyUpdate = 0;
  unsigned long lastDamageAt = 0;
  unsigned long lastFireAt = 0;
  unsigned long weaponRaisedUntil = 0;
  unsigned long lastFrameAt = 0;
  unsigned long hudAlertUntil = 0;
  unsigned long streakUntil = 0;
};

MenuState* menu = nullptr;
DistanceState* dist = nullptr;
GameState* game = nullptr;

// Only one of menu / distance / game is ever in use, so they share one block of
// RAM. This drops new/delete's memory manager and frees program space.
static uint8_t appMemory[sizeof(GameState)];

const uint8_t SNAKE_MAX_CELLS = 32;
uint8_t snakeBody[SNAKE_MAX_CELLS];
uint8_t snakeLength = 0;
uint8_t snakeDirection = 0; // 0=right, 1=down, 2=left, 3=up
uint8_t snakeFood = 0;
bool snakeActive = false;
bool snakeGameOver = false;
bool snakeDirty = true;
unsigned long snakeLastStep = 0;
const unsigned long SNAKE_STEP_DELAY = 350;

// -------------------- Persistent high scores (EEPROM) --------------------
// Layout: [0]=magic 0x5A, [1..2]=reactionBest (uint16), [3..4]=jumpBest, [5]=snakeBestLength
const uint8_t EEPROM_MAGIC = 0x5A;
uint16_t reactionBest = 0;   // 0 = no score yet
uint16_t jumpBest = 0;
uint8_t snakeBestLength = 0;

void saveHighScores() {
  EEPROM.update(0, EEPROM_MAGIC);
  EEPROM.put(1, reactionBest);
  EEPROM.put(3, jumpBest);
  EEPROM.put(5, snakeBestLength);
}

void loadHighScores() {
  if (EEPROM.read(0) != EEPROM_MAGIC) return;
  EEPROM.get(1, reactionBest);
  EEPROM.get(3, jumpBest);
  EEPROM.get(5, snakeBestLength);
}

void unloadAllApps() {
  menu = nullptr;
  dist = nullptr;
  game = nullptr;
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

void padRow(int printed) {
  while (printed++ < 16) lcd.print(' ');
}

void print2Digit(uint8_t v) {
  lcd.print((char)('0' + (v / 10) % 10));
  lcd.print((char)('0' + (v % 10)));
}

void print3Right(int v) {
  if (v < 100) lcd.print(' ');
  if (v < 10) lcd.print(' ');
  lcd.print(v);
}

void drawMenuItem_P(const char* const* items, uint8_t index, bool visible) {
  lcd.setCursor(2, 0);
  int length = 0;
  if (visible) {
    char buf[15];
    const char* ptr = (const char*)pgm_read_ptr(&items[index]);
    strncpy_P(buf, ptr, 14);
    buf[14] = '\0';
    length = lcd.print(buf);
  }
  while (length++ < 14) lcd.print(' ');
}

void drawMenuName() {
  drawMenuItem_P(MENU_ITEMS, selected, menu && menu->nameVisible);
}

void showMenu() {
  noTone(BUZZER_PIN);
  sfxCount = 0;
  sfxIndex = 0;
  sfxPriority = 0;
  if (!menu) {
    unloadAllApps();
    menu = new (appMemory) MenuState();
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

  printLine_P(1, PSTR("Push to open"));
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

// Main Menu, Clock Menu, Game Menu, Sounds, and Tone use this polarity.
int menuClockJoystickStep() {
  int x = analogRead(JOY_X);
  int y = analogRead(JOY_Y);
  int8_t rawDirection = 0;

  if (y < 250 || x > 750) rawDirection = 1;
  else if (y > 750 || x < 250) rawDirection = -1;

  static int8_t lastRawDirection = 0;
  static int8_t stableDirection = 0;
  static unsigned long rawChangedAt = 0;
  static unsigned long nextMoveAt = 0;
  unsigned long now = millis();

  if (rawDirection != lastRawDirection) {
    lastRawDirection = rawDirection;
    rawChangedAt = now;
  }

  if (now - rawChangedAt < 60) return 0;

  if (stableDirection != rawDirection) {
    stableDirection = rawDirection;
    if (stableDirection == 0) return 0;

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

void updateMenu() {
  if (!menu) return;
  int next = (int)selected + menuClockJoystickStep();

  if (next >= 0 && next < MENU_COUNT && next != selected) {
    selected = (uint8_t)next;
    menu->nameVisible = true;
    menu->lastBlink = millis();
    drawMenuName();
  }

  if (millis() - menu->lastBlink >= 500) {
    menu->lastBlink = millis();
    menu->nameVisible = !menu->nameVisible;
    drawMenuName();
  }
}

void drawClockMenuName() {
  drawMenuItem_P(CLOCK_MENU_ITEMS, clockSelected, clockMenuNameVisible);
}

void showClockMenu() {
  inMenu = false;
  inClockMenu = true;
  clockMenuNameVisible = true;
  clockMenuLastBlink = millis();
  buttonDownAt = 0;

  printLine_P(0, PSTR(">"));
  drawClockMenuName();
  printLine_P(1, PSTR("Push to open"));
}

void updateClockMenu() {
  int next = (int)clockSelected + menuClockJoystickStep();

  if (next >= 0 && next < CLOCK_MENU_COUNT && next != clockSelected) {
    clockSelected = (uint8_t)next;
    clockMenuNameVisible = true;
    clockMenuLastBlink = millis();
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
  drawMenuItem_P(GAME_MENU_ITEMS, gameMenuSelected, gameMenuNameVisible);
}

void showGameMenu() {
  inMenu = false;
  inClockMenu = false;
  inGameMenu = true;
  gameMenuSelected = 0;
  gameMenuNameVisible = true;
  gameMenuLastBlink = millis();
  buttonDownAt = 0;
  printLine_P(0, PSTR(">"));
  drawGameMenuName();
  printLine_P(1, PSTR("Push to open"));
}

void updateGameMenu() {
  int next = (int)gameMenuSelected + menuClockJoystickStep();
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

const uint16_t CLOCK_TONE_FREQUENCIES[] PROGMEM = {880, 1200, 1600};
const uint8_t CLOCK_TONE_COUNT = 3;

void playClockAlert() {
  tone(BUZZER_PIN, pgm_read_word(&CLOCK_TONE_FREQUENCIES[clockToneIndex]), 900);
}

// Timer adjustment: physical up/right increases, physical down/left decreases.
// Each movement changes exactly 10 seconds. The joystick must return to its
// neutral position before another movement is accepted.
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
  if (timerSeconds == lastTimerShownSeconds &&
      (int8_t)timerRunning == lastTimerShownRunning) {
    return;
  }
  lastTimerShownSeconds = timerSeconds;
  lastTimerShownRunning = (int8_t)timerRunning;

  lcd.setCursor(0, 0);
  int n = lcd.print(F("TIMER "));
  print2Digit((uint8_t)(timerSeconds / 60));
  lcd.print(':');
  print2Digit((uint8_t)(timerSeconds % 60));
  padRow(n + 5);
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
  stopwatchDirty = false;
  lastStopwatchDrawAt = millis();
}

void updateStopwatch() {
  if (stopwatchDirty || (stopwatchRunning && millis() - lastStopwatchDrawAt >= 50)) {
    drawStopwatchScreen();
  }
}

void drawAlarmScreen() {
  if (alarmHour == lastAlarmShownHour &&
      alarmMinute == lastAlarmShownMinute &&
      (int8_t)alarmEnabled == lastAlarmShownEnabled) {
    return;
  }
  lastAlarmShownHour = alarmHour;
  lastAlarmShownMinute = alarmMinute;
  lastAlarmShownEnabled = (int8_t)alarmEnabled;

  lcd.setCursor(0, 0);
  int n = lcd.print(F("ALARM "));
  print2Digit(alarmHour);
  lcd.print(':');
  print2Digit(alarmMinute);
  padRow(n + 5);
  printLine_P(1, alarmEnabled ? PSTR("ON") : PSTR("OFF"));
}

void updateAlarm() {
  int step = timerJoystickStep();  // same feel as Timer: one push = one step
  if (step != 0) {
    int total = (int)alarmHour * 60 + alarmMinute + step;
    total %= 1440;
    if (total < 0) total += 1440;
    alarmHour = (uint8_t)(total / 60);
    alarmMinute = (uint8_t)(total % 60);
    alarmTriggered = false;
  }

  drawAlarmScreen();
}

// Runs on every screen, so the alarm rings even if you left the Alarm page.
// Returns true while a click is being used to stop the alarm.
bool handleAlarm() {
  unsigned long now = millis();

  if (alarmEnabled && !alarmTriggered) {
    SimpleClock::Time current = clock.now();
    if (current.hour == alarmHour && current.minute == alarmMinute) {
      alarmTriggered = true;
      alarmEnabled = false;
      lastAlarmShownEnabled = -1;
      alarmRinging = true;
      alarmStartedAt = now;
      alarmBeepAt = now - 1500;
    }
  }

  if (!alarmRinging) return false;

  if (digitalRead(BUTTON_PIN) == LOW) {
    alarmRinging = false;
    noTone(BUZZER_PIN);
    while (digitalRead(BUTTON_PIN) == LOW) delay(10);  // wait for release
    delay(30);
    lastRawButton = HIGH;
    buttonState = HIGH;
    buttonDownAt = 0;
    clickPending = false;  // the alarm consumed this press/release
    return true;
  }

  if (now - alarmStartedAt >= 30000UL) {
    alarmRinging = false;
  } else if (now - alarmBeepAt >= 1500) {
    alarmBeepAt = now;
    playClockAlert();
  }
  return false;
}

void updateToneScreen() {
  int step = menuClockJoystickStep();
  if (step != 0) {
    int next = (int)clockToneIndex + step;
    if (next < 0) next = 0;
    if (next >= CLOCK_TONE_COUNT) next = CLOCK_TONE_COUNT - 1;
    clockToneIndex = (uint8_t)next;
  }

  if (clockToneIndex == lastToneShownIndex) return;
  lastToneShownIndex = clockToneIndex;

  lcd.setCursor(0, 0);
  int n = lcd.print(F("TONE "));
  n += lcd.print((unsigned)(clockToneIndex + 1));
  padRow(n);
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
    stopwatchDirty = true;
  } else if (clockMode == 3) {
    alarmEnabled = !alarmEnabled;
    alarmTriggered = false;
  } else if (clockMode == 4) {
    playClockAlert();
  }
}

// Actions fire only on a full click (press + release); a bare press does nothing.
void updateClockTool(bool clicked) {
  if (clicked) handleClockToolClick();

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

  if (clockSelected == 0) {
    lastClockMinute = 255;
    updateClockScreen();
  } else if (clockSelected == 1) {
    timerSeconds = 60;
    timerRunning = false;
    lastTimerShownSeconds = 0xFFFFFFFFUL;
    lastTimerShownRunning = -1;
    drawTimerScreen();
  } else if (clockSelected == 2) {
    stopwatchElapsedMillis = 0;
    stopwatchRunning = false;
    stopwatchDirty = true;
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
    lastAlarmShownHour = 255;
    lastAlarmShownMinute = 255;
    lastAlarmShownEnabled = -1;
    drawAlarmScreen();
  } else {
    lastToneShownIndex = 255;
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
    if (dist->readings[2] == 0) {
      printLine_P(1, PSTR("No echo"));
    } else {
      lcd.setCursor(0, 1);
      int n = lcd.print(dist->readings[2] / 58);
      n += lcd.print(F(" cm"));
      padRow(n);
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

  int layout = (roundNumber - 1) % 4;

  if (layout == 0) {
    for (int y = 2; y < game->mapH - 2; y += 2) {
      for (int x = 3; x < game->mapW - 2; x += 3) {
        setWall(x, y, true);
      }
    }
  } else if (layout == 1) {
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
    for (int x = 4; x < game->mapW - 2; x += 3) {
      for (int y = 2; y < game->mapH - 1; y++) {
        if ((x + y + roundNumber) % 4 != 0) {
          setWall(x, y, true);
        }
      }
    }
  } else {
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

  for (int y = 1; y <= 2 && y < game->mapH - 1; y++) {
    for (int x = 1; x <= 3 && x < game->mapW - 1; x++) {
      setWall(x, y, false);
    }
  }
}

// True if the player could see this spot appear: too close, or in front.
bool spawnSpotVisible(float x, float y) {
  float dx = x - game->playerX;
  float dy = y - game->playerY;
  float distance = sqrt(dx * dx + dy * dy);
  if (distance < 3.0) return true;

  float angle = atan2(dy, dx) * 180.0 / PI;
  float relative = angle - game->playerDirection;
  while (relative > 180) relative -= 360;
  while (relative < -180) relative += 360;

  if (fabs(relative) > FOV * 0.5 + 20.0) return false;  // beside or behind
  return castRay(degreesToRadians(angle)) > distance - 0.3;  // no wall between
}

// True if another enemy is standing on, or walking to, this tile.
bool tileTaken(int self, int x, int y) {
  for (int i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = game->enemies[i];
    if (i == self || !e.active) continue;
    if ((e.goalX == x && e.goalY == y) || ((int)e.x == x && (int)e.y == y)) {
      return true;
    }
  }
  return false;
}

// Put enemy `index` on a random hidden tile that has a path to the player.
// If there is none right now, it stays waiting and is tried again later.
void spawnOne(int index) {
  int found = 0;
  int bestX = 0;
  int bestY = 0;
  for (int y = 1; y < game->mapH - 1; y++) {
    for (int x = 1; x < game->mapW - 1; x++) {
      if (isWall(x, y) || game->navigation[y][x] == 255) continue;
      if (tileTaken(index, x, y) || spawnSpotVisible(x + 0.5, y + 0.5)) continue;
      found++;
      if (random(found) == 0) {
        bestX = x;
        bestY = y;
      }
    }
  }
  if (found == 0) return;

  Enemy& e = game->enemies[index];
  e.goalX = bestX;
  e.goalY = bestY;
  e.x = bestX + 0.5;
  e.y = bestY + 0.5;
  e.active = true;
}

// Sets up this round's enemies. They appear on the next enemy update.
// health > 0 and not active = still waiting to appear.
void spawnEnemies() {
  game->enemyCount = 2 + game->currentRound / 2;
  if (game->enemyCount > MAX_ENEMIES) game->enemyCount = MAX_ENEMIES;

  int enemyHealth = 2 + (game->currentRound - 1) / 3;
  if (enemyHealth > 5) enemyHealth = 5;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = game->enemies[i];
    e.active = false;
    e.flashFrames = 0;
    e.health = (i < game->enemyCount) ? enemyHealth : 0;
    if (i == 0 && (game->currentRound % 5 == 0) && enemyHealth < 5) e.health++;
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
  game->aimLocked = false;

  buildMap(game->currentRound);
  randomSeed(micros());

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
  game->gameHealth = 100;
  game->armor = 50;
  game->streak = 0;
  game->streakUntil = 0;
  game->hudAlertType = 0;
  game->hudAlertUntil = 0;
  beginRound(1, true);
}

// -------------------- Player and enemy movement --------------------

// Exact DDA (Digital Differential Analyzer) grid raycaster.
// Steps cleanly from tile edge to tile edge: much faster and sharper than fixed 0.1 stepping.
float castRay(float angle) {
  float dirX = cos(angle);
  float dirY = sin(angle);

  int mapX = (int)game->playerX;
  int mapY = (int)game->playerY;

  float deltaDistX = (fabs(dirX) < 1e-6f) ? 1e6f : fabs(1.0f / dirX);
  float deltaDistY = (fabs(dirY) < 1e-6f) ? 1e6f : fabs(1.0f / dirY);

  int stepX, stepY;
  float sideDistX, sideDistY;

  if (dirX < 0) {
    stepX = -1;
    sideDistX = (game->playerX - mapX) * deltaDistX;
  } else {
    stepX = 1;
    sideDistX = (mapX + 1.0f - game->playerX) * deltaDistX;
  }

  if (dirY < 0) {
    stepY = -1;
    sideDistY = (game->playerY - mapY) * deltaDistY;
  } else {
    stepY = 1;
    sideDistY = (mapY + 1.0f - game->playerY) * deltaDistY;
  }

  bool hitSide = false;
  for (uint8_t step = 0; step < 32; step++) {
    if (sideDistX < sideDistY) {
      sideDistX += deltaDistX;
      mapX += stepX;
      hitSide = false;
    } else {
      sideDistY += deltaDistY;
      mapY += stepY;
      hitSide = true;
    }

    if (mapX < 0 || mapX >= game->mapW || mapY < 0 || mapY >= game->mapH) {
      return VIEW_DISTANCE;
    }

    float dist = hitSide ? (sideDistY - deltaDistY) : (sideDistX - deltaDistX);
    if (dist >= VIEW_DISTANCE) {
      return VIEW_DISTANCE;
    }

    if (isWall(mapX, mapY)) {
      return dist;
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

// Enemies are solid: block steps that would push into one.
bool enemyBlocks(float x, float y) {
  for (int i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = game->enemies[i];
    if (!e.active) continue;
    float nx = x - e.x;
    float ny = y - e.y;
    float ox = game->playerX - e.x;
    float oy = game->playerY - e.y;
    float next = nx * nx + ny * ny;
    if (next < 0.6 * 0.6 && next < ox * ox + oy * oy) return true;
  }
  return false;
}

void movePlayer() {
  int rawX = analogRead(JOY_X) - 512;
  int rawY = analogRead(JOY_Y) - 512;
  const int DEADZONE = 120;

  // Proportional analog turning: gentle tilt for fine aiming, full tilt to spin fast
  if (abs(rawY) > DEADZONE) {
    float norm = (float)(abs(rawY) - DEADZONE) / (512.0f - DEADZONE);
    if (norm > 1.0f) norm = 1.0f;
    float turn = 0.8f + norm * 3.7f;
    game->playerDirection += (rawY < 0) ? turn : -turn;
  }

  if (game->playerDirection >= 360.0f) game->playerDirection -= 360.0f;
  if (game->playerDirection < 0.0f) game->playerDirection += 360.0f;

  // Proportional analog movement (same polarity: rawX < 0 moves forward)
  float amount = 0.0f;
  if (abs(rawX) > DEADZONE) {
    float norm = (float)(abs(rawX) - DEADZONE) / (512.0f - DEADZONE);
    if (norm > 1.0f) norm = 1.0f;
    float mag = 0.035f + norm * 0.085f;
    amount = (rawX < 0) ? mag : -mag;
  }

  if (amount != 0.0f) {
    float rad = degreesToRadians(game->playerDirection);
    float nextX = game->playerX + amount * cos(rad);
    float nextY = game->playerY + amount * sin(rad);

    if (canStandAt(nextX, game->playerY) && !enemyBlocks(nextX, game->playerY)) {
      game->playerX = nextX;
    }
    if (canStandAt(game->playerX, nextY) && !enemyBlocks(game->playerX, nextY)) {
      game->playerY = nextY;
    }
  }
}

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

  uint8_t* navigationQueue = game->navigationQueue;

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
}

// Move `value` toward `target` by at most `step`.
float approach(float value, float target, float step) {
  if (fabs(target - value) <= step) return target;
  return value + (target > value ? step : -step);
}

// Enemies walk from tile center to tile center, following the shortest path
// to the player. They only go up, down, left or right, so they cannot cut
// through corners, and no two ever claim the same tile.
void walkEnemy(int index, float speed) {
  Enemy& e = game->enemies[index];
  float targetX = e.goalX + 0.5f;
  float targetY = e.goalY + 0.5f;

  if (e.x == targetX && e.y == targetY) {  // arrived: pick the next tile
    int best = game->navigation[e.goalY][e.goalX];
    int nextX = e.goalX;
    int nextY = e.goalY;
    const int8_t stepX[4] = {1, -1, 0, 0};
    const int8_t stepY[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; d++) {
      int x = e.goalX + stepX[d];
      int y = e.goalY + stepY[d];
      // Walls have navigation 255, so they are never chosen.
      if (game->navigation[y][x] < best && !tileTaken(index, x, y)) {
        best = game->navigation[y][x];
        nextX = x;
        nextY = y;
      }
    }
    e.goalX = nextX;
    e.goalY = nextY;
    targetX = nextX + 0.5f;
    targetY = nextY + 0.5f;
  }

  e.x = approach(e.x, targetX, speed);
  e.y = approach(e.y, targetY, speed);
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

  float speed = 0.03f + game->currentRound * 0.003f;
  if (speed > 0.06f) speed = 0.06f;

  bool enemyCloseEnoughToAttack = false;

  for (int i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = game->enemies[i];
    if (!e.active) {
      if (e.health > 0) spawnOne(i);
      continue;
    }

    float dx = e.x - game->playerX;
    float dy = e.y - game->playerY;
    int tilesAway = abs((int)e.x - (int)game->playerX) +
                    abs((int)e.y - (int)game->playerY);

    // In reach and no wall corner between: stand and attack. Otherwise walk.
    if (dx * dx + dy * dy < 1.1f * 1.1f && tilesAway <= 1) {
      enemyCloseEnoughToAttack = true;
    } else {
      walkEnemy(i, speed);
    }
  }

  if (enemyCloseEnoughToAttack &&
      millis() - game->lastDamageAt >= DAMAGE_DELAY) {
    game->lastDamageAt = millis();

    int damage = 14 + game->currentRound;
    if (game->armor > 0) {
      int absorbed = damage / 2;
      if (absorbed > game->armor) absorbed = game->armor;
      game->armor -= absorbed;
      damage -= absorbed;
    }
    game->gameHealth -= damage;
    game->hudAlertType = 3;
    game->hudAlertUntil = millis() + 450;

    if (game->gameHealth <= 0) {
      game->gameHealth = 0;
      game->playerDead = true;
      playDeath();
    } else {
      playDamage();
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
    Enemy& e = game->enemies[target];
    e.health--;
    e.flashFrames = 3; // brief visual hit flash in the 3D view

    if (e.health <= 0) {
      e.active = false;
      game->killsThisRound++;
      unsigned long now = millis();
      if ((long)(game->streakUntil - now) > 0) game->streak++;
      else game->streak = 1;
      game->streakUntil = now + 3500UL;

      game->gameHealth += 10;
      if (game->gameHealth > 100) game->gameHealth = 100;
      game->armor += (game->streak >= 2) ? 15 : 10;
      if (game->armor > 100) game->armor = 100;

      if (game->streak >= 2) {
        game->hudAlertType = 4; // streak bonus alert
        game->hudAlertUntil = now + 750;
      } else {
        game->hudAlertType = 2;
        game->hudAlertUntil = now + 650;
      }

      if (game->killsThisRound >= game->enemyCount) {
        game->roundWon = true;
        playWin();
        if (game->currentRound >= 10) {
          game->gameFinished = true;
        }
      } else {
        playKill();
      }
    } else {
      game->hudAlertType = 1;
      game->hudAlertUntil = millis() + 250;
      playHit();
    }
  }
}

// -------------------- Game graphics --------------------

// Three kinds of enemy, each in its own custom character slot.
static const uint8_t ENEMY_ART[3][8] PROGMEM = {
  { 0x11, 0x1B, 0x1F, 0x15, 0x1F, 0x11, 0x0E, 0x00 },  // demon: horns, grin
  { 0x0E, 0x1F, 0x15, 0x15, 0x1F, 0x1F, 0x1F, 0x15 },  // ghost: wavy bottom
  { 0x0E, 0x1F, 0x15, 0x15, 0x1F, 0x0E, 0x0A, 0x00 }   // skull: white on black
};
const uint8_t ENEMY_SLOT[3] = { 2, 5, 6 };

void loadGameChars() {
  static const uint8_t CHARS[4][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F },  // slot 0: top, 2 high
    { 0x00, 0x00, 0x00, 0x00, 0x1F, 0x1F, 0x1F, 0x1F },  // slot 1: top, 4 high
    { 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },  // slot 3: bottom, 2 high
    { 0x1F, 0x1F, 0x1F, 0x1F, 0x00, 0x00, 0x00, 0x00 }   // slot 4: bottom, 4 high
  };
  static const uint8_t SLOTS[4] = { 0, 1, 3, 4 };

  uint8_t buf[8];
  for (uint8_t i = 0; i < 4; i++) {
    for (uint8_t r = 0; r < 8; r++) {
      buf[r] = pgm_read_byte(&CHARS[i][r]);
    }
    lcd.createChar(SLOTS[i], buf);
  }
  for (uint8_t i = 0; i < 3; i++) {
    for (uint8_t r = 0; r < 8; r++) {
      buf[r] = pgm_read_byte(&ENEMY_ART[i][r]);
    }
    lcd.createChar(ENEMY_SLOT[i], buf);
  }
  game->lastWeaponState = 255;
}

int snapWallHeight(int h) {
  if (h <= 0) return 0;
  if (h <= 2) return 2;
  if (h <= 4) return 4;
  return 8;
}

// enemy: 0 = none, 1..3 = which kind is behind the gun
void updateWeaponChar(int wallH, uint8_t enemy, bool aimLocked) {
  unsigned long now = millis();
  bool raised = (long)(game->weaponRaisedUntil - now) > 0;
  uint8_t state = 0;
  if (raised) {
    state = ((long)(game->weaponRaisedUntil - now) > 105) ? 2 : 1;
  }

  int snappedH = snapWallHeight(wallH);
  uint8_t key = (uint8_t)((state << 6) | (aimLocked ? 0x20 : 0) | ((enemy & 2) ? 0x10 : 0) | (enemy & 1) | snappedH);
  if (key == game->lastWeaponState) return;
  game->lastWeaponState = key;

  static const uint8_t WEAPON_FRAMES[3][8] PROGMEM = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F },
    { 0x00, 0x00, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 },
    { 0x00, 0x04, 0x00, 0x04, 0x0E, 0x1F, 0x00, 0x00 }
  };

  uint8_t buf[8];
  for (uint8_t r = 0; r < 8; r++) {
    uint8_t bg = (r < snappedH) ? 0x1F : 0x00;
    if (enemy) bg = pgm_read_byte(&ENEMY_ART[enemy - 1][r]);
    uint8_t w = pgm_read_byte(&WEAPON_FRAMES[state][r]);
    // Subtle target-lock reticle dot at top of weapon column when aimed at a shootable enemy
    if (aimLocked && !raised && r == 1) w |= 0x04;
    uint8_t wBelow = (r < 7) ? pgm_read_byte(&WEAPON_FRAMES[state][r + 1]) : 0;
    uint8_t halo = w | (w << 1) | (w >> 1) | wBelow;
    buf[r] = (uint8_t)(((bg & ~halo) | w) & 0x1F);
  }
  lcd.createChar(7, buf);
}

uint8_t wallChar(int h, bool isTopRow) {
  if (h <= 0) return ' ';
  if (h >= 5) return 0xFF;
  if (h <= 2) return isTopRow ? 0 : 3;
  return isTopRow ? 1 : 4;
}

void renderHud() {
  bool alertActive = (long)(game->hudAlertUntil - millis()) > 0;

  lcd.setCursor(12, 0);
  if (alertActive && (game->hudAlertType == 2 || game->hudAlertType == 3 || game->hudAlertType == 4)) {
    lcd.print('A');
    print3Right(game->armor);
  } else if (game->gameHealth <= 25 && ((millis() >> 8) & 1)) {
    lcd.print(F("!LOW"));
  } else {
    lcd.print('H');
    print3Right(game->gameHealth);
  }

  lcd.setCursor(12, 1);
  if (!game->enemiesSpawned) {
    int secondsLeft = 5 - (int)((millis() - game->roundStartAt) / 1000);
    if (secondsLeft < 0) secondsLeft = 0;
    lcd.print(' ');
    lcd.print(secondsLeft);
    lcd.print(F("s "));
  } else if (alertActive && game->hudAlertType == 4) {
    int n = lcd.print((unsigned)game->streak);
    n += lcd.print(F("x!"));
    while (n++ < 4) lcd.print(' ');
  } else if (alertActive && game->hudAlertType == 2) {
    lcd.print(F("KILL"));
  } else if (alertActive && game->hudAlertType == 1) {
    lcd.print(F("HIT!"));
  } else if (alertActive && game->hudAlertType == 3) {
    lcd.print(F("OW! "));
  } else {
    lcd.print('K');
    print3Right(game->killsThisRound);
  }
}

void renderGame() {
  if (game->roundWon || game->playerDead || game->gameFinished) {
    if (!game->endScreenVisible) {
      lcd.clear();
      lcd.setCursor(0, 0);
      if (game->playerDead) {
        int n = lcd.print(F("DEAD! R"));
        n += lcd.print((unsigned)game->currentRound);
        n += lcd.print(F(" K"));
        n += lcd.print((unsigned)game->killsThisRound);
        padRow(n);
        printLine_P(1, PSTR("Click=again"));
      } else if (game->gameFinished) {
        int n = lcd.print(F("VICTORY! H"));
        n += lcd.print((int)game->gameHealth);
        padRow(n);
        printLine_P(1, PSTR("Click=again"));
      } else {
        int n = lcd.print('R');
        n += lcd.print((unsigned)game->currentRound);
        n += lcd.print(F(" CLEAR!"));
        padRow(n);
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
  float colEnemyDist[GAME_COLS];
  int weaponWallH = 0;

  for (int col = 0; col < GAME_COLS; col++) {
    float angleOffset = -FOV * 0.5f + (col + 0.5f) * (FOV / GAME_COLS);
    float rawDistance = castRay(degreesToRadians(game->playerDirection + angleOffset));
    colEnemyDist[col] = VIEW_DISTANCE + 1.0f;

    int h = 0;
    if (rawDistance < VIEW_DISTANCE) {
      float distance = rawDistance * cos(degreesToRadians(angleOffset));
      if (distance < 0.05f) distance = 0.05f;
      h = (int)(6.0f / (distance + 0.15f));
      if (h < 1) h = 1;
      if (h > 8) h = 8;
    }

    if (col == WEAPON_COL) {
      weaponWallH = h;
    }

    topRow[col] = wallChar(h, true);
    botRow[col] = wallChar(h, false);
  }

  uint8_t enemyAtWeapon = 0;
  bool aimLocked = false;

  if (game->enemiesSpawned) {
    for (int i = 0; i < MAX_ENEMIES; i++) {
      Enemy& e = game->enemies[i];
      if (!e.active) continue;

      bool flashing = (e.flashFrames > 0);
      if (e.flashFrames > 0) e.flashFrames--;

      float dx = e.x - game->playerX;
      float dy = e.y - game->playerY;
      float distance = sqrt(dx * dx + dy * dy);
      float enemyAngle = atan2(dy, dx) * 180.0f / PI;
      float relative = enemyAngle - game->playerDirection;

      while (relative > 180.0f) relative -= 360.0f;
      while (relative < -180.0f) relative += 360.0f;

      if (fabs(relative) >= FOV * 0.5f || distance >= VIEW_DISTANCE) {
        continue;
      }

      int col = (int)((relative + FOV * 0.5f) * GAME_COLS / FOV);
      if (col < 0 || col >= GAME_COLS) continue;

      // Ray straight at this enemy, so a wall edge in the column cannot hide it.
      if (castRay(degreesToRadians(enemyAngle)) > distance - 0.1f) {
        if (fabs(relative) <= 12.0f) aimLocked = true;

        // Depth sort: only overwrite if this enemy is closer than any previous one in this column
        if (distance < colEnemyDist[col]) {
          colEnemyDist[col] = distance;
          uint8_t kind = i % 3;
          // A hit flashes solid white.
          botRow[col] = flashing ? (uint8_t)0xFF : ENEMY_SLOT[kind];
          if (col == WEAPON_COL) {
            enemyAtWeapon = flashing ? 0 : kind + 1;
          }
        }
      }
    }
  }

  game->aimLocked = aimLocked;
  updateWeaponChar(weaponWallH, enemyAtWeapon, aimLocked);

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

// A full click (press + release) fires once; holding always exits via the
// main loop's hold handler and never fires the weapon or advances rounds.
void updateGame(bool clicked) {
  if (!game) return;
  updateSfx();

  if (clicked) {
    if (game->roundWon) {
      if (game->currentRound < 10) beginRound(game->currentRound + 1, false);
      else startGame();
    } else if (game->gameFinished || game->playerDead) {
      startGame();
    } else {
      fireWeapon();
    }
  }

  unsigned long now = millis();
  if (game->currentRound == 1 && !game->enemiesSpawned &&
      now - game->roundStartAt < 750) {
    return;
  }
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
    } else {
      printLine_P(0, PSTR("Snake game over"));
    }
    lcd.setCursor(0, 1);
    int n = lcd.print(F("Len "));
    n += lcd.print(snakeLength);
    n += lcd.print(F(" Best "));
    n += lcd.print(snakeBestLength);
    padRow(n);
    snakeDirty = false;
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
  snakeDirty = false;
}

void startSnake() {
  snakeActive = true;
  snakeGameOver = false;
  snakeDirty = true;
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
      if (snakeLength > snakeBestLength) {
        snakeBestLength = snakeLength;
        saveHighScores();
      }
      return;
    }
  }

  if (growing && snakeLength < SNAKE_MAX_CELLS) snakeLength++;
  for (int i = snakeLength - 1; i > 0; i--) snakeBody[i] = snakeBody[i - 1];
  snakeBody[0] = newHead;

  if (growing) {
    if (snakeLength == SNAKE_MAX_CELLS) {
      snakeGameOver = true;
      if (snakeLength > snakeBestLength) {
        snakeBestLength = snakeLength;
        saveHighScores();
      }
    } else {
      placeSnakeFood();
    }
  }
}

void updateSnake(bool clicked) {
  if (!snakeActive) return;

  if (snakeGameOver) {
    if (clicked) {
      startSnake();
      return;
    }
    if (snakeDirty) renderSnake();
    return;
  }

  updateSnakeDirection();
  if (millis() - snakeLastStep >= SNAKE_STEP_DELAY) {
    snakeLastStep = millis();
    stepSnake();
    snakeDirty = true;
  }
  if (snakeDirty) renderSnake();
}

// -------------------- Reaction game --------------------
enum ReactionState : uint8_t { REACT_READY, REACT_WAIT, REACT_GO, REACT_DONE };
ReactionState reactionState = REACT_READY;
unsigned long reactionGoAt = 0;

void startReaction() {
  reactionState = REACT_READY;
  printLine_P(0, PSTR("Reaction test"));
  if (reactionBest > 0) {
    lcd.setCursor(0, 1);
    int n = lcd.print(F("Best: "));
    n += lcd.print(reactionBest);
    n += lcd.print(F(" ms"));
    padRow(n);
  } else {
    printLine_P(1, PSTR("Click: start"));
  }
}

void updateReaction(bool clicked) {
  unsigned long now = millis();

  if (reactionState == REACT_WAIT) {
    if (clicked) {
      reactionState = REACT_DONE;
      printLine_P(0, PSTR("Too soon!"));
      printLine_P(1, PSTR("Click: again"));
    } else if ((long)(now - reactionGoAt) >= 0) {
      reactionState = REACT_GO;
      printLine_P(0, PSTR("      GO!"));
      printLine_P(1, PSTR(""));
      reactionGoAt = millis();
      playTone(1500, 60);
    }
  } else if (reactionState == REACT_GO) {
    if (clicked) {
      unsigned long ms = now - reactionGoAt;
      ms = ms > 25 ? ms - 25 : 0;  // remove the button debounce delay
      if (ms == 0) ms = 1;         // keep 0 reserved as "no score yet"
      if (ms > 9999) ms = 9999;
      if (reactionBest == 0 || ms < reactionBest) {
        reactionBest = (uint16_t)ms;
        saveHighScores();
      }
      lcd.setCursor(0, 0);
      int n = lcd.print(F("Time: "));
      n += lcd.print((unsigned)ms);
      n += lcd.print(F(" ms"));
      padRow(n);
      lcd.setCursor(0, 1);
      n = lcd.print(F("Best: "));
      n += lcd.print(reactionBest);
      n += lcd.print(F(" ms"));
      padRow(n);
      reactionState = REACT_DONE;
    }
  } else if (clicked) {
    randomSeed(micros());
    reactionState = REACT_WAIT;
    reactionGoAt = now + random(2000, 5000);
    printLine_P(0, PSTR("Wait..."));
    printLine_P(1, PSTR(""));
  }
}

// -------------------- Jump game --------------------
uint16_t jumpBlocks = 0;
uint8_t jumpAir = 0;
uint8_t jumpGap = 0;
unsigned int jumpScore = 0;
unsigned long jumpLastStep = 0;
bool jumpOver = false;
const uint8_t JUMP_COLUMN = 2;

void drawJump() {
  char top[17];
  char bottom[17];
  for (uint8_t i = 0; i < 16; i++) {
    top[i] = ' ';
    bottom[i] = (jumpBlocks & (1U << i)) ? '#' : ' ';
  }
  top[16] = '\0';
  bottom[16] = '\0';

  char score[7];
  utoa(jumpScore, score, 10);
  uint8_t length = strlen(score);
  memcpy(top + 16 - length, score, length);

  if (jumpAir > 0) top[JUMP_COLUMN] = '@';
  else bottom[JUMP_COLUMN] = '@';

  printLine(0, top);
  printLine(1, bottom);
}

void startJump() {
  randomSeed(micros());
  jumpBlocks = 0;
  jumpAir = 0;
  jumpGap = 0;
  jumpScore = 0;
  jumpOver = false;
  jumpLastStep = millis();
  drawJump();
}

void updateJump(bool clicked) {
  unsigned long now = millis();

  if (jumpOver) {
    if (clicked && now - jumpLastStep > 700) startJump();
    return;
  }

  if (jumpAir == 0 && (clicked || analogRead(JOY_X) < 350)) {
    jumpAir = 3;
    playTone(900, 30);
    drawJump();
  }

  unsigned long stepDelay = 300UL - min((unsigned long)jumpScore * 8UL, 160UL);
  if (now - jumpLastStep < stepDelay) return;
  jumpLastStep = now;

  if (jumpAir > 0) jumpAir--;

  if (jumpBlocks & (1U << JUMP_COLUMN)) jumpScore++;
  jumpBlocks >>= 1;

  if (jumpGap > 0) {
    jumpGap--;
  } else if (random(4) == 0) {
    jumpBlocks |= 0x8000U;
    jumpGap = 4;
  }

  if (jumpAir == 0 && (jumpBlocks & (1U << JUMP_COLUMN))) {
    jumpOver = true;
    if (jumpScore > jumpBest) {
      jumpBest = (uint16_t)jumpScore;
      saveHighScores();
    }
    playTone(200, 300);
    lcd.setCursor(0, 0);
    int n = lcd.print(F("Crash! Score "));
    n += lcd.print(jumpScore);
    padRow(n);
    lcd.setCursor(0, 1);
    n = lcd.print(F("Best "));
    n += lcd.print(jumpBest);
    n += lcd.print(F("  Click"));
    padRow(n);
    return;
  }

  drawJump();
}

// -------------------- Dice --------------------
uint8_t dieValue = 1;
bool dieRolling = false;
uint8_t dieRollCount = 0;
unsigned long dieNextRollAt = 0;

void drawDice() {
  lcd.setCursor(0, 0);
  int n = lcd.print(F("Dice: [ "));
  n += lcd.print(dieValue);
  n += lcd.print(F(" ]"));
  padRow(n);
}

void startDice() {
  randomSeed(micros());
  dieRolling = false;
  dieValue = (uint8_t)random(1, 7);
  drawDice();
  printLine_P(1, PSTR("Click: roll"));
}

void updateDice(bool clicked) {
  if (clicked && !dieRolling) {
    dieRolling = true;
    dieRollCount = 0;
    dieNextRollAt = millis();
  }

  if (!dieRolling) return;

  unsigned long now = millis();
  if ((long)(now - dieNextRollAt) < 0) return;

  dieValue = (uint8_t)random(1, 7);
  dieRollCount++;
  drawDice();

  if (dieRollCount < 10) {
    dieNextRollAt = now + 60;
    playTone(1200, 15);
  } else {
    dieRolling = false;
    printLine_P(1, PSTR("Click: roll"));
    playTone(1600, 120);
  }
}

// -------------------- Main sketch --------------------

void playTone(unsigned int freq, unsigned long duration) {
  tone(BUZZER_PIN, freq, duration);
}
// Non-blocking multi-note SFX sequencer (zero delay(), priority-aware, PROGMEM tables)
static const uint16_t SFX_DATA[][2] PROGMEM = {
  // 0: shoot (3)
  {1600, 18}, {720, 20}, {290, 26},
  // 3: hit (2)
  {920, 28}, {1340, 42},
  // 5: kill (3)
  {620, 45}, {980, 55}, {1480, 90},
  // 8: damage (2)
  {190, 70}, {120, 95},
  // 10: win (4)
  {523, 90}, {659, 90}, {784, 90}, {1047, 220},
  // 14: death (3)
  {330, 140}, {262, 160}, {165, 320}
};

void startSfxP(uint8_t priority, uint8_t offset, uint8_t count) {
  if (sfxIndex < sfxCount && priority < sfxPriority) return;
  if (count > SFX_MAX_STEPS) count = SFX_MAX_STEPS;
  for (uint8_t i = 0; i < count; i++) {
    sfxFreqs[i] = pgm_read_word(&SFX_DATA[offset + i][0]);
    sfxDurs[i] = pgm_read_word(&SFX_DATA[offset + i][1]);
  }
  sfxCount = count;
  sfxIndex = 0;
  sfxPriority = priority;
  sfxNextAt = 0;
  updateSfx();
}

void updateSfx() {
  if (sfxIndex >= sfxCount) {
    sfxPriority = 0;
    return;
  }
  unsigned long now = millis();
  if (sfxNextAt != 0 && (long)(now - sfxNextAt) < 0) return;
  tone(BUZZER_PIN, sfxFreqs[sfxIndex], sfxDurs[sfxIndex]);
  sfxNextAt = now + sfxDurs[sfxIndex] + 10;
  sfxIndex++;
}

void playShoot()  { startSfxP(1, 0, 3); }
void playHit()    { startSfxP(2, 3, 2); }
void playKill()   { startSfxP(3, 5, 3); }
void playDamage() { startSfxP(3, 8, 2); }
void playWin()    { startSfxP(4, 10, 4); }
void playDeath()  { startSfxP(4, 14, 3); }

void stopSong() {
  songPlaying = false;
  noTone(BUZZER_PIN);
  soundsDirty = true;
}

void startSong() {
  songPlaying = true;
  songNote = 0;
  noteEndAt = 0;
  soundsDirty = true;
}

void drawSoundsScreen() {
  char name[14];
  const char* namePtr = (const char*)pgm_read_ptr(&SONG_SHORT_NAMES[songIndex]);
  strncpy_P(name, namePtr, sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';

  lcd.setCursor(0, 0);
  int n = 0;
  if (songPlaying) {
    n = lcd.print(name);
  } else if (soundNameVisible) {
    n = lcd.print(F("> "));
    n += lcd.print(name);
  } else {
    n = lcd.print(F("> "));
  }
  padRow(n);
  printLine_P(1, songPlaying ? PSTR("Playing...") : PSTR("Push to play"));
  soundsDirty = false;
}

void updateSongPlayback() {
  if (!songPlaying) return;
  if ((long)(millis() - noteEndAt) < 0) return;
  const Song& s = SONGS[songIndex];
  if (songNote >= s.count) {
    stopSong();
    return;
  }
  uint8_t packed = pgm_read_byte(&s.notes[songNote]);
  uint16_t freq = pgm_read_word(&NOTE_FREQS[packed >> 4]);
  uint16_t dur = pgm_read_word(&NOTE_DURS[packed & 0x0F]);
  tone(BUZZER_PIN, freq, dur);
  noteEndAt = millis() + dur + 40;
  songNote++;
}

void updateSoundsScreen() {
  int direction = menuClockJoystickStep();
  int next = (int)songIndex + direction;

  if (next >= 0 && next < SONG_COUNT && next != songIndex) {
    stopSong();
    songIndex = (uint8_t)next;
    soundNameVisible = true;
    soundLastBlink = millis();
    soundsDirty = true;
  }

  if (millis() - soundLastBlink >= 500) {
    soundLastBlink = millis();
    soundNameVisible = !soundNameVisible;
    soundsDirty = true;
  }
}

void updateClockScreen() {
  SimpleClock::Time current = clock.now();
  if (current.minute == lastClockMinute) return;

  lastClockMinute = current.minute;

  printLine_P(0, PSTR("Clock"));
  lcd.setCursor(0, 1);
  print2Digit(current.hour);
  lcd.print(':');
  print2Digit(current.minute);
  padRow(5);
}

void openGameItem() {
  inGameMenu = false;
  unloadAllApps();

  if (gameMenuSelected == 0) {
    game = new (appMemory) GameState();
    if (!game) {
      showMenu();
      return;
    }
    startGame();
    printLine_P(0, PSTR("Game loading"));
    printLine_P(1, PSTR("Enemies in 5s"));
  } else if (gameMenuSelected == 1) {
    startSnake();
  } else if (gameMenuSelected == 2) {
    startReaction();
  } else if (gameMenuSelected == 3) {
    startJump();
  } else {
    startDice();
  }
}

// -------------------- Light meter --------------------
const uint8_t LIGHT_PIN_A = A2;
const uint8_t LIGHT_PIN_B = A3;
unsigned long lastLightAt = 0;

void updateLightMeter() {
  if (millis() - lastLightAt < 300) return;
  lastLightAt = millis();

  int a = (int)((analogRead(LIGHT_PIN_A) * 25UL) >> 8);
  int b = (int)((analogRead(LIGHT_PIN_B) * 25UL) >> 8);
  int average = (a + b) / 2;
  if (average > 100) average = 100;

  static uint8_t lightBand = 1; // 0=Dark, 1=Dim, 2=Bright (with +/-3% hysteresis)
  if (lightBand == 0 && average >= 28) lightBand = 1;
  else if (lightBand == 1 && average < 22) lightBand = 0;
  else if (lightBand == 1 && average >= 63) lightBand = 2;
  else if (lightBand == 2 && average < 57) lightBand = 1;

  printLine_P(0, PSTR("Light meter"));
  lcd.setCursor(0, 1);
  int n = lcd.print(F("Avg "));
  n += lcd.print(average);
  n += lcd.print(F("% "));
  if (lightBand == 0) n += lcd.print(F("Dark"));
  else if (lightBand == 1) n += lcd.print(F("Dim"));
  else n += lcd.print(F("Bright"));
  padRow(n);
}

void openItem() {
  inMenu = false;
  unloadAllApps();

  if (selected == 0) {
    dist = new (appMemory) DistanceState();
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
    soundsDirty = true;
  } else if (selected == 3) {
    showGameMenu();
  } else {
    clockSelected = 0;
    showClockMenu();
  }
}

void showBootScreen() {
  printLine_P(0, PSTR("     Cortex"));
  printLine_P(1, PSTR("   Multitool"));
  playTone(880, 100);
  delay(150);
  playTone(1320, 150);
  delay(1500);
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  lcd.begin(16, 2);
  loadHighScores();
  clock.begin();
  showBootScreen();
  showMenu();
}

void loop() {
  if (handleAlarm()) return;

  bool pressed = buttonPressed();

  // Click model: a press arms a click; only the matching release fires it.
  if (pressed) {
    buttonDownAt = millis();
    clickPending = true;
  }
  if (buttonState == HIGH) {
    buttonDownAt = 0;
  }
  clicked = false;
  if (buttonReleasedEvent) {
    if (clickPending) clicked = true;
    clickPending = false;
  }

  if (inMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      clickPending = false;  // a hold is not a click
      return;
    }

    if (clicked) {
      openItem();
    } else {
      updateMenu();
    }
    return;
  }

  if (inGameMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      clickPending = false;
      showMenu();
      return;
    }

    if (clicked) {
      openGameItem();
    } else {
      updateGameMenu();
    }
    return;
  }

  if (inClockMenu) {
    if (buttonState == LOW && buttonDownAt != 0 &&
        millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
      clickPending = false;
      showMenu();
      return;
    }

    if (clicked) {
      openClockItem();
    } else {
      updateClockMenu();
    }
    return;
  }

  if (buttonState == LOW && buttonDownAt != 0 &&
      millis() - buttonDownAt >= BUTTON_HOLD_TO_EXIT) {
    clickPending = false;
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
    if (clicked) {
      if (songPlaying) stopSong();
      else startSong();
    }
    updateSoundsScreen();
    updateSongPlayback();
    if (soundsDirty) drawSoundsScreen();
    return;
  }

  if (selected == 1) {
    updateLightMeter();
    return;
  }

  if (selected == 0) {
    updateDistance();
  } else if (selected == 3) {
    if (gameMenuSelected == 0) updateGame(clicked);
    else if (gameMenuSelected == 1) updateSnake(clicked);
    else if (gameMenuSelected == 2) updateReaction(clicked);
    else if (gameMenuSelected == 3) updateJump(clicked);
    else updateDice(clicked);
  } else if (selected == 4) {
    updateClockTool(clicked);
  }
}
