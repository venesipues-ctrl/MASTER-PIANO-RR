cmake_minimum_required(VERSION 3.22)
project(MasterPianoRR VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(MasterPianoRR
    PRODUCT_NAME "MASTER-PIANO-RR"  COMPANY_NAME "RR"
    PLUGIN_MANUFACTURER_CODE RRau  PLUGIN_CODE Mpno
    FORMATS VST3  VST3_CATEGORIES Fx)
target_sources(MasterPianoRR PRIVATE Source/Plugin.cpp)
target_compile_definitions(MasterPianoRR PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MasterPianoRR PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
