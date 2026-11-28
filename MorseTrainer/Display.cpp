#include "Trainer.h"
#include "EventMode.h"

namespace {
TFT_eSprite strip(&display);
uint8_t dirty = 0;
Control held = Control::None;
constexpr uint16_t canvas = 0xEF7E, ink = 0x1148, secondary = 0x4B2E, line = 0xCDBA;
constexpr uint16_t blue = 0x12FA, blueDown = 0x0A13, blueTint = 0xDEFF;
constexpr uint16_t green = 0x032B, greenTint = 0xD797, red = 0x9986, redTint = 0xFF1C;
constexpr uint16_t white = TFT_WHITE;

constexpr const char* titles[] = {"Morse-Trainer", "Freies Morsen", "Buchstabentraining",
                                  "Hörtraining", "Einstellungen", "Statistik", "Kalibrierung", "Namens-Challenge"};
struct Widget { Screen page; Control id; int row, x, width; };
constexpr Widget widgets[] = {
  {Screen::Menu, Control::Free, 1, 8, 304}, {Screen::Menu, Control::Letters, 2, 8, 304},
  {Screen::Menu, Control::Listening, 3, 8, 304}, {Screen::Menu, Control::Settings, 4, 8, 304},
  {Screen::Menu, Control::Stats, 5, 8, 110}, {Screen::Menu, Control::Event, 5, 124, 188},
  {Screen::Event, Control::EventKey, 5, 8, 304},
  {Screen::Settings, Control::Slower, 2, 8, 80}, {Screen::Settings, Control::Faster, 2, 232, 80},
  {Screen::Settings, Control::Calibrate, 4, 8, 304},
  {Screen::Listening, Control::Choice0, 2, 8, 149}, {Screen::Listening, Control::Choice1, 2, 163, 149},
  {Screen::Listening, Control::Choice2, 3, 8, 149}, {Screen::Listening, Control::Choice3, 3, 163, 149},
  {Screen::Listening, Control::ReplayOrNext, 5, 8, 304}
};
constexpr Widget back = {Screen::Menu, Control::Menu, 0, 238, 74};

bool enabled(Control c) {
  if (c == Control::EventKey) return challenge.accepting();
  if (c == Control::Slower) return wpm > minWpm;
  if (c == Control::Faster) return wpm < maxWpm;
  if (c == Control::ReplayOrNext) return !playing;
  if (c >= Control::Choice0 && c <= Control::Choice3) return !playing && verdict == Verdict::None;
  return true;
}

// The bundled FreeSans glyphs cover ASCII. Draw the two dots for the German
// umlauts at the same advance as the base letter, including for centered text.
void text(int x, int baseline, const char* s, uint16_t color = ink,
          const GFXfont& font = FreeSans9pt7b, bool centered = false) {
  int width = 0;
  if (centered) {
    for (const uint8_t* p = (const uint8_t*)s; *p; ++p) {
      uint8_t c = *p;
      if (c == 0xC3) { ++p; c = *p == 0xA4 ? 'a' : *p == 0xB6 ? 'o' : 'u'; }
      width += font.glyph[c - 32].xAdvance;
    }
    x -= width / 2;
  }
  strip.setFreeFont(&font);
  strip.setTextColor(color);
  strip.setCursor(x, baseline);
  for (const uint8_t* p = (const uint8_t*)s; *p; ++p) {
    uint8_t c = *p;
    if (c == 0xC3) {
      ++p;
      c = *p == 0xA4 ? 'a' : *p == 0xB6 ? 'o' : 'u';
      int mid = strip.getCursorX() + font.glyph[c - 32].xAdvance / 2;
      int y = baseline + font.glyph[c - 32].yOffset - 3;
      strip.fillRect(mid - 3, y, 2, 2, color);
      strip.fillRect(mid + 1, y, 2, 2, color);
    }
    strip.write(c);
  }
}

void card(int x, int w, uint16_t fill, uint16_t edge) {
  strip.fillRoundRect(x, 2, w, 36, 9, edge);
  strip.fillRoundRect(x + 1, 3, w - 2, 34, 8, fill);
}

void menuIcon(Control id, uint16_t fg, uint16_t tile) {
  strip.fillRoundRect(16, 7, 27, 26, 7, tile);
  switch (id) {
    case Control::Free:
      strip.fillCircle(23, 20, 2, fg);
      strip.fillRoundRect(28, 18, 9, 5, 2, fg);
      break;
    case Control::Letters: text(30, 26, "A", fg, FreeSansBold9pt7b, true); break;
    case Control::Listening:
      for (int i = 0; i < 5; ++i) {
        int h = 3 + 3 * (2 - abs(2 - i));
        strip.drawFastVLine(21 + i * 4, 20 - h, 2 * h + 1, fg);
      }
      break;
    case Control::Settings:
      for (int i = 0; i < 2; ++i) {
        strip.drawFastHLine(21, 16 + 8 * i, 17, fg);
        strip.fillCircle(26 + i * 6, 16 + 8 * i, 3, fg);
      }
      break;
    case Control::Stats:
      for (int i = 0; i < 3; ++i) strip.fillRect(21 + i * 6, 22 - i * 4, 4, 5 + i * 4, fg);
      break;
    default: break;
  }
}

void widget(const Widget& w) {
  bool down = held == w.id;
  if (screen == Screen::Menu) {
    if (w.row == 5) {
      bool event = w.id == Control::Event;
      card(w.x, w.width, down ? blueDown : event ? blue : white, event || down ? blue : line);
      text(w.x + w.width/2, 26, event ? "Namens-Challenge" : "Statistik",
           event || down ? white : ink, FreeSansBold9pt7b, true);
      return;
    }
    card(w.x, w.width, down ? blueTint : white, down ? blue : line);
    menuIcon(w.id, down ? white : blue, down ? blue : blueTint);
    text(56, 26, titles[w.row], ink, FreeSansBold9pt7b);
    strip.drawLine(291, 15, 296, 20, secondary);
    strip.drawLine(296, 20, 291, 25, secondary);
    return;
  }
  if (w.id == Control::EventKey && !challenge.accepting()) return;
  bool primary = w.id == Control::ReplayOrNext || w.id == Control::Calibrate || w.id == Control::EventKey;
  uint16_t fill = primary ? blue : white, edge = primary ? blue : line, fg = primary ? white : ink;
  char item[2] = {};
  const char* caption;
  if (w.id == Control::EventKey) caption = "Morsetaste";
  else if (w.id == Control::Calibrate) caption = "Touch kalibrieren";
  else if (w.id == Control::ReplayOrNext) caption = verdict == Verdict::None ? "Erneut hören" : "Nächstes Zeichen";
  else if (w.id == Control::Slower || w.id == Control::Faster) caption = w.id == Control::Slower ? "-" : "+";
  else {
    item[0] = alphabet[choices[int(w.id) - int(Control::Choice0)]];
    caption = item;
  }
  if (down) { fill = blueDown; edge = blueDown; fg = white; }
  else if (!enabled(w.id)) {
    fill = canvas; fg = secondary; edge = line;
    if (item[0] && verdict != Verdict::None) {
      if (item[0] == alphabet[target]) { fill = greenTint; edge = fg = green; }
      else if (item[0] == answer) { fill = redTint; edge = fg = red; }
    }
  }
  card(w.x, w.width, fill, edge);
  text(w.x + w.width / 2, 26, caption, fg, FreeSansBold9pt7b, true);
}

void header() {
  strip.fillSprite(ink);
  text(12, 27, titles[int(screen)], white, FreeSansBold9pt7b);
  if (screen == Screen::Menu) {
    char speed[12];
    snprintf(speed, sizeof(speed), "%d WPM", wpm);
    text(274, 26, speed, blueTint, FreeSans9pt7b, true);
  } else if (screen != Screen::Event || challenge.stage == Stage::Ready || challenge.stage == Stage::Success) {
    strip.fillRoundRect(back.x, 5, back.width, 30, 7, held == Control::Menu ? blueDown : blue);
    text(back.x + back.width / 2, 26, "Menü", white, FreeSans9pt7b, true);
  }
}

void showFeedback() {
  if (verdict == Verdict::None) return;
  bool ok = verdict == Verdict::Right;
  uint16_t fg = ok ? green : red;
  char result[48];
  if (!ok && screen == Screen::Listening)
    snprintf(result, sizeof(result), "FALSCH   %c   /   Gesucht: %c", answer, alphabet[target]);
  else snprintf(result, sizeof(result), "%s   %c", ok ? "RICHTIG" : "FALSCH", answer);
  card(8, 304, ok ? greenTint : redTint, fg);
  text(22, 26, result, fg, FreeSansBold9pt7b);
}

void showKeying(int row) {
  if (row == 1) {
    if (screen == Screen::Free) text(14, 28, "Morse-Eingabe", ink, FreeSansBold9pt7b);
    else {
      card(8, 304, blueTint, line);
      text(20, 26, "Zielzeichen", secondary);
      char ch[] = {alphabet[target], 0};
      text(282, 29, ch, blueDown, FreeSansBold12pt7b, true);
    }
  }
  if (row == 2) {
    card(8, 304, white, line);
    text(20, 26, "Code", secondary);
    int x = 96;
    for (const char* p = code; *p; ++p) {
      if (*p == '.') { strip.fillCircle(x + 4, 20, 4, blue); x += 16; }
      else if (*p == '-') { strip.fillRoundRect(x, 16, 23, 9, 4, blue); x += 31; }
      else text(x, 26, "+", red);
    }
  }
  if (row == 3) text(14, 28, screen == Screen::Free ? "Dekodierter Text" : "Auswertung", ink, FreeSansBold9pt7b);
  if (screen == Screen::Free && row >= 4) {
    // Both strips form one continuous text field, with rounded outer corners.
    strip.fillRoundRect(8, row == 4 ? 2 : -38, 304, 76, 9, white);
    size_t offset = (row - 4) * textColumns;
    char s[textColumns + 1]{};
    if (strlen(freeText) > offset) strncpy(s, freeText + offset, textColumns);
    text(18, 26, s, ink, FreeMono9pt7b);
  }
  if (screen == Screen::Letters && row == 4) showFeedback();
  if (screen == Screen::Letters && row == 5) text(14, 26, "Mit dem Taster morsen", secondary);
}

void showStats(int row) {
  if (row == 1 || row == 3) text(14, 29, titles[row == 1 ? 2 : 3], ink, FreeSansBold9pt7b);
  if (row != 2 && row != 4) return;
  Score score = row == 2 ? letterScore : listeningScore;
  for (int i = 0; i < 2; ++i) {
    int x = i ? 163 : 8;
    card(x, 149, white, line);
    strip.drawFastVLine(x + 6, 11, 18, i ? red : green);
    char count[12];
    snprintf(count, sizeof(count), "%lu", (unsigned long)(i ? score.wrong : score.right));
    // Also fits a ten-digit counter beside its label.
    strip.setTextColor(i ? red : green);
    strip.drawString(i ? "Falsch" : "Richtig", x + 12, 11, 2);
    strip.drawRightString(count, x + 141, 11, 2);
  }
}

void showCalibration(int row) {
  if (row == 1) text(160, 27, "Touchkalibrierung", ink, FreeSansBold12pt7b, true);
  if (row == 2) {
    for (int i = 0; i < 4; ++i)
      strip.fillRoundRect(68 + 47 * i, 16, 43, 7, 3, i <= calPoint ? blue : line);
  }
  if (row == 3) text(160, 26, "Kreuz antippen und loslassen", ink, FreeSans9pt7b, true);
  if (row == 4) text(160, 23, calMessage, red, FreeSans9pt7b, true);
  if (row == crossY[calPoint] / 40) {
    int x = crossX[calPoint], y = crossY[calPoint] % 40;
    strip.fillCircle(x, y, 15, blueTint);
    strip.drawCircle(x, y, 10, blue);
    strip.drawFastHLine(x - 14, y, 29, ink);
    strip.drawFastVLine(x, y - 14, 29, ink);
    strip.fillCircle(x, y, 2, blue);
  }
}

void showEvent(int row) {
  const NameGame& g = challenge;
  if (g.stage == Stage::Ready) {
    if (row == 1) text(14, 27, eventNetwork() == NetworkState::Online ? "Bereit für den Web-Start" :
        eventNetwork() == NetworkState::Failed ? "WLAN-Start fehlgeschlagen" : "WLAN startet ...", ink, FreeSansBold9pt7b);
    if (row == 2) { text(14, 26, "WLAN", secondary); text(92, 26, eventSsid); }
    if (row == 3) { text(14, 26, "Passwort", secondary); text(112, 26, eventPassword, ink, FreeMono9pt7b); }
    if (row == 4) text(14, 26, "Browser: http://192.168.4.1", blueDown);
    return;
  }
  if (row == 1) text(14, 27, stageLabel(g.stage), ink, FreeSansBold9pt7b);
  if (g.stage == Stage::Success) {
    if (row == 2) {
      strip.drawCircle(140, 12, 8, blueDown); strip.drawCircle(180, 12, 8, blueDown);
      strip.fillRoundRect(141, 3, 38, 23, 8, 0xFDC0);
      strip.fillRect(157, 24, 6, 9, blueDown); strip.fillRoundRect(146, 32, 28, 4, 2, blueDown);
    }
    if (row == 3) text(160, 27, "Das hast du geschafft!", green, FreeSansBold9pt7b, true);
    if (row == 4) text(160, 26, g.letters, ink, FreeMono9pt7b, true);
    return;
  }
  if (g.stage == Stage::Welcome) {
    if (row == 2) text(14, 26, "Hallo,", blueDown);
    if (row == 3) text(14, 27, g.letters, ink, FreeMono9pt7b);
    return;
  }
  if (g.stage == Stage::Saving || g.stage == Stage::SaveError) {
    if (row == 3) text(14, 26, g.stage == Stage::Saving ? "Einen Moment ..." : "Bitte im Browser prüfen.");
    return;
  }
  char s[48];
  if (row == 2) {
    if (g.stage == Stage::Exam) snprintf(s, sizeof(s), "Zeichen %u von %u", g.index+1, unsigned(strlen(g.letters)));
    else snprintf(s, sizeof(s), "%c     %s", g.expected(), morseFor(g.expected()));
    text(14, 28, s, blueDown, FreeSansBold12pt7b);
  }
  if (row == 3 && g.stage == Stage::Practice) text(14, 26, g.letters, ink, FreeMono9pt7b);
  else if (row == 3) {
    snprintf(s, sizeof(s), "%u / %u     %s", g.correct, g.total(), g.accepting() ? g.input : "Hör zu ...");
    text(14, 26, s, secondary);
  }
  if (row == 4) text(14, 26, g.feedback, ink);
}
}

Control controlAt(int x, int y) {
  if (x < 0 || x >= 320 || y < 0 || y >= 240 || screen == Screen::Calibration) return Control::None;
  int row = y / 40;
  if (screen != Screen::Menu && row == 0 && x >= back.x && x < back.x + back.width &&
      (screen != Screen::Event || challenge.stage == Stage::Ready || challenge.stage == Stage::Success)) return Control::Menu;
  for (const Widget& w : widgets)
    if (w.page == screen && w.row == row && x >= w.x && x < w.x + w.width && enabled(w.id)) return w.id;
  return Control::None;
}

void highlight(Control control) {
  if (held == control) return;
  if (held == Control::Menu || control == Control::Menu) invalidate(1);
  for (const Widget& w : widgets)
    if (w.page == screen && (w.id == held || w.id == control)) invalidate(1 << w.row);
  held = control;
}

void beginUi() {
  strip.setColorDepth(16);
  strip.createSprite(320, 40);
  strip.setTextWrap(false);
}

void invalidate(uint8_t rows) { dirty |= rows; }

void paintNextRow() {
  if (!dirty) return;
  int row = 0;
  while (!(dirty & (1 << row))) ++row;
  dirty &= ~(1 << row);
  strip.fillSprite(canvas);
  if (screen == Screen::Calibration) showCalibration(row);
  else if (row == 0) header();
  else {
    switch (screen) {
      case Screen::Free: case Screen::Letters: showKeying(row); break;
      case Screen::Listening:
        if (row == 1) text(14, 27, playing ? "Zeichen wird gespielt ..." :
            verdict == Verdict::None ? "Welches Zeichen war es?" : "Deine Antwort", ink, FreeSansBold9pt7b);
        if (row == 4) showFeedback();
        break;
      case Screen::Settings:
        if (row == 1) text(14, 28, "Morsegeschwindigkeit", ink, FreeSansBold9pt7b);
        if (row == 2) {
          char s[12];
          snprintf(s, sizeof(s), "%d WPM", wpm);
          text(160, 28, s, blueDown, FreeSansBold12pt7b, true);
        }
        if (row == 3) text(160, 23, "Wörter pro Minute", secondary, FreeSans9pt7b, true);
        break;
      case Screen::Stats: showStats(row); break;
      case Screen::Event: showEvent(row); break;
      default: break;
    }
    for (const Widget& w : widgets) if (w.page == screen && w.row == row) widget(w);
  }
  strip.pushSprite(0, row * 40);
}
