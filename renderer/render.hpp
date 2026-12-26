#pragma once
#include "telemetry.hpp"
#include <stdint.h>
namespace sport {
// Packed input to the existing G30 HUD scaler. The central 522 x 313
// pixels map to the windshield's 267 x 160 active area.
enum { Width = 620, Height = 313, Left = 49, Active = 522 };
void draw(uint8_t* bgra, const Frame& frame, bool background = false);
} // namespace sport
