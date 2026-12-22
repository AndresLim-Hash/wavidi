cmake_minimum_required(VERSION 3.22)
project(AudioToMidi VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(external/JUCE)

set(ATM_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Carpeta donde vive el motor (Python y modelos). Se puede cambiar con la variable AUDIOTOMIDI_HOME.
    ATM_RAIZ="${CMAKE_CURRENT_SOURCE_DIR}")
set(ATM_SOURCES src/Processor.cpp src/Editor.cpp)

juce_add_plugin(AudioToMidi
    COMPANY_NAME "Blackpanda"
    BUNDLE_ID com.blackpanda.audiotomidi
    PLUGIN_MANUFACTURER_CODE Bpnd
    PLUGIN_CODE Atmd
    FORMATS VST3 Standalone
    PRODUCT_NAME "AudioToMidi"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Analyzer
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(AudioToMidi PRIVATE ${ATM_SOURCES})
target_compile_options(AudioToMidi PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(AudioToMidi PUBLIC ${ATM_DEFS})
target_link_libraries(AudioToMidi PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

juce_add_console_app(AtmTests PRODUCT_NAME "AtmTests")
target_sources(AtmTests PRIVATE pruebas/HostTests.cpp ${ATM_SOURCES})
target_compile_options(AtmTests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(AtmTests PRIVATE ${ATM_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX
    JucePlugin_Name="AudioToMidi" JucePlugin_VersionString="${PROJECT_VERSION}")
target_link_libraries(AtmTests PRIVATE juce::juce_audio_utils shell32
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
