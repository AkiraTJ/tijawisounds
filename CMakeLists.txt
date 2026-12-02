cmake_minimum_required(VERSION 3.22)
project(TakeformVocal VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(TAKEFORM_JUCE_DIR "" CACHE PATH "Path to the JUCE 8.0.12 source tree")
if(TAKEFORM_JUCE_DIR)
    add_subdirectory("${TAKEFORM_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(TakeformVocal
    COMPANY_NAME "Takeform Audio"
    BUNDLE_ID "audio.takeform.vocal"
    PLUGIN_MANUFACTURER_CODE Tfrm
    PLUGIN_CODE TfVc
    PRODUCT_NAME "tijawisounds"
    DESCRIPTION "Vocal chain and preset processor"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(TijawiPortrait NAMESPACE TijawiPortrait HEADER_NAME TijawiPortrait.h
    SOURCES Assets/Portrait.png Assets/mini-portrait.png)
juce_add_binary_data(TijawiFonts NAMESPACE TijawiFonts HEADER_NAME TijawiFonts.h
    SOURCES Assets/NeueMachina-Light.otf Assets/NeueMachina-Regular.otf Assets/NeueMachina-Ultrabold.otf)
target_sources(TakeformVocal PRIVATE
    Source/Chain.cpp Source/Presets.cpp Source/Rack.cpp Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(TakeformVocal PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_PLUGINHOST_VST3=1)
target_link_libraries(TakeformVocal PRIVATE
    TijawiPortrait TijawiFonts juce::juce_audio_processors juce::juce_audio_devices juce::juce_audio_utils
    juce::juce_recommended_config_flags)

option(TAKEFORM_BUILD_CHECKS "Build the processor smoke test" OFF)
if(TAKEFORM_BUILD_CHECKS)
    juce_add_console_app(TakeformCheck PRODUCT_NAME "Takeform Check")
    target_sources(TakeformCheck PRIVATE Tests/HostCheck.cpp)
    target_link_libraries(TakeformCheck PRIVATE TakeformVocal juce::juce_audio_processors)
endif()
