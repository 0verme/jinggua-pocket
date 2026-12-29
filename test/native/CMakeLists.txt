cmake_minimum_required(VERSION 3.20)

project(jinggua_native_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(jinggua_native_tests
  test_audio_feedback.cpp
  test_boot_diagnostics.cpp
  test_coin.cpp
  test_coin_animation.cpp
  test_coin_visual.cpp
  test_divination_flow.cpp
  test_hexagram.cpp
  test_history_application.cpp
  test_history_index.cpp
  test_history_record.cpp
  test_imu.cpp
  test_palm_motion.cpp
  test_palm_qr.cpp
  test_palm_pocket.cpp
  test_main.cpp
  test_microphone_research.cpp
  test_ordering.cpp
  test_power_controller.cpp
  test_power_manager.cpp
  test_ring_history_store.cpp
  test_state_machine.cpp
  test_wifi.cpp
  test_api.cpp
  test_ota.cpp
  test_offline_hexagram_code.cpp
  test_transform.cpp
  test_ui_layout.cpp
  test_yao.cpp
  ../../src/palm/feedback.cpp
  ../../src/palm/motion.cpp
  ../../src/palm/qr.cpp
  ../../src/palm/pocket.cpp
  ../../src/application/divination_session.cpp
  ../../src/application/input_event.cpp
  ../../src/application/power_hardware.cpp
  ../../src/application/power_manager.cpp
  ../../src/application/ring_history_store.cpp
  ../../src/application/state_machine.cpp
  ../../src/application/wifi_controller.cpp
  ../../src/data/hexagrams.cpp
  ../../src/data/history_index.cpp
  ../../src/data/trigrams.cpp
  ../../src/domain/coin.cpp
  ../../src/domain/divination.cpp
  ../../src/domain/hexagram.cpp
  ../../src/domain/history_record.cpp
  ../../src/domain/offline_hexagram_code.cpp
  ../../src/domain/trigram.cpp
  ../../src/domain/yao.cpp
  ../../src/hardware/audio_feedback.cpp
  ../../src/hardware/boot_diagnostics.cpp
  ../../src/hardware/buttons.cpp
  ../../src/hardware/display.cpp
  ../../src/hardware/font_data.cpp
  ../../src/hardware/power_controller.cpp
  ../../src/hardware/imu.cpp
  ../../src/hardware/microphone_research.cpp
  ../../src/hardware/random.cpp
  ../../src/ui/history_screen.cpp
  ../../src/hardware/wifi_manager.cpp
  ../../src/hardware/https_transport.cpp
  ../../src/application/jinggua_api_client.cpp
  ../../src/application/offline_hexagram_code.cpp
  ../../src/application/ota_update.cpp
  ../../src/hardware/ota_update.cpp
  ../../src/ui/renderer.cpp
  ../../src/ui/screens.cpp
  ../../src/ui/coin_animation.cpp
)

target_include_directories(jinggua_native_tests PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/../../include
  ${CMAKE_CURRENT_LIST_DIR}
)

if(MSVC)
  target_compile_options(jinggua_native_tests PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(jinggua_native_tests PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wshadow
  )
endif()

enable_testing()
add_test(NAME jinggua_native_tests COMMAND jinggua_native_tests)
