#pragma once
#include <stdint.h>

// Hardware-independent timing and progression, serviced from the Arduino loop.
enum class Stage { Ready, Welcome, Learn, Practice, Exam, Saving, Success, SaveError };
const char* morseFor(char letter);
const char* stageLabel(Stage stage);
bool normalizeName(const char* name, char (&letters)[25]);
struct NameGame {
  Stage stage = Stage::Ready;
  char name[65]{}, letters[25]{}, distinct[25]{}, input[7]{};
  uint8_t speed = 12, repeats = 2, index = 0, round = 0;
  unsigned correct = 0, errors = 0, revision = 0;
  bool sounding = false;
  const char* feedback = "";
  bool start(const char* child, int wpm, int repetitions, uint32_t now);
  void reset();
  void tick(uint32_t now, bool down);
  void saved(bool ok, uint32_t now);
  bool accepting() const;
  char expected() const;
  unsigned total() const;
private:
  bool held = false, armed = false, demo = false;
  uint32_t edge = 0, since = 0, unit = 100, duration = 0, measured[5]{};
  uint8_t audioIndex = 0;
  void prompt(uint32_t now);
  void evaluate(uint32_t now);
};
