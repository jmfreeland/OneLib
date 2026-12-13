cmake_minimum_required(VERSION 3.22)
project(OneLib VERSION 0.5.0 LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

add_subdirectory(external/JUCE)

set(ONELIB_CORE Source/M1p.cpp Source/Params.cpp Source/Library.cpp Source/UserSpace.cpp Source/SetPlan.cpp Source/SetFile.cpp)
find_package(SQLite3 REQUIRED)   # part of macOS
set(ONELIB_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
set(ONELIB_FLAGS SQLite::SQLite3 juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

juce_add_gui_app(OneLib
    COMPANY_NAME "LARP"
    PRODUCT_NAME "OneLib"
    BUNDLE_ID "com.larp.onelib"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    PLIST_TO_MERGE "<plist><dict><key>NSRemovableVolumesUsageDescription</key><string>OneLib reads and writes Moog One presets on your USB stick.</string></dict></plist>")
target_sources(OneLib PRIVATE ${ONELIB_CORE} Source/MainComponent.cpp Source/MidiOut.cpp Source/Main.cpp)
target_compile_definitions(OneLib PRIVATE ${ONELIB_DEFS}
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:OneLib,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:OneLib,JUCE_VERSION>")
target_link_libraries(OneLib PRIVATE juce::juce_gui_basics juce::juce_audio_devices juce::juce_cryptography
    ${ONELIB_FLAGS} juce::juce_recommended_lto_flags)

# Renders the window to a PNG for visual checks (not shipped)
juce_add_console_app(OneLibSnapshot PRODUCT_NAME "OneLibSnapshot")
target_sources(OneLibSnapshot PRIVATE ${ONELIB_CORE} Source/MainComponent.cpp Source/MidiOut.cpp tools/Snapshot.cpp)
target_compile_definitions(OneLibSnapshot PRIVATE ${ONELIB_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(OneLibSnapshot PRIVATE juce::juce_gui_basics juce::juce_audio_devices juce::juce_cryptography ${ONELIB_FLAGS})

# ctest --test-dir build -C Release
juce_add_console_app(OneLibTests PRODUCT_NAME "OneLibTests")
target_sources(OneLibTests PRIVATE ${ONELIB_CORE} tests/OneLibTests.cpp)
target_compile_definitions(OneLibTests PRIVATE ${ONELIB_DEFS})
target_link_libraries(OneLibTests PRIVATE juce::juce_core juce::juce_cryptography ${ONELIB_FLAGS})
enable_testing()
add_test(NAME onelib COMMAND OneLibTests)
