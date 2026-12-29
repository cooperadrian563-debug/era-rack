cmake_minimum_required(VERSION 3.22)
project(EraRack VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} juce)
else()
  include(FetchContent)
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()
set(FORMATS VST3)
if(APPLE)
  list(APPEND FORMATS AU)
endif()
juce_add_plugin(EraRack
  PRODUCT_NAME "Era Rack"
  BUNDLE_ID com.erarack.plugin
  COMPANY_NAME "Era Rack"
  PLUGIN_MANUFACTURER_CODE Erck
  PLUGIN_CODE Era1
  FORMATS ${FORMATS}
  VST3_CATEGORIES Fx
  AU_MAIN_TYPE kAudioUnitType_Effect)
target_sources(EraRack PRIVATE Source/Plugin.cpp)
target_compile_definitions(EraRack PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(EraRack PRIVATE juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)
