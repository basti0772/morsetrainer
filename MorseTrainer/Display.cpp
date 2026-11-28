#include "Trainer.h"

namespace {
// One opaque 320 x 40 strip keeps SPI updates short and avoids visible erases.
TFT_eSprite strip(&display);
uint8_t dirty = 0;
constexpr uint16_t bg = 0x0863, panel = 0x1948, accent = 0x5EBB, muted = 0xAE18;
constexpr uint16_t good = 0x87D1, bad = 0xFC2E;
// Built-in GLCD font uses CP437 for German umlauts.
constexpr const char* titles[] = {"Morse-Trainer", "Freies Morsen", "Buchstabentraining",
                                  "H\224rtraining", "Einstellungen", "Statistik"};

void label(int x, int y, const char* s, uint16_t color = TFT_WHITE, int size = 2) {
  strip.setTextSize(size);
  strip.setTextColor(color);
  strip.setCursor(x, y);
  strip.print(s);
}

void button(int x, int w, const char* s, bool enabled = true) {
  strip.fillRoundRect(x + 3, 2, w - 6, 36, 6, panel);
  label(x + (w - int(strlen(s)) * 12) / 2, 12, s, enabled ? TFT_WHITE : muted);
}

void showCalibration(int row) {
  if (row == 1) label(12, 12, "Touchkalibrierung", accent);
  if (row == 2) {
    char count[] = "Kreuz 1 von 4 antippen";
    count[6] += calPoint;
    label(12, 12, count);
  }
  if (row == 3) label(12, 12, "Danach loslassen.", muted);
  if (row == 4) label(10, 14, calMessage, bad, 1);
  if (row == crossY[calPoint] / 40) {
    int x = crossX[calPoint], y = crossY[calPoint] % 40;
    strip.drawCircle(x, y, 9, accent);
    strip.drawFastHLine(x - 14, y, 29, TFT_WHITE);
    strip.drawFastVLine(x, y - 14, 29, TFT_WHITE);
  }
}

void showFeedback() {
  if (verdict == Verdict::None) return;
  char result[28];
  if (verdict == Verdict::Wrong && screen == Screen::Listening) {
    snprintf(result, sizeof(result), "FALSCH %c  |  Gesucht: %c", answer, alphabet[target]);
  } else {
    snprintf(result, sizeof(result), "%s  %c", verdict == Verdict::Right ? "RICHTIG" : "FALSCH", answer);
  }
  label(12, 12, result, verdict == Verdict::Right ? good : bad);
}

void showKeying(int row) {
  if (row == 1) {
    if (screen == Screen::Free) label(12, 12, "Morsecode", muted);
    else {
      label(12, 12, "Zielzeichen", muted);
      char ch[] = {alphabet[target], 0};
      label(166, 5, ch, accent, 4);
    }
  }
  if (row == 2) {
    label(12, 12, "Code", muted);
    label(88, 4, code, TFT_WHITE, 4);
  }
  if (screen == Screen::Letters) {
    if (row == 3) label(12, 12, "Auswertung", muted);
    if (row == 4) showFeedback();
    if (row == 5) label(12, 12, "Mit dem Taster morsen", muted);
  } else {
    if (row == 3) label(12, 12, "Dekodierter Text", accent);
    if (row >= 4) {
      char line[textColumns + 1]{};
      size_t offset = (row - 4) * textColumns;
      if (strlen(freeText) > offset) strncpy(line, freeText + offset, textColumns);
      label(12, 12, line);
    }
  }
}

void showListening(int row) {
  if (row == 1) label(12, 12, playing ? "Zeichen wird gespielt ..." :
                         verdict == Verdict::None ? "Welches Zeichen war es?" : "Deine Antwort", accent);
  if (row == 2 || row == 3) {
    for (int col = 0; col < 2; ++col) {
      char item[] = {alphabet[choices[(row - 2) * 2 + col]], 0};
      button(160 * col, 160, item, !playing && verdict == Verdict::None);
    }
  }
  if (row == 4) showFeedback();
  if (row == 5) button(0, 320, verdict == Verdict::None ? "Erneut h\224ren" : "N\204chstes Zeichen", !playing);
}

void showSettings(int row) {
  if (row == 1) label(12, 12, "Morsegeschwindigkeit", accent);
  if (row == 2) {
    char value[12];
    snprintf(value, sizeof(value), "%d WPM", wpm);
    label(122, 12, value);
    button(0, 100, "-", wpm > minWpm);
    button(220, 100, "+", wpm < maxWpm);
  }
  if (row == 3) label(12, 12, "W\224rter pro Minute", muted);
  if (row == 4) button(0, 320, "Touch kalibrieren");
}

void showStats(int row) {
  if (row == 1 || row == 3) label(12, 12, titles[row == 1 ? 2 : 3], accent);
  if (row == 2 || row == 4) {
    Score score = row == 2 ? letterScore : listeningScore;
    char count[16];
    label(12, 1, "RICHTIG", muted, 1);
    label(170, 1, "FALSCH", muted, 1);
    snprintf(count, sizeof(count), "%lu", (unsigned long)score.right);
    label(12, 15, count, good);
    snprintf(count, sizeof(count), "%lu", (unsigned long)score.wrong);
    label(170, 15, count, bad);
  }
}
}

void beginUi() {
  strip.setColorDepth(8);
  strip.createSprite(320, 40);
  strip.setTextWrap(false);
  strip.setAttribute(UTF8_SWITCH, false);
}

void invalidate(uint8_t rows) { dirty |= rows; }

void paintNextRow() {
  if (!dirty) return;
  int row = 0;
  while (!(dirty & (1 << row))) ++row;
  dirty &= ~(1 << row);
  strip.fillSprite(bg);
  if (screen == Screen::Calibration) {
    showCalibration(row);
  } else if (row == 0) {
    label(10, 12, titles[int(screen)], accent);
    if (screen != Screen::Menu) button(236, 84, "Men\201");
  } else {
    switch (screen) {
      case Screen::Menu: button(0, 320, titles[row]); break;
      case Screen::Free: case Screen::Letters: showKeying(row); break;
      case Screen::Listening: showListening(row); break;
      case Screen::Settings: showSettings(row); break;
      case Screen::Stats: showStats(row); break;
      default: break;
    }
  }
  strip.pushSprite(0, row * 40);
}
