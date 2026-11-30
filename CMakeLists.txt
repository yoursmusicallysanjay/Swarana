cmake_minimum_required(VERSION 3.22)
project(Tanpura VERSION 1.1.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
# Universal binary on macOS (Apple silicon + Intel):
#   cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"


# Keep the build machine's home/user path out of the shipped binaries (__FILE__ / debug strings)
if(APPLE)
    add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}=. -ffile-prefix-map=$ENV{HOME}=~)
    add_link_options(-Wl,-x)
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(TanpuraAssets SOURCES Assets/center_art.png Assets/bg_pattern.svgz Assets/swarana_bank.bin)

if(APPLE)
    set(SWARANA_FORMATS AU VST3 Standalone)
else()
    set(SWARANA_FORMATS VST3 Standalone)
endif()

if(DEFINED ENV{CI})
    set(SWARANA_COPY FALSE)
else()
    set(SWARANA_COPY TRUE)
endif()

juce_add_plugin(Tanpura
    COMPANY_NAME "Sanjay Ramakrishnan"
    PRODUCT_NAME "Swarana"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/swarana_icon_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/swarana_icon_256.png"
    BUNDLE_ID com.sanjayramakrishnan.swarana
    PLUGIN_MANUFACTURER_CODE Sanj
    PLUGIN_CODE Tanp
    FORMATS ${SWARANA_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SWARANA_COPY}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth)

target_sources(Tanpura PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SwaranaEditor.cpp)

target_compile_definitions(Tanpura PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Tanpura
    PRIVATE
        juce::juce_audio_utils
        TanpuraAssets
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline DSP test harness (no JUCE): cmake --build build --target render_test
add_executable(render_test Tests/render_test.cpp)
target_include_directories(render_test PRIVATE Source)

# Headless processor test (parameter wiring, presets, MIDI gate): cmake --build build --target processor_test
add_executable(processor_test Tests/processor_test.cpp)
target_include_directories(processor_test PRIVATE Source)
target_link_libraries(processor_test PRIVATE Tanpura juce::juce_audio_utils juce::juce_recommended_config_flags)

# Sampled-engine test: cmake --build build --target sample_test
add_executable(sample_test Tests/sample_test.cpp)
target_include_directories(sample_test PRIVATE Source)
target_link_libraries(sample_test PRIVATE Tanpura juce::juce_audio_utils juce::juce_recommended_config_flags)
