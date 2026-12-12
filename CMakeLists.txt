cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
project(SuperNova VERSION 1.0.0 LANGUAGES C CXX)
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

juce_add_plugin(SuperNova
    COMPANY_NAME "Super Nova Audio"
    PLUGIN_MANUFACTURER_CODE Snva
    PLUGIN_CODE Snvc
    FORMATS VST3
    PRODUCT_NAME "SUPER NOVA"
    VST3_CATEGORIES Fx Distortion Dynamics)

target_sources(SuperNova PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(SuperNova PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SuperNova
    PRIVATE juce::juce_audio_processors juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

juce_add_console_app(ClipperTests)
target_sources(ClipperTests PRIVATE Tests/Tests.cpp Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(ClipperTests PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="SUPER NOVA")
target_link_libraries(ClipperTests PRIVATE juce::juce_audio_processors juce::juce_dsp
    juce::juce_recommended_config_flags)
