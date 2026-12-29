#include <iostream>

#include "test_framework.h"

void runPalmQrTests(TestRunner& runner);
void runPalmMotionTests(TestRunner& runner);
void runPalmPocketTests(TestRunner& runner);
void runAudioFeedbackTests(TestRunner& runner);
void runBootDiagnosticsTests(TestRunner& runner);
void runCoinTests(TestRunner& runner);
void runCoinAnimationTests(TestRunner& runner);
void runCoinVisualTests(TestRunner& runner);
void runDivinationFlowTests(TestRunner& runner);
void runYaoTests(TestRunner& runner);
void runHexagramTests(TestRunner& runner);
void runImuTests(TestRunner& runner);
void runMicrophoneResearchTests(TestRunner& runner);
void runPowerControllerTests(TestRunner& runner);
void runPowerManagerTests(TestRunner& runner);
void runTransformTests(TestRunner& runner);
void runUiLayoutTests(TestRunner& runner);
void runOrderingTests(TestRunner& runner);
void runStateMachineTests(TestRunner& runner);
void runHistoryRecordTests(TestRunner& runner);
void runHistoryIndexTests(TestRunner& runner);
void runRingHistoryStoreTests(TestRunner& runner);
void runHistoryApplicationTests(TestRunner& runner);
void runWifiTests(TestRunner& runner);
void runApiTests(TestRunner& runner);
void runOtaTests(TestRunner& runner);
void runOfflineHexagramCodeTests(TestRunner& runner);

int main() {
  TestRunner runner;
  runPalmQrTests(runner);
  runPalmMotionTests(runner);
  runPalmPocketTests(runner);
  runAudioFeedbackTests(runner);
  runBootDiagnosticsTests(runner);
  runCoinTests(runner);
  runCoinAnimationTests(runner);
  runCoinVisualTests(runner);
  runDivinationFlowTests(runner);
  runYaoTests(runner);
  runHexagramTests(runner);
  runImuTests(runner);
  runMicrophoneResearchTests(runner);
  runPowerControllerTests(runner);
  runPowerManagerTests(runner);
  runTransformTests(runner);
  runUiLayoutTests(runner);
  runOrderingTests(runner);
  runStateMachineTests(runner);
  runHistoryRecordTests(runner);
  runHistoryIndexTests(runner);
  runRingHistoryStoreTests(runner);
  runHistoryApplicationTests(runner);
  runWifiTests(runner);
  runApiTests(runner);
  runOtaTests(runner);
  runOfflineHexagramCodeTests(runner);

  std::cout << "jinggua native tests: " << runner.assertions()
            << " assertions, " << runner.failures() << " failures\n";
  return runner.result();
}
