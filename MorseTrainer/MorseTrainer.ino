#include "Trainer.h"
#include "EventMode.h"

constexpr uint8_t buttonPin = 21, buzzerPin = 22;
constexpr uint32_t debounceMs = 20;


TFT_eSPI display;
Preferences prefs;
Screen screen = Screen::Menu;
int wpm = 12;
Score letterScore{}, listeningScore{};
char code[7]{}, freeText[2 * textColumns + 1]{}, answer = 0;
uint8_t target = 0, choices[4]{};
Verdict verdict = Verdict::None;

bool rawPressed = false, pressed = false, recording = false;
bool pendingLetter = false, pendingSpace = false;
uint32_t rawSince = 0, pressedAt = 0, releasedAt = 0;

bool playing = false, playbackTone = false;
uint8_t playIndex = 0;
uint32_t phaseStart = 0, phaseMs = 0;

uint32_t unitMs() { return (1200u + wpm / 2) / wpm; }

void updateBuzzer() {
  digitalWrite(buzzerPin, (screen == Screen::Event ? challenge.sounding : pressed || playbackTone) ? HIGH : LOW);
}

void startPlayback() {
  playing = true;
  playbackTone = false;
  playIndex = 0;
  phaseStart = millis();
  phaseMs = 250;  // Allow time to release the touch before the first tone.
  updateBuzzer();
  invalidate(0x3e);
}

void servicePlayback(uint32_t now) {
  if (!playing || now - phaseStart < phaseMs) return;
  phaseStart = now;
  if (playbackTone) {
    playbackTone = false;
    ++playIndex;
    if (morseFor(alphabet[target])[playIndex] == '\0') {
      playing = false;
      invalidate(0x3e);
    }
    phaseMs = unitMs();
  } else {
    playbackTone = true;
    phaseMs = (morseFor(alphabet[target])[playIndex] == '.' ? 1 : 3) * unitMs();
  }
  updateBuzzer();
}

void newListeningRound() {
  target = (target + random(1, symbolCount)) % symbolCount;
  uint8_t pool[symbolCount];
  for (uint8_t i = 0; i < symbolCount; ++i) pool[i] = i;
  pool[target] = pool[0];  // Slots 1..35 now contain every distractor once.
  choices[0] = target;
  for (int i = 1; i < 4; ++i) {
    int k = random(i, symbolCount);
    choices[i] = pool[k];
    pool[k] = pool[i];
  }
  int k = random(4);
  choices[0] = choices[k];
  choices[k] = target;
  verdict = Verdict::None;
  startPlayback();
}

void openScreen(Screen next) {
  if (screen == Screen::Event) leaveEvent();
  screen = next;
  if (next == Screen::Event) enterEvent();
  playing = playbackTone = false;
  updateBuzzer();
  recording = pendingLetter = pendingSpace = false;
  code[0] = '\0';
  verdict = Verdict::None;
  if (next == Screen::Letters) target = random(symbolCount);
  if (next == Screen::Listening) newListeningRound();
  if (next == Screen::Calibration) beginCalibration();
  invalidate();
}

void scoreAnswer(Score& score, const char* storageKey, char entered) {
  answer = entered;
  verdict = answer == alphabet[target] ? Verdict::Right : Verdict::Wrong;
  if (verdict == Verdict::Right) ++score.right;
  else ++score.wrong;
  prefs.putBytes(storageKey, &score, sizeof(score));
}

void appendText(char ch) {
  size_t n = strlen(freeText);
  if (n == 2 * textColumns) {
    memmove(freeText, freeText + textColumns, textColumns);
    n = textColumns;
  }
  freeText[n] = ch;
  freeText[n + 1] = '\0';
  invalidate(0x30);
}

void finishLetter() {
  char decoded = '?';
  for (uint8_t i = 0; i < symbolCount; ++i) {
    if (strcmp(code, morseFor(alphabet[i])) == 0) { decoded = alphabet[i]; break; }
  }
  pendingLetter = false;
  if (screen == Screen::Free) {
    appendText(decoded);
    pendingSpace = true;
  } else {
    scoreAnswer(letterScore, "letters", decoded);
    if (verdict == Verdict::Right) target = (target + random(1, symbolCount)) % symbolCount;
    invalidate(0x32);
  }
}

void serviceKey(uint32_t now) {
  bool sample = digitalRead(buttonPin) == LOW;
  if (sample != rawPressed) {
    rawPressed = sample;
    rawSince = now;
  }
  // Use the start of a candidate edge so debounce cannot split a letter.
  uint32_t gap = (rawPressed ? rawSince : now) - releasedAt;
  if (!pressed && pendingLetter && gap >= 3 * unitMs()) finishLetter();
  if (rawPressed == pressed || now - rawSince < debounceMs) return;
  pressed = rawPressed;
  updateBuzzer();
  if (pressed) {
    recording = screen == Screen::Free || screen == Screen::Letters;
    if (!recording) return;
    pressedAt = rawSince;
    if (!pendingLetter) {
      if (pendingSpace && gap >= 7 * unitMs()) appendText(' ');
      pendingSpace = false;
      code[0] = '\0';
      verdict = Verdict::None;
      invalidate(0x14);
    }
  } else if (recording) {
    recording = false;
    releasedAt = rawSince;
    size_t n = strlen(code);
    if (n < 6) {
      code[n] = n == 5 ? '+' : (releasedAt - pressedAt < 2 * unitMs() ? '.' : '-');
      code[n + 1] = '\0';
    }
    pendingLetter = true;
    invalidate(0x04);
  }
}

void activate(Control control) {
  switch (control) {
    case Control::Menu: openScreen(Screen::Menu); break;
    case Control::Event: openScreen(Screen::Event); break;
    case Control::EventKey: break;
    case Control::Free: openScreen(Screen::Free); break;
    case Control::Letters: openScreen(Screen::Letters); break;
    case Control::Listening: openScreen(Screen::Listening); break;
    case Control::Settings: openScreen(Screen::Settings); break;
    case Control::Stats: openScreen(Screen::Stats); break;
    case Control::Calibrate: openScreen(Screen::Calibration); break;
    case Control::Slower:
    case Control::Faster:
      wpm = constrain(wpm + (control == Control::Slower ? -1 : 1), minWpm, maxWpm);
      prefs.putUChar("wpm", wpm);
      invalidate(0x04);
      break;
    case Control::ReplayOrNext:
      if (verdict == Verdict::None) startPlayback();
      else newListeningRound();
      break;
    case Control::Choice0: case Control::Choice1:
    case Control::Choice2: case Control::Choice3:
      scoreAnswer(listeningScore, "listening", alphabet[choices[int(control) - int(Control::Choice0)]]);
      invalidate(0x3e);
      break;
    case Control::None: break;
  }
}

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  Serial.begin(115200);
  prefs.begin("morse-trainer", false);
  wpm = constrain(int(prefs.getUChar("wpm", 12)), minWpm, maxWpm);
  if (prefs.getBytesLength("letters") == sizeof(Score))
    prefs.getBytes("letters", &letterScore, sizeof(Score));
  if (prefs.getBytesLength("listening") == sizeof(Score))
    prefs.getBytes("listening", &listeningScore, sizeof(Score));
  display.init();
  display.setRotation(3);
  beginUi();
  openScreen(loadCalibration() ? Screen::Menu : Screen::Calibration);
  Serial.println(screen == Screen::Menu ? "Morse-Trainer: Menue bereit" :
                                         "Morse-Trainer: Touchkalibrierung bereit");
}

void loop() {
  uint32_t now = millis();
  serviceKey(now);
  servicePlayback(now);
  pollTouch(now);
  if (screen == Screen::Event) {
    bool oldTone = challenge.sounding;
    serviceEvent(now, pressed);
    if (oldTone != challenge.sounding) updateBuzzer();
  }
  paintNextRow();
}
