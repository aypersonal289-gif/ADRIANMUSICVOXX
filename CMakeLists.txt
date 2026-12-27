cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS minimo")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Binario universal")
endif()

project(AdrianMusicVox VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE: usa una copia local (-DJUCE_DIR=...) o la descarga automaticamente.
set(JUCE_DIR "" CACHE PATH "Carpeta local de JUCE (opcional)")
if(JUCE_DIR)
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(AdrianMusicVox
    PRODUCT_NAME "ADRIANMUSICVOX"
    COMPANY_NAME "AdrianMusic"
    BUNDLE_ID com.adrianmusic.vox
    PLUGIN_MANUFACTURER_CODE Admu
    PLUGIN_CODE Amvx
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "ADRIANMUSICVOX necesita el microfono para capturar la voz."
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(AdrianMusicVoxAssets SOURCES
    assets/fonts/Barlow-Medium.ttf
    assets/fonts/Barlow-SemiBold.ttf
    assets/fonts/BarlowCondensed-Bold.ttf)

target_sources(AdrianMusicVox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/dsp/StutterEngine.cpp
    Source/dsp/ClipTools.cpp
    Source/ui/Theme.cpp
    Source/ui/Controls.cpp
    Source/ui/WaveformView.cpp
    Source/ui/SettingsPanel.cpp)

target_compile_definitions(AdrianMusicVox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AdrianMusicVox
    PRIVATE
        AdrianMusicVoxAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(AMV_BUILD_TESTS "Compilar las pruebas" OFF)
if(AMV_BUILD_TESTS)
    add_executable(AmvTests tests/Tests.cpp)
    target_link_libraries(AmvTests PRIVATE AdrianMusicVox)
    target_include_directories(AmvTests PRIVATE
        $<TARGET_PROPERTY:AdrianMusicVox,INCLUDE_DIRECTORIES>)
    target_compile_definitions(AmvTests PRIVATE
        $<TARGET_PROPERTY:AdrianMusicVox,COMPILE_DEFINITIONS>)
endif()
