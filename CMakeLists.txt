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
set (CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")   # the tests use std::filesystem

project (Jousimies VERSION 1.2.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: static MSVC runtime -> the .exe / .vst3 run without installing VC redistributables.
set (CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if (MSVC)
    add_compile_options (/utf-8 /bigobj)   # sources are UTF-8; JUCE's big translation units
endif()

option (JOUSIMIES_BUILD_TESTS  "Build the headless DSP test-bench" ON)
option (JOUSIMIES_BUILD_PLUGIN "Build the plugin / standalone targets" ON)
option (JOUSIMIES_BUILD_FL     "Build the native FL Studio plugin (fetches Image-Line's SDK headers)" ON)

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
        set (JOUSIMIES_FORMATS VST3 AU Standalone)
    else()
        set (JOUSIMIES_FORMATS VST3 Standalone)   # Linux: development / testing only
    endif()

    # The Sagittarius sign (tools/make_brand.py); macOS wants it on a tile with air around it
    set (JOUSIMIES_ICONS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Brand")
    if (APPLE)
        set (JOUSIMIES_ICON "${JOUSIMIES_ICONS}/icon-mac.png")
    else()
        set (JOUSIMIES_ICON "${JOUSIMIES_ICONS}/icon.png")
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
        ICON_BIG                    "${JOUSIMIES_ICON}"
        ICON_SMALL                  "${JOUSIMIES_ICONS}/icon-small.png"
        COPY_PLUGIN_AFTER_BUILD     FALSE
        MICROPHONE_PERMISSION_ENABLED FALSE)

    # The factory presets: one bank, written by tools/make_presets.py
    set (JOUSIMIES_PRESET_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Presets/Factory.jbank")
    # Fonts: Barlow Semi Condensed, Uncial Antiqua, Almendra (SIL Open Font License 1.1, Resources/Fonts/OFL-*.txt)
    set (JOUSIMIES_FONT_FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Fonts/BarlowSemiCondensed-Regular.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Fonts/BarlowSemiCondensed-Medium.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Fonts/BarlowSemiCondensed-SemiBold.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Fonts/UncialAntiqua-Regular.ttf"
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Fonts/Almendra-Bold.ttf")
    # The pictures of the Scene, made by tools/art (docs/V12_LOOK_NOTES.md)
    set (JOUSIMIES_ART_FILES "")
    foreach (picture synth.jpg fx.jpg bowshots.jpg presets.jpg sky.jpg front.png knobs.png)
        list (APPEND JOUSIMIES_ART_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Art/${picture}")
    endforeach()
    juce_add_binary_data (JousimiesData SOURCES ${JOUSIMIES_PRESET_FILES} ${JOUSIMIES_FONT_FILES} ${JOUSIMIES_ART_FILES})

    target_sources (Jousimies PRIVATE
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/Plugin/Parameters.cpp
        Source/Plugin/PresetManager.cpp
        Source/Plugin/ControllerMap.cpp
        Source/Plugin/KeyboardView.cpp
        Source/Plugin/Widgets.cpp
        Source/Plugin/SynthPage.cpp
        Source/Plugin/InstrumentPanel.cpp
        Source/Plugin/AcousticView.cpp
        Source/Plugin/ChantView.cpp
        Source/Plugin/EnvelopeEditor.cpp
        Source/Plugin/FxPage.cpp
        Source/Plugin/BowshotsPage.cpp
        Source/Plugin/PresetsPage.cpp)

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

    # The app of the standalone version is our own: it listens to MIDI controllers as they are plugged in.
    if (TARGET Jousimies_Standalone)
        target_sources (Jousimies_Standalone PRIVATE Source/Standalone/StandaloneApp.cpp)
        target_compile_definitions (Jousimies_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
    endif()
endif()

# ---- Native FL Studio plugin ---------------------------------------------------
# A DLL that FL Studio loads as one of its own generators: FL hands it every note as a voice,
# with slides, per-note pan, volume, release and Mod X/Y. It is built from the same shared code
# as the VST3 (the JUCE processor, its window and presets) plus Source/FL/Jousimies_FL.cpp.
# Install: the folder build/fl/Jousimies goes to
#   <FL Studio>/Plugins/Fruity/Generators/Jousimies/Jousimies_x64.dll
if (JOUSIMIES_BUILD_PLUGIN AND JOUSIMIES_BUILD_FL)
    include (cmake/FetchFLSDK.cmake)

    add_library (Jousimies_FL SHARED
        Source/FL/Jousimies_FL.cpp
        "${JOUSIMIES_FLSDK_DIR}/fp_plugclass.cpp")

    # Like JUCE's own format targets: the shared code's include paths, then the shared code itself.
    target_include_directories (Jousimies_FL PRIVATE
        "${JOUSIMIES_FLSDK_DIR}"
        Source
        $<TARGET_PROPERTY:Jousimies,INCLUDE_DIRECTORIES>)
    target_link_libraries (Jousimies_FL PRIVATE Jousimies)

    set_target_properties (Jousimies_FL PROPERTIES
        PREFIX ""
        OUTPUT_NAME Jousimies_x64                  # the name FL Studio looks for (on Apple Silicon too)
        POSITION_INDEPENDENT_CODE TRUE
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN TRUE)
    foreach (kind LIBRARY RUNTIME)
        set_target_properties (Jousimies_FL PROPERTIES ${kind}_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/fl/Jousimies$<0:>")
    endforeach()

    if (MSVC)   # the SDK's own source expects the Windows types to be there already
        set_source_files_properties ("${JOUSIMIES_FLSDK_DIR}/fp_plugclass.cpp" PROPERTIES
            COMPILE_OPTIONS "/FIwindows.h;/FImmsystem.h;/FImmreg.h")
        target_compile_definitions (Jousimies_FL PRIVATE NOMINMAX)
    else()
        set_source_files_properties ("${JOUSIMIES_FLSDK_DIR}/fp_plugclass.cpp" PROPERTIES COMPILE_OPTIONS "-w")
    endif()

    # A stand-in for FL Studio that loads the DLL the way FL does and checks it (ctest, CI).
    add_executable (JousimiesFLHostTest Tests/FLHostTest.cpp)
    target_include_directories (JousimiesFLHostTest PRIVATE "${JOUSIMIES_FLSDK_DIR}")
    if (WIN32)
        target_link_libraries (JousimiesFLHostTest PRIVATE ole32 user32 gdi32)
    else()
        target_link_libraries (JousimiesFLHostTest PRIVATE ${CMAKE_DL_LIBS})
    endif()
    add_dependencies (JousimiesFLHostTest Jousimies_FL)
endif()

# ---- MIDI into the processor, as the hosts of the VST3 and the Audio Unit send it -----
if (JOUSIMIES_BUILD_PLUGIN AND JOUSIMIES_BUILD_TESTS)
    add_executable (JousimiesMidiTest Tests/MidiTest.cpp)
    target_include_directories (JousimiesMidiTest PRIVATE Source $<TARGET_PROPERTY:Jousimies,INCLUDE_DIRECTORIES>)
    target_link_libraries (JousimiesMidiTest PRIVATE Jousimies)
endif()

# ---- Headless test-bench (DSP only, no JUCE) -----------------------------------
if (JOUSIMIES_BUILD_TESTS)
    add_executable (JousimiesRenderTests Tests/RenderTests.cpp)
    target_compile_definitions (JousimiesRenderTests PRIVATE
        JOUSIMIES_PRESET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Presets"
        JOUSIMIES_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Tests")
    find_package (Threads REQUIRED)      # the preset check runs on every core
    target_link_libraries (JousimiesRenderTests PRIVATE Threads::Threads)
    if (MSVC)
        target_compile_options (JousimiesRenderTests PRIVATE /W4)
        # main() of the tests is one long function, and its threads play whole engines: more room than
        # Windows' 1 MB default stack. (The engines themselves live on the heap: at 3 MB each, thirty
        # of them are more than any stack, and MSVC gives every local of main() a place of its own.)
        target_link_options (JousimiesRenderTests PRIVATE /STACK:33554432)
    else()
        target_compile_options (JousimiesRenderTests PRIVATE -Wall -Wextra -O2)
        if (APPLE)   # the same room for main() as on Windows
            target_link_options (JousimiesRenderTests PRIVATE "-Wl,-stack_size,0x2000000")
        endif()
    endif()
endif()
