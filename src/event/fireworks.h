#pragma once
// Fireworks over the whole board, behind the texts of an event scene
// (src/event/event_render.cpp). No state: the same `ms` always gives the same
// picture, so the board, the web preview and the host preview agree.
#include <Adafruit_GFX.h>

// `latte`: the rockets burst into latte art (heart, rosetta, tulip) in milk and
// crema colours instead of coloured sparks.
// `ms` runs on while the event does; the sky is already full at 0.
void drawFireworks(Adafruit_GFX& g, uint32_t ms, bool latte);
