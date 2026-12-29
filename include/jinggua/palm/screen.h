#pragma once

#include <M5GFX.h>
#include "jinggua/palm/pocket.h"

namespace jinggua::palm {

bool prepareScreen();
void drawScreen(M5Canvas& target, const Pocket& model, uint32_t now, float power);

}  // namespace jinggua::palm
