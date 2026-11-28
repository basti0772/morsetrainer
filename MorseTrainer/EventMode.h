#pragma once
#include "NameGame.h"

enum class EventCommand { Start, Abort, Saved, SaveFailed, Retry };
enum class NetworkState { Starting, Online, Failed };
extern NameGame challenge;  // Arduino loop owns this instance.
extern char eventPassword[12];
extern const char eventSsid[];
void enterEvent();
void leaveEvent();
void serviceEvent(uint32_t now, bool physicalDown);
void eventTouch(bool down);
NetworkState eventNetwork();
bool eventEnabled();
NameGame eventSnapshot();
bool eventCommand(EventCommand cmd, const char* name = "", int speed = 12, int repeats = 2);
void eventWebTask(void*);
void setEventNetwork(NetworkState state);
