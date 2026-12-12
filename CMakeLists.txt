cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
project(BaggiDrums VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(JUCE_DIR "" CACHE PATH "Carpeta local de JUCE (opcional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(BaggiDrums
    COMPANY_NAME "Baggi Audio"
    PLUGIN_MANUFACTURER_CODE Bgga
    PLUGIN_CODE Bgdr
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    PRODUCT_NAME "BAGGI DRUMS"
    VST3_CATEGORIES Instrument Drum Sampler)

set(DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)
set(LIBS juce::juce_audio_processors juce::juce_audio_formats juce::juce_dsp)

target_sources(BaggiDrums PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(BaggiDrums PUBLIC ${DEFS})
target_link_libraries(BaggiDrums PRIVATE ${LIBS}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

juce_add_console_app(DrumTests)
target_sources(DrumTests PRIVATE Tests/Tests.cpp Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(DrumTests PRIVATE ${DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="BAGGI DRUMS")
target_link_libraries(DrumTests PRIVATE ${LIBS} juce::juce_recommended_config_flags)
