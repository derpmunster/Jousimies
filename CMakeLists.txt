# ==============================================================================
#  Jousimies - freeware analog strings / pads / choir synthesizer
#  One codebase -> VST3 (Win + macOS Universal), Standalone (Windows),
#  AU (macOS, for FL Studio Mac / Logic), headless test-bench.
#
#  Configure:
#    cmake -B build -DCMAKE_BUILD_TYPE=Release            (JUCE is fetched)
#    cmake -B build -DJUCE_DIR=/path/to/JUCE              (use a local JUCE)
#  Build:
#    cmake --build build --config Release
# ==============================================================================
cmake_minimum_required (VERSION 3.22)

# macOS: Universal Binary (Apple Silicon + Intel). Must be set before project().
if (APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()
set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project (Jousimies VERSION 0.3.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: static MSVC runtime -> the .exe / .vst3 run without installing VC redistributables.
set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if (MSVC)
    add_compile_options (/utf-8 /bigobj)   # sources are UTF-8; JUCE's big translation units
endif()

option (JOUSIMIES_BUILD_TESTS  "Build the headless DSP test-bench" ON)
option (JOUSIMIES_BUILD_PLUGIN "Build the plugin / standalone targets" ON)

# ---- JUCE ----------------------------------------------------------------------
if (JOUSIMIES_BUILD_PLUGIN)
    set (JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (empty = download)")
    if (JUCE_DIR)
        add_subdirectory ("${JUCE_DIR}" JUCE EXCLUDE_FROM_ALL)
    else()
        include (FetchContent)
        FetchContent_Declare (JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG        8.0.10
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable (JUCE)
    endif()
endif()

# ---- Plugin --------------------------------------------------------------------
if (JOUSIMIES_BUILD_PLUGIN)
    if (WIN32)
        set (JOUSIMIES_FORMATS VST3 Standalone)
    elseif (APPLE)
        set (JOUSIMIES_FORMATS VST3 AU)
    else()
        set (JOUSIMIES_FORMATS VST3 Standalone)   # Linux: development / testing only
    endif()

    juce_add_plugin (Jousimies
        PRODUCT_NAME                "Jousimies"
        COMPANY_NAME                "Jousimies"
        BUNDLE_ID                   "fi.jousimies.synth"
        PLUGIN_MANUFACTURER_CODE    Jous
        PLUGIN_CODE                 Jsm1
        FORMATS                     ${JOUSIMIES_FORMATS}
        IS_SYNTH                    TRUE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES             Instrument Synth
        AU_MAIN_TYPE                kAudioUnitType_MusicDevice
        COPY_PLUGIN_AFTER_BUILD     FALSE
        MICROPHONE_PERMISSION_ENABLED FALSE)

    file (GLOB JOUSIMIES_PRESET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Presets/*.preset")
    juce_add_binary_data (JousimiesData SOURCES ${JOUSIMIES_PRESET_FILES})

    target_sources (Jousimies PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/Plugin/Parameters.cpp
        Source/Plugin/PresetManager.cpp
        Source/Plugin/FxPage.cpp
        Source/Plugin/BowshotsPage.cpp)

    target_include_directories (Jousimies PRIVATE Source)

    target_compile_definitions (Jousimies PUBLIC
        JUCE_WEB_BROWSER=0                 # no embedded browser
        JUCE_USE_CURL=0                    # no networking library at all
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0            # no telemetry
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE=0)

    target_link_libraries (Jousimies
        PRIVATE
            JousimiesData
            juce::juce_audio_utils
            juce::juce_audio_plugin_client
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---- Headless test-bench (DSP only, no JUCE) -----------------------------------
if (JOUSIMIES_BUILD_TESTS)
    add_executable (JousimiesRenderTests Tests/RenderTests.cpp)
    target_compile_definitions (JousimiesRenderTests PRIVATE
        JOUSIMIES_PRESET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Presets")
    if (MSVC)
        target_compile_options (JousimiesRenderTests PRIVATE /W4)
    else()
        target_compile_options (JousimiesRenderTests PRIVATE -Wall -Wextra -O2)
    endif()
endif()
