/*
  Birthday Capacitor - ESP32 + 16x2 I2C LCD
  Button -> Happy Birthday on buzzer, board LEDs step along, cake with flickering candles on LCD
        -> "charging capacitor" bar + voltage climbing -> OVERVOLTAGE
        -> "REVERSING POLARITY" (+ and - swap) -> 3..2..1 -> tense pause
        -> servo pulls the lid open, inner LEDs on, fireworks + HAPPY BIRTHDAY on LCD
  Press again -> servo releases, lid falls shut, inner LEDs off.

  Libraries: LiquidCrystal_I2C (Frank de Brabander), ESP32Servo
  If the LCD stays blank: try address 0x3F instead of 0x27, and turn the blue contrast
  potentiometer on the back of the I2C board.
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ---------- pins ----------
const int PIN_BUZZER = 25;
const int PIN_LED[3] = {26, 27, 14};   // red, yellow, green
const int PIN_BUTTON = 13;
const int PIN_SERVO  = 18;
const int PIN_INNER  = 19;

// ---------- tune these ----------
const int SERVO_CLOSED = 90;    // start position (middle)
const int SERVO_OPEN   = 180;   // +90 deg = anti-clockwise on most servos; if it turns the wrong way use 0
const int TEMPO        = 130;
const uint8_t LCD_ADDR = 0x27;

LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
Servo lid;
bool isOpen = false;

// ---------- custom characters ----------
byte heart[8]   = {0b00000,0b01010,0b11111,0b11111,0b11111,0b01110,0b00100,0b00000};
byte flameA[8]  = {0b00100,0b00110,0b01110,0b01110,0b00100,0b00100,0b01110,0b01110};
byte flameB[8]  = {0b00100,0b01100,0b01110,0b01110,0b00100,0b00100,0b01110,0b01110};
byte cakeTop[8] = {0b00000,0b00000,0b00000,0b11111,0b10101,0b11111,0b11111,0b11111};
byte cakeMid[8] = {0b11111,0b11111,0b10101,0b11111,0b11111,0b11111,0b11111,0b00000};
byte bolt[8]    = {0b00010,0b00100,0b01000,0b11110,0b00100,0b01000,0b10000,0b00000};
byte bar[5][8]; // partial blocks for the charge bar (built in code)
byte starS[8]   = {0b00000,0b00000,0b00100,0b01110,0b00100,0b00000,0b00000,0b00000};
byte starB[8]   = {0b00100,0b10101,0b01110,0b11111,0b01110,0b10101,0b00100,0b00000};

void loadSongChars() {
  lcd.createChar(0, heart);  lcd.createChar(1, flameA); lcd.createChar(2, flameB);
  lcd.createChar(3, cakeTop); lcd.createChar(4, cakeMid);
}
void loadChargeChars() {
  for (int i = 0; i < 5; i++) {
    byte cols = 0;
    for (int c = 0; c <= i; c++) cols |= (0b10000 >> c);
    for (int r = 0; r < 8; r++) bar[i][r] = (r == 0 || r == 7) ? 0 : cols;
    lcd.createChar(i, bar[i]);
  }
  lcd.createChar(5, bolt);
  lcd.createChar(6, heart);
}
void loadFireworkChars() {
  lcd.createChar(0, heart); lcd.createChar(1, starS); lcd.createChar(2, starB);
}

// ---------- notes / song ----------
#define NG4 392
#define NA4 440
#define NB4 494
#define NC5 523
#define ND5 587
#define NE5 659
#define NF5 698
#define NG5 784
// short version: first line + final line (~6 s instead of ~13 s)
const int song[][2] = {
  {NG4,-8},{NG4,16},{NA4,4},{NG4,4},{NC5,4},{NB4,2},
  {NF5,-8},{NF5,16},{NE5,4},{NC5,4},{ND5,4},{NC5,2}
};
const int SONG_LEN = sizeof(song) / sizeof(song[0]);


// ---------- buzzer (own LEDC tone, avoids the tone()/servo timer conflict) ----------
void buzzerInit() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, 2000, 10);
#else
  ledcSetup(7, 2000, 10);
  ledcAttachPin(PIN_BUZZER, 7);
#endif
}
// Many 3-pin buzzer modules are "low-level trigger": they sound when the pin is LOW.
// Then the pin must sit HIGH while silent, otherwise you get a constant tone when idle.
// If your buzzer is a bare 2-leg buzzer and stays silent now, set this to false.
const bool BUZZER_ACTIVE_LOW = true;

void buzzerFreq(int f) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  if (f > 0) ledcWriteTone(PIN_BUZZER, f);
  else { ledcWriteTone(PIN_BUZZER, 1000); ledcWrite(PIN_BUZZER, BUZZER_ACTIVE_LOW ? 1023 : 0); }
#else
  if (f > 0) ledcWriteTone(7, f);
  else { ledcWriteTone(7, 1000); ledcWrite(7, BUZZER_ACTIVE_LOW ? 1023 : 0); }
#endif
}
// plays a tone for ms milliseconds (blocking), then silence
void playTone(int f, int ms) { buzzerFreq(f); delay(ms); buzzerFreq(0); }

void allLeds(bool on) { for (int i = 0; i < 3; i++) digitalWrite(PIN_LED[i], on); }

void centerPrint(int row, const char* s) {
  int pad = (16 - (int)strlen(s)) / 2;
  lcd.setCursor(0, row);
  for (int i = 0; i < 16; i++) lcd.print(' ');
  lcd.setCursor(pad < 0 ? 0 : pad, row);
  lcd.print(s);
}

// cake with 5 candles in the middle of row 1, flames flicker each note
void drawCake(int frame) {
  lcd.setCursor(5, 0);
  for (int i = 0; i < 6; i++) lcd.write(byte(((i + frame) % 2) ? 1 : 2));
  lcd.setCursor(5, 1);
  for (int i = 0; i < 6; i++) lcd.write(byte(i % 2 ? 3 : 4));
}

void playSong() {
  loadSongChars();
  lcd.clear();
  int whole = (60000 * 4) / TEMPO;
  for (int i = 0; i < SONG_LEN; i++) {
    int div = song[i][1];
    int dur = div > 0 ? whole / div : (whole / -div) * 3 / 2;
    allLeds(false);
    digitalWrite(PIN_LED[i % 3], HIGH);

    // animation frame per note: hearts bounce at the sides, candles flicker
    drawCake(i);
    lcd.setCursor(1, i % 2);       lcd.write(byte(0));
    lcd.setCursor(1, 1 - i % 2);   lcd.print(' ');
    lcd.setCursor(14, 1 - i % 2);  lcd.write(byte(0));
    lcd.setCursor(14, i % 2);      lcd.print(' ');

    playTone(song[i][0], dur * 9 / 10);
    delay(dur / 10);
  }
  allLeds(false);
}

// "charging the capacitor": bar fills, voltage climbs past the 50V rating
void chargeAnimation() {
  loadChargeChars();
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("CHARGING ");
  lcd.write(byte(5));
  const int cells = 16, steps = cells * 5;
  for (int s = 1; s <= steps; s++) {
    int cell = (s - 1) / 5, part = (s - 1) % 5;   // only redraw the cell that changes (fast)
    lcd.setCursor(cell, 1);
    lcd.write(byte(part));
    if (s % 2 == 0) {                              // voltage every 2nd step
      int volts = map(s, 0, steps, 0, 63);
      lcd.setCursor(11, 0);
      if (volts < 10) lcd.print(' ');
      lcd.print(volts); lcd.print("V ");
    }
    digitalWrite(PIN_LED[(s / 4) % 3], HIGH);
    playTone(300 + s * 15, 10);
    delay(5);
    allLeds(false);
  }
  for (int k = 0; k < 4; k++) {               // overvoltage warning blink
    if (k % 2 == 0) { centerPrint(0, "!!OVERVOLTAGE!!"); allLeds(true); playTone(2000, 120); delay(100); }
    else { centerPrint(0, ""); allLeds(false); delay(220); }
  }
  allLeds(false);
}

void reversePolarityAnimation() {
  lcd.clear();
  centerPrint(0, "REVERSING");
  for (int k = 0; k < 4; k++) {               // + and - swap sides
    lcd.setCursor(0, 1);
    lcd.print(k % 2 ? " -    LOL?    + " : " +  POLARITY  - ");
    playTone(k % 2 ? 900 : 700, 80);
    delay(170);
  }
  for (int n = 3; n >= 1; n--) {              // countdown with lightning
    lcd.clear();
    lcd.setCursor(7, 0); lcd.print(n);
    for (int k = 0; k < 4; k++) {
      lcd.setCursor(random(0, 16), 1); lcd.write(byte(5));
      allLeds(k % 2 == 0);
      playTone(1200 + (3 - n) * 400 + k * 80, 60);
      delay(50);
    }
    allLeds(false);
    delay(300);
  }
}

// jumps straight to the target at full servo speed (smooth, no steps)
// hold = true keeps the servo powered so the lid can't pull it back
void moveServo(int to, bool hold) {
  if (!lid.attached()) lid.attach(PIN_SERVO, 500, 2400);
  lid.write(to);
  delay(400);                 // give it time to get there
  if (!hold) lid.detach();
}

void fireworks(unsigned long ms) {
  loadFireworkChars();
  lcd.clear();
  unsigned long t0 = millis();
  int frame = 0;
  while (millis() - t0 < ms) {
    centerPrint(0, frame % 8 < 6 ? "HAPPY BIRTHDAY!" : "");
    lcd.setCursor(0, 1);
    for (int c = 0; c < 16; c++) {
      int r = random(0, 10);
      if (r < 2) lcd.write(byte(2));
      else if (r < 4) lcd.write(byte(1));
      else if (r < 5) lcd.write(byte(0));
      else lcd.print(' ');
    }
    frame++;
    delay(180);
  }
  centerPrint(0, "HAPPY BIRTHDAY!");
  lcd.setCursor(0, 1);
  for (int c = 0; c < 16; c++) { if (c % 3 == 1) lcd.write(byte(0)); else lcd.print(' '); }
}

void openCapacitor() {
  chargeAnimation();
  reversePolarityAnimation();
  moveServo(SERVO_OPEN, true);                         // pop! right after the 1
  digitalWrite(PIN_INNER, HIGH);
  playTone(NC5, 120); delay(20);
  playTone(NE5, 120); delay(20);
  playTone(NG5, 300);
  fireworks(5000);
  isOpen = true;
}

void showIdle() {
  loadSongChars();
  lcd.clear();
  centerPrint(0, "Press button");
  lcd.setCursor(7, 1); lcd.write(byte(0)); lcd.write(byte(0));
}

void closeCapacitor() {
  digitalWrite(PIN_INNER, LOW);
  moveServo(SERVO_CLOSED, false);
  isOpen = false;
  showIdle();
}

bool buttonPressed() {
  if (digitalRead(PIN_BUTTON) == LOW) {
    delay(30);
    if (digitalRead(PIN_BUTTON) == LOW) {
      while (digitalRead(PIN_BUTTON) == LOW) delay(5);
      return true;
    }
  }
  return false;
}

void setup() {
  for (int i = 0; i < 3; i++) pinMode(PIN_LED[i], OUTPUT);
  pinMode(PIN_INNER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_INNER, LOW);
  randomSeed(esp_random());
  buzzerInit();
  buzzerFreq(0);                 // start silent

  Wire.begin(21, 22);
  lcd.begin();   // use lcd.init(); with the Frank de Brabander library
  lcd.backlight();
  moveServo(SERVO_CLOSED, false);
  showIdle();
}

void loop() {
  if (buttonPressed()) {
    if (!isOpen) { playSong(); openCapacitor(); }
    else closeCapacitor();
  }
}
