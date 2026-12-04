cmake_minimum_required(VERSION 3.22)

# macOS: build for Apple Silicon and Intel, running on macOS 11 and later
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(EXCLA_TUNE VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_PATH is given, otherwise download the pinned release
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(EXCLA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND EXCLA_FORMATS AU)
endif()

juce_add_plugin(ExclaTune
    PRODUCT_NAME "EXCLA TUNE"
    PLUGIN_NAME "EXCLA TUNE"
    DESCRIPTION "Real-time pitch correction"
    COMPANY_NAME "EXCLA AUDIO"
    COMPANY_WEBSITE "https://excla-music.myshopify.com"
    BUNDLE_ID com.exclaaudio.exclatune
    PLUGIN_MANUFACTURER_CODE Excl
    PLUGIN_CODE Xtun
    FORMATS ${EXCLA_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    VST3_CATEGORIES Fx "Pitch Shift")

juce_generate_juce_header(ExclaTune)

# ---- fonts (SIL Open Font License): downloaded once, pinned by hash
set(EXCLA_FONT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts)
set(MONT_BASE https://raw.githubusercontent.com/JulietaUla/Montserrat/555facfb2a18c72c3c0380f0d9c0f060453a9058/fonts/ttf)
foreach(pair "ExtraBold|d3ac6a843d3ba6d5cafd44cf39e437055c8aed7e261010f595f57d3c7b3e2c1b"
             "Medium|dae47428bb041f9716604e0e07b5b0c8585b3bdd8183362f75c69fe7bb3cfaf4"
             "Regular|3e8abe50c44c82e2242e97d1ec8c0d385c4890cdc50447bcdb8605c81a38cfb2")
    string(REPLACE "|" ";" parts "${pair}")
    list(GET parts 0 w)
    list(GET parts 1 h)
    if(NOT EXISTS ${EXCLA_FONT_DIR}/Montserrat-${w}.ttf)
        file(DOWNLOAD ${MONT_BASE}/Montserrat-${w}.ttf ${EXCLA_FONT_DIR}/Montserrat-${w}.ttf EXPECTED_HASH SHA256=${h} TLS_VERIFY ON)
    endif()
endforeach()
if(NOT EXISTS ${EXCLA_FONT_DIR}/Inter-ExtraBold.ttf)
    file(DOWNLOAD https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip ${CMAKE_BINARY_DIR}/inter.zip
         EXPECTED_HASH SHA256=9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e TLS_VERIFY ON)
    file(ARCHIVE_EXTRACT INPUT ${CMAKE_BINARY_DIR}/inter.zip DESTINATION ${CMAKE_BINARY_DIR}/inter PATTERNS "extras/ttf/Inter-*.ttf")
    foreach(w Regular Medium SemiBold Bold ExtraBold)
        file(COPY_FILE ${CMAKE_BINARY_DIR}/inter/extras/ttf/Inter-${w}.ttf ${EXCLA_FONT_DIR}/Inter-${w}.ttf)
    endforeach()
endif()

juce_add_binary_data(ExclaTuneData
    SOURCES
        Resources/fonts/Montserrat-ExtraBold.ttf
        Resources/fonts/Montserrat-Medium.ttf
        Resources/fonts/Montserrat-Regular.ttf
        Resources/fonts/Inter-Regular.ttf
        Resources/fonts/Inter-Medium.ttf
        Resources/fonts/Inter-SemiBold.ttf
        Resources/fonts/Inter-Bold.ttf
        Resources/fonts/Inter-ExtraBold.ttf)

target_sources(ExclaTune PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(ExclaTune PRIVATE Source)

target_compile_definitions(ExclaTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)

target_link_libraries(ExclaTune
    PRIVATE
        ExclaTuneData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline engine test tool (no JUCE): renders audio files through the tuning engine
add_executable(EngineRender tools/render.cpp)
target_include_directories(EngineRender PRIVATE Source)

# ---- developer tools (off by default): plugin host stress test and interface snapshot
option(EXCLA_DEV_TOOLS "Build HostCheck and UISnapshot" OFF)
if(EXCLA_DEV_TOOLS)
    juce_add_console_app(HostCheck PRODUCT_NAME "HostCheck")
    juce_generate_juce_header(HostCheck)
    target_sources(HostCheck PRIVATE tools/HostCheck.cpp)
    target_compile_definitions(HostCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HostCheck PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

    juce_add_console_app(UISnapshot PRODUCT_NAME "UISnapshot")
    juce_generate_juce_header(UISnapshot)
    target_sources(UISnapshot PRIVATE tools/UISnapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(UISnapshot PRIVATE Source)
    target_compile_definitions(UISnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="EXCLA TUNE" JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(UISnapshot PRIVATE ExclaTuneData juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endif()
