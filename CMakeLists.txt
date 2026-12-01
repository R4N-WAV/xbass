cmake_minimum_required(VERSION 3.22)
project(X VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(X_BUILD_PLUGIN "Build the JUCE VST3 plugin" ON)
option(X_BUILD_TOOLS  "Build the offline render harness and tests" ON)
option(X_SANITIZE     "Build tools with ASan/UBSan (Linux/macOS)" OFF)
option(X_BUILD_UI_TEST "Build the headless editor snapshot/soak harness" OFF)
option(X_TSAN "Build xuitest with ThreadSanitizer (data-race check of audio/UI threads)" OFF)

# ---------------------------------------------------------------- engine (UI-independent, no JUCE)
add_library(xengine STATIC Source/Engine/Engine.cpp)
target_include_directories(xengine PUBLIC Source/Engine)
if(MSVC)
    target_compile_options(xengine PRIVATE /W4 /fp:fast)
else()
    target_compile_options(xengine PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

# ---------------------------------------------------------------- tools: render harness + tests
if(X_BUILD_TOOLS)
    add_executable(xrender tools/xrender.cpp)
    target_link_libraries(xrender PRIVATE xengine)
    add_executable(xtests tests/xtests.cpp)
    target_link_libraries(xtests PRIVATE xengine)
    target_include_directories(xtests PRIVATE tools)
    if(X_SANITIZE AND NOT MSVC)
        foreach(t xengine xrender xtests)
            target_compile_options(${t} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${t} PRIVATE -fsanitize=address,undefined)
        endforeach()
    endif()
    enable_testing()
    add_test(NAME xtests COMMAND xtests)
endif()

# ---------------------------------------------------------------- plugin
if(X_BUILD_PLUGIN)
    add_subdirectory(external/JUCE EXCLUDE_FROM_ALL)

    juce_add_plugin(X
        COMPANY_NAME "X Audio"
        COMPANY_CODE XAud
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
        Resources/UI/bg_up.jpg
        Resources/UI/bg_down.jpg
        Resources/Fonts/AlfaSlabOne-Regular.ttf
        Resources/Fonts/IBMPlexMono-Medium.ttf
        Resources/Fonts/IBMPlexMono-SemiBold.ttf
        Resources/Fonts/IBMPlexMono-Bold.ttf)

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
    target_compile_definitions(xuitest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_VersionString="0.1.0"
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
