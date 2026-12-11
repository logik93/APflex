cmake_minimum_required(VERSION 3.25)
project(APflex VERSION 0.3.11 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 3af3ce009f6a02f6fa651008fffb5b41743a9fab)
FetchContent_Declare(clap_juce
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 3837f4a6ed2ab0ba46aba69ae5b7041c7c64ce74)
FetchContent_MakeAvailable(JUCE clap_juce)

juce_add_binary_data(APflexResponses
    HEADER_NAME APflexResponses.h
    NAMESPACE APflexResponses
    SOURCES resources/RoomResponses.bin resources/DrivenRooms.bin
            resources/ImpulseTails.bin resources/DrivenTails.bin)
# Each generated initializer can require several GB of compiler memory.
set_property(GLOBAL APPEND PROPERTY JOB_POOLS apflex_response_compile=1)
set_property(TARGET APflexResponses PROPERTY JOB_POOL_COMPILE apflex_response_compile)

juce_add_plugin(APflex
    COMPANY_NAME wavelogik
    BUNDLE_ID org.apflex.apflex
    PLUGIN_MANUFACTURER_CODE Apfx
    PLUGIN_CODE Flex
    PRODUCT_NAME APflex
    FORMATS VST3
    VST3_CATEGORIES Fx Modulation
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_MIDI_INPUT TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)
clap_juce_extensions_plugin(TARGET APflex
    CLAP_ID org.apflex.apflex
    CLAP_FEATURES audio-effect multi-effects trance-gate stereo)

if(MSVC)
    target_compile_options(APflex PRIVATE /Zc:lambda)
endif()

target_sources(APflex PRIVATE src/Engine.cpp src/Processor.cpp src/Editor.cpp src/LegacyPreset.cpp src/MeasuredReverb.cpp)
set(APFLEX_RELEASE_VERSION "${PROJECT_VERSION}")
if(PROJECT_VERSION_PATCH EQUAL 0)
    set(APFLEX_RELEASE_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
endif()
target_compile_definitions(APflex PRIVATE APFLEX_RELEASE_VERSION="${APFLEX_RELEASE_VERSION}")
target_compile_definitions(APflex PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CAMERA=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0)
target_link_libraries(APflex PRIVATE juce::juce_audio_utils APflexResponses
    PUBLIC juce::juce_recommended_config_flags)

include(CTest)
if(BUILD_TESTING)
    add_executable(apflex_dsp_test tests/EngineTest.cpp src/Engine.cpp src/MeasuredReverb.cpp)
    target_include_directories(apflex_dsp_test PRIVATE src)
    target_link_libraries(apflex_dsp_test PRIVATE APflexResponses)
    add_test(NAME apflex_dsp COMMAND apflex_dsp_test)
    add_executable(apflex_preset_test tests/LegacyPresetTest.cpp src/LegacyPreset.cpp)
    target_include_directories(apflex_preset_test PRIVATE src)
    target_compile_definitions(apflex_preset_test PRIVATE JUCE_USE_CURL=0)
    target_link_libraries(apflex_preset_test PRIVATE juce::juce_core)
    add_test(NAME apflex_presets COMMAND apflex_preset_test)
endif()

if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(X11 REQUIRED)
    add_executable(apflex_format_test tests/FormatTest.cpp)
    target_include_directories(apflex_format_test PRIVATE
        "${juce_SOURCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK"
        "${clap_juce_SOURCE_DIR}/clap-libs/clap/include")
    target_link_libraries(apflex_format_test PRIVATE ${CMAKE_DL_LIBS} X11::X11)
    add_dependencies(apflex_format_test APflex_VST3 APflex_CLAP)
    add_test(NAME apflex_formats COMMAND apflex_format_test
        "$<TARGET_FILE:APflex_CLAP>" "$<TARGET_FILE:APflex_VST3>")
endif()
