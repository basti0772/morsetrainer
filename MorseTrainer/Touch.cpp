#include "Trainer.h"
#include <math.h>
#include "EventMode.h"

const int crossX[4] = {18, 301, 18, 301};
const int crossY[4] = {20, 20, 220, 220};
uint8_t calPoint = 0;
const char* calMessage = "";

namespace {
struct Point { int16_t x, y; };
struct Calibration { Point origin, right, bottom; };
Calibration active{}, candidate{};
bool haveCalibration = false;
Point lastSample{};
uint32_t sampledAt = 0, lastContact = 0;
int samples = 0, sumX = 0, sumY = 0;
bool latched = false;
Control contact = Control::None;
uint8_t outsideSamples = 0;

int32_t determinant(const Calibration& c) {
  return (c.right.x - c.origin.x) * (c.bottom.y - c.origin.y)
       - (c.right.y - c.origin.y) * (c.bottom.x - c.origin.x);
}

bool valid(const Calibration& c) {
  for (Point p : {c.origin, c.right, c.bottom}) {
    if (p.x < 0 || p.x > 4095 || p.y < 0 || p.y > 4095) return false;
  }
  return abs(determinant(c)) > 1000000;
}

Point toScreen(const Calibration& c, Point raw) {
  int dx = raw.x - c.origin.x, dy = raw.y - c.origin.y;
  float det = determinant(c);
  float u = (dx * (c.bottom.y - c.origin.y) - dy * (c.bottom.x - c.origin.x)) / det;
  float v = ((c.right.x - c.origin.x) * dy - (c.right.y - c.origin.y) * dx) / det;
  return {int16_t(lroundf(crossX[0] + u * (crossX[1] - crossX[0]))),
          int16_t(lroundf(crossY[0] + v * (crossY[2] - crossY[0])))};
}

void capturePoint(Point p) {
  switch (calPoint) {
    case 0: candidate.origin = p; break;
    case 1: candidate.right = p; break;
    case 2: candidate.bottom = p; break;
    case 3: {
      if (valid(candidate)) {
        Point check = toScreen(candidate, p);
        if (abs(check.x - crossX[3]) <= 15 && abs(check.y - crossY[3]) <= 15) {
          if (prefs.putBytes("touch-r3-v1", &candidate, sizeof(candidate)) == sizeof(candidate)) {
            Screen next = haveCalibration ? Screen::Settings : Screen::Menu;
            active = candidate;
            haveCalibration = true;
            openScreen(next);
            return;
          }
          calMessage = "Speicherfehler. Neu tippen.";
          calPoint = 0;
          invalidate();
          return;
        }
      }
      calMessage = "Ungenau. Bitte wiederholen.";
      calPoint = 0;
      invalidate();
      return;
    }
  }
  ++calPoint;
  calMessage = "";
  invalidate(0x35);  // Old/new cross, progress and feedback.
}
}

bool loadCalibration() {
  const char* key = "touch-r3-v1";
  haveCalibration = prefs.getBytesLength(key) == sizeof(active)
      && prefs.getBytes(key, &active, sizeof(active)) == sizeof(active) && valid(active);
  return haveCalibration;
}

void beginCalibration() {
  calPoint = 0;
  calMessage = "";
}

void pollTouch(uint32_t now) {
  if (now - sampledAt < 8) return;
  sampledAt = now;
  const int pressure = display.getTouchRawZ();
  if (pressure < (latched ? 200 : 350)) {
    samples = 0;
    if (latched && now - lastContact >= (contact == Control::EventKey ? 16u : 45u)) {
      latched = false;
      highlight(Control::None);
      if (contact == Control::EventKey) eventTouch(false);
      else if (contact != Control::Menu || screen != Screen::Event || challenge.stage == Stage::Ready || challenge.stage == Stage::Success) activate(contact);
      contact = Control::None;
    }
    return;
  }
  lastContact = now;
  if (latched && contact == Control::None) return;
  uint16_t x, y;
  display.getTouchRaw(&x, &y);
  if (latched) {
    Point hit = toScreen(active, {int16_t(x), int16_t(y)});
    if (controlAt(hit.x, hit.y) == contact) outsideSamples = 0;
    else if (++outsideSamples >= 3) {
      if (contact == Control::EventKey) eventTouch(false);
      contact = Control::None;
      highlight(Control::None);
    }
    return;
  }
  if (!samples || abs(int(x) - lastSample.x) > 65 || abs(int(y) - lastSample.y) > 65) {
    sumX = sumY = samples = 0;
  }
  lastSample = {int16_t(x), int16_t(y)};
  sumX += x;
  sumY += y;
  if (++samples < (screen == Screen::Event && challenge.accepting() ? 2 : 4)) return;
  latched = true;
  Point raw{int16_t(sumX / samples), int16_t(sumY / samples)};
  samples = 0;
  if (screen == Screen::Calibration) {
    capturePoint(raw);
  } else {
    Point hit = toScreen(active, raw);
    contact = controlAt(hit.x, hit.y);
    outsideSamples = 0;
    if (contact == Control::EventKey) eventTouch(true);
    highlight(contact);
  }
}
