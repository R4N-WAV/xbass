cmake_minimum_required(VERSION 3.22)
project(X VERSION 0.5.1 LANGUAGES C CXX)

# Windows: link the C/C++ runtime statically (/MT). A plugin must not depend on the host's MSVCP140/VCRUNTIME140:
# a host (or the PC) with an older runtime than our compiler makes X fail to load or crash during the host's scan.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(X_BUILD_PLUGIN "Build the JUCE VST3 plugin" ON)
option(X_BUILD_TOOLS  "Build the offline render harness and tests" ON)
option(X_SANITIZE     "Build tools with ASan/UBSan (Linux/macOS)" OFF)
option(X_BUILD_UI_TEST "Build the headless editor snapshot/soak harness" OFF)
option(X_TSAN "Build xuitest with ThreadSanitizer (data-race check of audio/UI threads)" OFF)
option(X_BUILD_INSTALLER "Build the PROJECT X setup wizard (embeds the freshly built plugin)" ON)

option(X_AVX2 "Compile the engine for AVX2/FMA (benchmark builds; release builds stay at the x86-64 baseline)" OFF)

# ---------------------------------------------------------------- engine: VANTA (UI-independent, no JUCE)
add_library(xengine STATIC Source/Engine/Engine.cpp Source/Engine/VantaVoice.cpp Source/Engine/SynthVoice.cpp
    Source/Engine/Scme/ScmeVoice.cpp Source/Engine/Scme/ModalBank.cpp)
target_include_directories(xengine PUBLIC Source/Engine)
if(MSVC)
    # /fp:precise (not /fp:fast): the coefficient code relies on exact evaluation order to avoid cancellation, and the
    # modal kernel's fixed lane order keeps output deterministic. The kernel still vectorises (no reassociation needed).
    target_compile_options(xengine PRIVATE /W4 /fp:precise)
    if(X_AVX2)
        target_compile_options(xengine PRIVATE /arch:AVX2)
    endif()
else()
    target_compile_options(xengine PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -ffp-contract=off)
    if(X_AVX2)
        target_compile_options(xengine PRIVATE -mavx2 -mfma)
    endif()
endif()

# ---------------------------------------------------------------- tools: tests, render/measurement harness, benchmark
if(X_BUILD_TOOLS)
    add_executable(xtests tests/vanta_tests.cpp)
    add_executable(xrender tools/xrender.cpp)
    add_executable(xbench tools/xbench.cpp)
    add_executable(xcallback tools/xcallback.cpp)
    add_executable(xsynth_tests tests/synth_tests.cpp)
    add_executable(xlab tools/xlab.cpp)
    add_executable(xlab_tests tests/lab_tests.cpp)
    add_executable(xevents tools/xevents.cpp)
    add_executable(xevent_tests tests/event_tests.cpp)
    add_executable(xfeature_tests tests/feature_tests.cpp)
    foreach(t xtests xrender xbench xcallback xsynth_tests xlab xlab_tests xevents xevent_tests xfeature_tests)
        target_link_libraries(${t} PRIVATE xengine)
        target_include_directories(${t} PRIVATE tools)
        if(NOT MSVC)
            target_compile_options(${t} PRIVATE -ffp-contract=off)
            if(X_AVX2)
                target_compile_options(${t} PRIVATE -mavx2 -mfma)
            endif()
        endif()
    endforeach()
    if(X_SANITIZE AND NOT MSVC)
        foreach(t xengine xrender xtests xbench xsynth_tests xcallback xlab xlab_tests xevents xevent_tests xfeature_tests)
            target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${t} PRIVATE -fsanitize=address,undefined)
        endforeach()
    endif()
    enable_testing()
    add_test(NAME xtests COMMAND xtests)
    add_test(NAME xsynth_tests COMMAND xsynth_tests)
    add_test(NAME xlab_tests COMMAND xlab_tests)
    add_test(NAME xevent_tests COMMAND xevent_tests)
    add_test(NAME xfeature_tests COMMAND xfeature_tests)
endif()

# ---------------------------------------------------------------- plugin
if(X_BUILD_PLUGIN)
    add_subdirectory(external/JUCE EXCLUDE_FROM_ALL)

    juce_add_plugin(X
        COMPANY_NAME "R4N"
        BUNDLE_ID com.r4n.x
        COMPANY_CODE XAud           # 4-char codes are part of the plugin's identity in hosts: unchanged on purpose
        PLUGIN_MANUFACTURER_CODE XAud
        PLUGIN_CODE XBss
        PRODUCT_NAME "X"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Instrument Synth
        FORMATS VST3 Standalone
        COPY_PLUGIN_AFTER_BUILD FALSE)

    juce_add_binary_data(XAssets SOURCES
        Resources/UI/skin_on.jpg
        Resources/UI/skin_down.jpg
        Resources/UI/skin_off.jpg
        Resources/UI/vflux_glass.png
        Resources/Fonts/XPantograph-Regular.ttf
        Resources/Fonts/XPantograph-Bold.ttf)

    set(X_UI_SOURCES
        Source/Plugin/PluginEditor.cpp
        Source/UI/Assets.cpp
        Source/UI/Visualizers.cpp
        Source/UI/PresetBrowser.cpp
        Source/UI/DetailPanel.cpp)

    target_sources(X PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/Parameters.cpp
        ${X_UI_SOURCES})
    target_include_directories(X PRIVATE Source/Plugin Source/UI)

    target_compile_definitions(X PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(X
        PRIVATE
            xengine
            XAssets
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- headless UI harness (snapshots + editor soak)
if(X_BUILD_PLUGIN AND X_BUILD_UI_TEST)
    juce_add_console_app(xuitest PRODUCT_NAME "xuitest")
    target_sources(xuitest PRIVATE tools/xuitest.cpp Source/Plugin/PluginProcessor.cpp Source/Plugin/Parameters.cpp ${X_UI_SOURCES})
    target_include_directories(xuitest PRIVATE Source/Plugin Source/UI)
    target_compile_definitions(xuitest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(xuitest PRIVATE xengine XAssets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(X_SANITIZE AND NOT MSVC)
        target_compile_options(xuitest PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(xuitest PRIVATE -fsanitize=address,undefined)
    endif()
    if(X_TSAN AND NOT MSVC)
        target_compile_options(xuitest PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(xuitest PRIVATE -fsanitize=thread)
        target_compile_options(xengine PRIVATE -fsanitize=thread)
    endif()
endif()

# ---------------------------------------------------------------- X Setup (themed installer wizard)
# The payload zip is generated from the freshly built X_VST3 + X_Standalone, so setup can never ship a stale plugin.
if(X_BUILD_PLUGIN AND X_BUILD_INSTALLER)
    get_target_property(X_VST3_BUNDLE X_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
    set(X_PAYLOAD_DIR ${CMAKE_BINARY_DIR}/payload)
    set(X_PAYLOAD ${X_PAYLOAD_DIR}/x_payload.zip)
    add_custom_command(OUTPUT ${X_PAYLOAD}
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${X_PAYLOAD_DIR}/stage
        COMMAND ${CMAKE_COMMAND} -E make_directory ${X_PAYLOAD_DIR}/stage
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${X_VST3_BUNDLE}" ${X_PAYLOAD_DIR}/stage/X.vst3
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:X_Standalone>" ${X_PAYLOAD_DIR}/stage/
        COMMAND ${CMAKE_COMMAND} -E chdir ${X_PAYLOAD_DIR}/stage ${CMAKE_COMMAND} -E tar cf ${X_PAYLOAD} --format=zip X.vst3 "$<TARGET_FILE_NAME:X_Standalone>"
        DEPENDS X_VST3 X_Standalone
        COMMENT "Packing X.vst3 + Standalone into the setup payload"
        VERBATIM)
    add_custom_target(XPayload DEPENDS ${X_PAYLOAD})

    juce_add_binary_data(XInstallerData HEADER_NAME InstallerData.h NAMESPACE InstallerData SOURCES
        ${X_PAYLOAD}
        Resources/Installer/bg_up.jpg
        Resources/Installer/bg_down.jpg
        Resources/Fonts/XPantograph-Regular.ttf
        Resources/Fonts/XPantograph-Bold.ttf)
    add_dependencies(XInstallerData XPayload)

    juce_add_gui_app(XSetup
        PRODUCT_NAME "X Setup ${PROJECT_VERSION}"   # the downloadable installer always carries its version
        COMPANY_NAME "R4N"
        BUNDLE_ID com.r4n.xsetup
        VERSION ${PROJECT_VERSION}
        ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/Resources/Installer/icon.png)
    target_sources(XSetup PRIVATE Source/Installer/SetupApp.cpp Source/Installer/InstallEngine.cpp Source/Installer/WinElevate.cpp)
    target_compile_definitions(XSetup PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:XSetup,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:XSetup,JUCE_VERSION>")
    target_link_libraries(XSetup PRIVATE XInstallerData juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    if(WIN32)
        target_link_libraries(XSetup PRIVATE shell32)
    endif()
endif()
