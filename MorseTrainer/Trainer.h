#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Preferences.h>

enum class Screen { Menu, Free, Letters, Listening, Settings, Stats, Calibration, Event };
enum class Verdict { None, Right, Wrong };
enum class Control { None, Menu, Free, Letters, Listening, Settings, Stats, Slower,
                     Faster, Calibrate, Choice0, Choice1, Choice2, Choice3, ReplayOrNext, Event, EventKey };

constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
constexpr uint8_t symbolCount = sizeof(alphabet) - 1;
constexpr int minWpm = 5, maxWpm = 40;
constexpr int textColumns = 24;

struct Score {
  uint32_t right;
  uint32_t wrong;
};

extern TFT_eSPI display;
extern Preferences prefs;
extern Screen screen;
extern int wpm;
extern Score letterScore, listeningScore;
extern char code[7], freeText[2 * textColumns + 1], answer;
extern uint8_t target, choices[4];
extern Verdict verdict;
extern bool playing;

void openScreen(Screen next);
void activate(Control control);
Control controlAt(int x, int y);
void highlight(Control control);
void beginUi();
void invalidate(uint8_t rows = 0x3f);
void paintNextRow();

bool loadCalibration();
void beginCalibration();
void pollTouch(uint32_t now);
extern const int crossX[4], crossY[4];
extern uint8_t calPoint;
extern const char* calMessage;
