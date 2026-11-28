#include "Trainer.h"
#include "EventMode.h"
#include <atomic>
#include <esp_random.h>

NameGame challenge;
const char eventSsid[] = "Morse-Challenge";
char eventPassword[12]{};
namespace {
TaskHandle_t worker = nullptr;
std::atomic<bool> enabled{false};
std::atomic<NetworkState> network{NetworkState::Starting};
portMUX_TYPE guard = portMUX_INITIALIZER_UNLOCKED;
NameGame snapshot;
bool touchDown = false, pending = false, accepted = false;
EventCommand command;
char child[65];
int requestedSpeed, requestedRepeats;
void publish() {
  portENTER_CRITICAL(&guard);
  snapshot = challenge;
  portEXIT_CRITICAL(&guard);
}
}
void enterEvent() {
  challenge.reset();
  touchDown = false;
  if (!eventPassword[0]) snprintf(eventPassword, sizeof(eventPassword), "%08lX", (unsigned long)esp_random());
  publish();
  network = NetworkState::Starting;
  enabled = true;
  if (!worker && xTaskCreate(eventWebTask, "morse-web", 8192, nullptr, 1, &worker) != pdPASS)
    setEventNetwork(NetworkState::Failed);
}
void leaveEvent() {
  enabled = false;
  touchDown = false;
  challenge.reset();
  publish();
}
void eventTouch(bool down) { touchDown = down; }
bool eventEnabled() { return enabled.load(); }
NetworkState eventNetwork() { return network.load(); }
void setEventNetwork(NetworkState s) { network = s; }
NameGame eventSnapshot() {
  portENTER_CRITICAL(&guard);
  NameGame result = snapshot;
  portEXIT_CRITICAL(&guard);
  return result;
}
// One HTTP worker submits requests; the real-time loop alone mutates the game.
bool eventCommand(EventCommand cmd, const char* name, int speed, int repetitions) {
  if (strlen(name) >= sizeof(child)) return false;
  portENTER_CRITICAL(&guard);
  strcpy(child, name); requestedSpeed = speed; requestedRepeats = repetitions;
  command = cmd; pending = true; accepted = false;
  portEXIT_CRITICAL(&guard);
  uint32_t start = millis();
  for (;;) {
    vTaskDelay(1);
    portENTER_CRITICAL(&guard);
    if (millis()-start > 1000 && pending) { pending = false; accepted = false; }
    bool done = !pending, ok = accepted;
    portEXIT_CRITICAL(&guard);
    if (done) return ok;
  }
}
void serviceEvent(uint32_t now, bool physicalDown) {
  static NetworkState shown = NetworkState::Starting;
  unsigned before = challenge.revision;
  portENTER_CRITICAL(&guard);
  if (pending) {
    accepted = enabled;
    if (accepted) switch (command) {
      case EventCommand::Start: accepted = challenge.start(child, requestedSpeed, requestedRepeats, now); break;
      case EventCommand::Abort:
        if (challenge.stage == Stage::Saving) accepted = false;
        else challenge.reset();
        break;
      case EventCommand::Retry:
        if (challenge.stage == Stage::SaveError) { challenge.stage = Stage::Saving; ++challenge.revision; }
        else accepted = false;
        break;
      case EventCommand::Saved: case EventCommand::SaveFailed:
        challenge.saved(command == EventCommand::Saved, now); break;
    }
    snapshot = challenge;
    pending = false;
  }
  portEXIT_CRITICAL(&guard);
  challenge.tick(now, physicalDown || touchDown);
  if (challenge.revision != before || shown != eventNetwork()) {
    shown = eventNetwork();
    publish();
    invalidate();
  }
}
