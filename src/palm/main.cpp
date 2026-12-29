#include <Arduino.h>
#include <M5Unified.h>
#include <Preferences.h>

#include "jinggua/application/power_manager.h"
#include "jinggua/application/ring_history_store.h"
#include "jinggua/hardware/buttons.h"
#include "jinggua/hardware/display.h"
#include "jinggua/hardware/font_data.h"
#include "jinggua/hardware/imu.h"
#include "jinggua/hardware/ota_update.h"
#include "jinggua/hardware/power_controller.h"
#include "jinggua/hardware/preferences_slot_storage.h"
#include "jinggua/hardware/random.h"
#include "jinggua/palm/feedback.h"
#include "jinggua/palm/motion.h"
#include "jinggua/palm/screen.h"

// Leave headroom for history recovery and the graphics decoders.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {
using namespace jinggua;
using namespace jinggua::palm;
using application::InputEvent;
using application::PowerState;

hardware::Display display;
hardware::StickS3Buttons buttons;
hardware::StickS3Imu imu;
hardware::StickS3PowerController powerHardware(display);
hardware::Esp32RandomProvider entropy;
hardware::PreferencesSlotStorage slots;
application::RingHistoryStore history(slots);
application::PowerManager power;
Pocket model(entropy, history);
Motion motion;
Feedback audio;
M5Canvas screen(&M5.Display);
Preferences storage;
PreferencesData stored;
bool settingsReady = false;
bool initialized = false;
bool struck = false;
bool dirty = true;
uint32_t lastFrame = 0;

void syncSettings() {
  const auto& s = model.settings();
  audio.setEnabled(s.sound);
  if (!settingsReady) return;
  // Keep keys separate from the V1 history ring. No flash writes per frame.
  if (s.seen != stored.seen && !storage.putULong64("seen", s.seen))
    Serial.println("[Pocket] collection save failed");
  if (s.sound != stored.sound && !storage.putBool("sound", s.sound))
    Serial.println("[Pocket] sound setting save failed");
  if (s.light != stored.light && !storage.putBool("light", s.light))
    Serial.println("[Pocket] deck setting save failed");
  stored = s;
}

void redraw(uint32_t now, float strength) {
  if (display.isDisplayOff()) return;
  const bool ritual = model.page() == Page::Coins || model.page() == Page::Blocks;
  const bool breathing = ritual && (model.isBlock() ? !model.blocks().count
                                                     : !model.visibleLines());
  if (!dirty && (!model.busy() && !breathing)) return;
  if (!dirty && now - lastFrame < (model.busy() ? 30U : 96U)) return;
  drawScreen(screen, model, now, strength);
  screen.pushSprite(0, 0);
  dirty = false;
  lastFrame = now;
}

void updateAudio(Phase previous, uint32_t now, float strength) {
  const auto next = model.phase();
  if (previous != next) {
    dirty = true;
    if (previous == Phase::Moving || previous == Phase::Rolling) audio.stop();
    if (next == Phase::Falling) struck = false;
    if (next == Phase::Showing) syncSettings();
  }
  if (next == Phase::Moving || next == Phase::Rolling)
    audio.shake(model.isBlock(), strength);
  // The samples contain the subsequent contacts of the other coins / cup.
  if (next == Phase::Falling && !struck &&
      model.elapsed(now) * 1000 >= model.fallMs() * (model.isBlock() ? 594U : 528U)) {
    struck = true;
    audio.hit(model.isBlock());
  }
}

void updatePower(PowerState before, uint32_t now) {
  if (model.busy() || model.flipped()) power.recordActivity(now);
  power.update(now, !model.busy());
  if (before != power.state()) {
    dirty = true;
    powerHardware.apply(power.state(), power.brightness());
    if (display.isDisplayOff()) {
      motion.reset();
      audio.stop();
    }
  }
  if (power.consumeLightSleepRequest()) {
    powerHardware.enterLightSleep();
    power.wake(millis());
    buttons.ignoreUntilReleased();
    motion.reset();
    powerHardware.apply(power.state(), power.brightness());
    dirty = true;
  }
}

}  // namespace

void setup() {
  display.begin();
  Serial.printf("[Pocket] StickS3 v%s offline\n", application::kJingGuaFirmwareVersion);
  if (M5.Display.width() > M5.Display.height())
    M5.Display.setRotation((M5.Display.getRotation() + 1) % 4);
  screen.setPsram(true);
  screen.setColorDepth(16);
  initialized = M5.Display.width() == 135 && M5.Display.height() == 240 &&
                screen.createSprite(135, 240) && screen.loadFont(hardware::kChineseFontData)
                && prepareScreen();
  if (!initialized) {
    Serial.println("[Pocket] display or graphics initialization failed");
    display.clear(0);
    display.drawText("Screen error", 12, 94, 0xffff);
    hardware::verifyPendingFirmwareBoot(false);
    return;
  }

  buttons.begin();
  buttons.ignoreUntilReleased();
  imu.begin();
  if (!history.begin()) Serial.println("[Pocket] history unavailable");
  settingsReady = storage.begin("jg-palm", false);
  if (settingsReady) {
    stored.seen = storage.getULong64("seen", 0);
    stored.light = storage.getBool("light", false);
    stored.sound = storage.getBool("sound", true);
  }
  model.begin(stored);
  audio.begin();
  syncSettings();
  power.begin(millis());
  redraw(millis(), 0);
  hardware::verifyPendingFirmwareBoot(true);
  Serial.printf("[Pocket] IMU=%s\n", M5.Imu.isEnabled() ? "detected" : "unavailable");
}

void loop() {
  if (!initialized) {
    delay(100);
    return;
  }
  const auto now = static_cast<uint32_t>(millis());
  const auto before = power.state();
  const auto previous = model.phase();
  const auto page = model.page();
  const bool peek = page == Page::Card || page == Page::Details ||
                    page == Page::History || page == Page::Past;
  if (M5.BtnA.isReleased())
    M5.BtnA.setHoldThresh(peek && model.record().changedNumber ? 270U : 1000U);
  const auto event = buttons.poll();
  const bool pressed = M5.BtnA.isPressed() || M5.BtnB.isPressed();
  if (model.flipped() && M5.BtnA.isReleased()) {
    model.releaseA();
    dirty = true;
  }

  if (before == PowerState::DisplayOff) {
    if (pressed || event != InputEvent::None) {
      buttons.ignoreUntilReleased();
      motion.reset();
      power.recordActivity(now);
    }
    updatePower(before, now);
    redraw(now, 0);
    delay(12);
    return;
  }

  if (model.busy() && pressed) buttons.ignoreUntilReleased();
  if (event != InputEvent::None) {
    power.recordActivity(now);
    motion.reset();
    if (!model.busy()) {
      model.input(event, now);
      syncSettings();
      dirty = true;
    }
  }
  const bool enabled = model.canShake() && !pressed && event == InputEvent::None;
  hardware::ImuSample sample;
  const auto frame = motion.update(now, enabled, enabled && imu.read(sample) ? &sample : nullptr);
  model.gesture(frame.shaking, frame.landed, now);
  model.tick(now);
  const float strength = model.phase() == Phase::Rolling
      ? (model.automatic() ? 0.52F : 0.68F) : frame.power;
  updateAudio(previous, now, strength);
  updatePower(before, now);
  redraw(now, strength);
  delay(6);
}
