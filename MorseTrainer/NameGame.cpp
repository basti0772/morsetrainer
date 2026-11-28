#include "NameGame.h"
#include <algorithm>
#include <cstring>

namespace {
constexpr const char* codes[] = {
  ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---",
  "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
  "..-", "...-", ".--", "-..-", "-.--", "--..",
  "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----."
};
}
const char* morseFor(char c) {
  if (c >= 'A' && c <= 'Z') return codes[c-'A'];
  if (c >= '0' && c <= '9') return codes[26+c-'0'];
  return "";
}

bool normalizeName(const char* name, char (&letters)[25]) {
  size_t n = 0;
  if (!name || strlen(name) > 64) return false;
  for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
    char c = *p;
    const char* expansion = nullptr;
    if (*p == 0xC3 && p[1]) {
      uint8_t v = *++p;
      if (v == 0x9F) expansion = "SS";
      else {
        v |= 0x20;
        if (v == 0xA4) expansion = "AE";
        else if (v == 0xB6) expansion = "OE";
        else if (v == 0xBC) expansion = "UE";
        else if (v >= 0xA0 && v <= 0xA5) c = 'A';
        else if (v == 0xA7) c = 'C';
        else if (v >= 0xA8 && v <= 0xAB) c = 'E';
        else if (v >= 0xAC && v <= 0xAF) c = 'I';
        else if (v == 0xB1) c = 'N';
        else if (v >= 0xB2 && v <= 0xB5) c = 'O';
        else if (v >= 0xB9 && v <= 0xBB) c = 'U';
        else if (v == 0xBD || v == 0xBF) c = 'Y';
        else return false;
      }
    } else if (c == ' ' || c == '-' || c == '\'') {
      if (!n || !p[1]) return false;
      continue;
    } else if (c >= 'a' && c <= 'z') c -= 'a'-'A';
    else if (c < 'A' || c > 'Z') return false;
    if (expansion) {
      if (n+2 > 24) return false;
      letters[n++] = expansion[0]; letters[n++] = expansion[1];
    } else {
      if (n == 24) return false;
      letters[n++] = c;
    }
  }
  letters[n] = 0;
  return n != 0;
}

const char* stageLabel(Stage stage) {
  static const char* labels[] = {"Bereit", "Willkommen", "Buchstaben lernen", "Namen üben",
    "Abschlussprüfung", "Ergebnis speichern", "Bestanden", "Speichern fehlgeschlagen"};
  return labels[int(stage)];
}

void NameGame::reset() {
  unsigned next = revision + 1;
  *this = NameGame{};
  revision = next;
}
bool NameGame::start(const char* child, int wpm, int repetitions, uint32_t now) {
  if ((stage != Stage::Ready && stage != Stage::Success) || wpm < 5 || wpm > 40 ||
      repetitions < 1 || repetitions > 10) return false;
  char normalized[25];
  if (!normalizeName(child, normalized)) return false;
  reset();
  strcpy(name, child);
  strcpy(letters, normalized);
  for (const char* p = letters; *p; ++p)
    if (!strchr(distinct, *p)) distinct[strlen(distinct)] = *p;
  speed = wpm; repeats = repetitions;
  unit = 1200 / speed;
  stage = Stage::Welcome; since = now;
  return true;
}
unsigned NameGame::total() const { return strlen(distinct)*repeats + 2*strlen(letters); }
char NameGame::expected() const { return stage == Stage::Learn ? distinct[index] : letters[index]; }
bool NameGame::accepting() const {
  return !demo && (stage == Stage::Learn || stage == Stage::Practice || stage == Stage::Exam);
}
void NameGame::prompt(uint32_t now) {
  demo = stage == Stage::Learn;
  sounding = held = armed = false;
  input[0] = 0;
  audioIndex = 0;
  duration = 300;
  since = now;
  ++revision;
}
void NameGame::evaluate(uint32_t now) {
  const char* wanted = morseFor(expected());
  if (strcmp(input, wanted)) {
    ++errors;
    feedback = "Fast! Versuch es noch mal.";
    prompt(now);
    return;
  }
  // Estimate this child's dot length only from a correctly recognised letter.
  size_t count = strlen(input);
  uint32_t sum = 0, nominal = 1200 / speed;
  for (size_t i = 0; i < count; ++i) sum += measured[i] / (input[i] == '-' ? 3 : 1);
  uint32_t estimate = std::max(nominal/2, std::min(2*nominal, uint32_t(sum/count)));
  unit = (3*unit + estimate)/4;
  ++correct;
  feedback = "Gut gemacht!";
  if (stage != Stage::Learn || ++round == repeats) { ++index; round = 0; }
  if (index == strlen(stage == Stage::Learn ? distinct : letters)) {
    index = 0;
    if (stage == Stage::Learn) stage = Stage::Practice;
    else if (stage == Stage::Practice) stage = Stage::Exam;
    else stage = Stage::Saving;
  }
  prompt(now);
}
void NameGame::saved(bool ok, uint32_t now) {
  if (stage != Stage::Saving) return;
  stage = ok ? Stage::Success : Stage::SaveError;
  since = now;
  ++revision;
}
void NameGame::tick(uint32_t now, bool down) {
  if (stage == Stage::Welcome && now-since >= 1600) {
    stage = Stage::Learn;
    prompt(now);
  }
  if (stage == Stage::Success) {
    uint32_t t = now-since;
    sounding = t < 110 || (t >= 200 && t < 310) || (t >= 400 && t < 750);
    return;
  }
  if (demo) {
    if (now-since < duration) return;
    since = now;
    const char* sequence = morseFor(expected());
    uint32_t beat = 1200 / speed;
    if (!sounding) {
      sounding = true;
      duration = (sequence[audioIndex] == '.' ? 1 : 3)*beat;
    } else {
      sounding = false;
      duration = beat;
      if (!sequence[++audioIndex]) { demo = false; ++revision; }
    }
    return;
  }
  if (!accepting()) return;
  // Ignore a key already held when a prompt or demonstration ends.
  if (!armed) { if (!down) armed = true; return; }
  // Allow a hesitant learner extra time inside an unfinished character.
  // During the exam the boundary depends only on the child's measured tempo.
  size_t entered = strlen(input);
  const char* wanted = morseFor(expected());
  bool incomplete = stage != Stage::Exam && entered < strlen(wanted) && !strncmp(input, wanted, entered);
  uint32_t gap = incomplete ? std::max<uint32_t>(210, 5*unit) : 3*unit;
  if (!held && entered && now-edge >= gap) {
    evaluate(now);
    if (!down || !accepting()) return;
    armed = true; // This edge starts the next character at the pause boundary.
  }
  if (down == held) return;
  held = sounding = down;
  if (!down) {
    uint32_t pulse = now-edge;
    size_t n = strlen(input);
    if (pulse >= 15 && n < 6) {
      if (n < 5) measured[n] = std::min<uint32_t>(pulse, 3000);
      input[n] = n == 5 ? '+' : pulse < 2*unit ? '.' : '-';
      input[n+1] = 0;
      ++revision;
    }
  }
  edge = now;
}
