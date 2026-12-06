cmake_minimum_required(VERSION 3.22)

# macOS: build for Apple Silicon and Intel, running on macOS 11 and later
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# EXCLA AUDIO plugins (EXCLA TUNE, ESSER, 2A, 76, MB, EXCITER, EQP1A, CHANNEL, DOUBLER, SATURATOR ...), sharing one brand (Shared/) and one font set
project(EXCLA_AUDIO VERSION 1.23.0 LANGUAGES C CXX)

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

# ---- brand fonts (SIL Open Font License): downloaded once, pinned by hash
set(EXCLA_FONT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts)
set(ARCHIVO_BASE https://raw.githubusercontent.com/Omnibus-Type/Archivo/211127690e8ff106c36c935f7e5e697114cff103/fonts/ttf)
foreach(pair "ArchivoExpanded-BlackItalic|f71a468f9fd77c9e2a8f1a0dd898131fa3b69d6049a4ca8ca7184a1a629cd489"
             "ArchivoExpanded-SemiBold|477294342b225706dc0e52f2eaa0e2da2114ca38fb3131bf34466abbc9cdf9a0")
    string(REPLACE "|" ";" parts "${pair}")
    list(GET parts 0 f)
    list(GET parts 1 h)
    if(NOT EXISTS ${EXCLA_FONT_DIR}/${f}.ttf)
        file(DOWNLOAD ${ARCHIVO_BASE}/${f}.ttf ${EXCLA_FONT_DIR}/${f}.ttf EXPECTED_HASH SHA256=${h} TLS_VERIFY ON)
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

juce_add_binary_data(ExclaFonts
    SOURCES
        Resources/fonts/ArchivoExpanded-BlackItalic.ttf
        Resources/fonts/ArchivoExpanded-SemiBold.ttf
        Resources/fonts/Inter-Regular.ttf
        Resources/fonts/Inter-Medium.ttf
        Resources/fonts/Inter-SemiBold.ttf
        Resources/fonts/Inter-Bold.ttf
        Resources/fonts/Inter-ExtraBold.ttf)

# settings every EXCLA plugin shares
function(excla_configure target)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Shared)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)
    target_link_libraries(${target}
        PRIVATE
            ExclaFonts
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

#==============================================================================
# EXCLA TUNE: real-time pitch correction
juce_add_plugin(ExclaTune
    VERSION 1.1.0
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
target_sources(ExclaTune PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(ExclaTune PRIVATE Source)
excla_configure(ExclaTune)

#==============================================================================
# EXCLA ESSER: de-esser
juce_add_plugin(ExclaEsser
    VERSION 1.0.0
    PRODUCT_NAME "EXCLA ESSER"
    PLUGIN_NAME "EXCLA ESSER"
    DESCRIPTION "De-esser"
    COMPANY_NAME "EXCLA AUDIO"
    COMPANY_WEBSITE "https://excla-music.myshopify.com"
    BUNDLE_ID com.exclaaudio.exclaesser
    PLUGIN_MANUFACTURER_CODE Excl
    PLUGIN_CODE Xess
    FORMATS ${EXCLA_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics)
juce_generate_juce_header(ExclaEsser)
target_sources(ExclaEsser PRIVATE Esser/Source/PluginProcessor.cpp Esser/Source/PluginEditor.cpp)
target_include_directories(ExclaEsser PRIVATE Esser/Source)
excla_configure(ExclaEsser)

#==============================================================================
# EXCLA 2A: opto compressor (LA-2A style)
juce_add_plugin(Excla2A
    VERSION 1.0.0
    PRODUCT_NAME "EXCLA 2A"
    PLUGIN_NAME "EXCLA 2A"
    DESCRIPTION "Opto compressor"
    COMPANY_NAME "EXCLA AUDIO"
    COMPANY_WEBSITE "https://excla-music.myshopify.com"
    BUNDLE_ID com.exclaaudio.excla2a
    PLUGIN_MANUFACTURER_CODE Excl
    PLUGIN_CODE Xla2
    FORMATS ${EXCLA_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics)
juce_generate_juce_header(Excla2A)
target_sources(Excla2A PRIVATE TwoA/Source/PluginProcessor.cpp TwoA/Source/PluginEditor.cpp)
target_include_directories(Excla2A PRIVATE TwoA/Source)
excla_configure(Excla2A)

#==============================================================================
# EXCLA 76: FET compressor (1176 style)
juce_add_plugin(Excla76
    VERSION 1.0.0
    PRODUCT_NAME "EXCLA 76"
    PLUGIN_NAME "EXCLA 76"
    DESCRIPTION "FET compressor"
    COMPANY_NAME "EXCLA AUDIO"
    COMPANY_WEBSITE "https://excla-music.myshopify.com"
    BUNDLE_ID com.exclaaudio.excla76
    PLUGIN_MANUFACTURER_CODE Excl
    PLUGIN_CODE X176
    FORMATS ${EXCLA_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics)
juce_generate_juce_header(Excla76)
target_sources(Excla76 PRIVATE SevenSix/Source/PluginProcessor.cpp SevenSix/Source/PluginEditor.cpp)
target_include_directories(Excla76 PRIVATE SevenSix/Source)
excla_configure(Excla76)

#==============================================================================
# EXCLA MB: six-band dynamics (C6 / Pro-MB style)
juce_add_plugin(ExclaMB
    VERSION 1.0.0
    PRODUCT_NAME "EXCLA MB"
    PLUGIN_NAME "EXCLA MB"
    DESCRIPTION "Multiband dynamics"
    COMPANY_NAME "EXCLA AUDIO"
    COMPANY_WEBSITE "https://excla-music.myshopify.com"
    BUNDLE_ID com.exclaaudio.exclamb
    PLUGIN_MANUFACTURER_CODE Excl
    PLUGIN_CODE Xmbd
    FORMATS ${EXCLA_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics)
juce_generate_juce_header(ExclaMB)
target_sources(ExclaMB PRIVATE MB/Source/PluginProcessor.cpp MB/Source/PluginEditor.cpp)
target_include_directories(ExclaMB PRIVATE MB/Source)
excla_configure(ExclaMB)

#==============================================================================
# Newer plugins share one set of options: excla_plugin(<target> <folder> <name> <code> <description> <VST3 category>)
set(EXCLA_PLUGINS_GENERIC "")
function(excla_plugin target dir name code desc category)
    string(TOLOWER ${target} bundle)
    juce_add_plugin(${target}
        VERSION 1.0.0
        PRODUCT_NAME "${name}"
        PLUGIN_NAME "${name}"
        DESCRIPTION "${desc}"
        COMPANY_NAME "EXCLA AUDIO"
        COMPANY_WEBSITE "https://excla-music.myshopify.com"
        BUNDLE_ID com.exclaaudio.${bundle}
        PLUGIN_MANUFACTURER_CODE Excl
        PLUGIN_CODE ${code}
        FORMATS ${EXCLA_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx ${category})
    juce_generate_juce_header(${target})
    target_sources(${target} PRIVATE ${dir}/Source/PluginProcessor.cpp ${dir}/Source/PluginEditor.cpp)
    target_include_directories(${target} PRIVATE ${dir}/Source)
    excla_configure(${target})
    set(EXCLA_PLUGINS_GENERIC ${EXCLA_PLUGINS_GENERIC} "${dir}|${name}" PARENT_SCOPE)
endfunction()

# EXCLA EXCITER: vintage aural exciter (Aphex Vintage Aural Exciter style)
excla_plugin(ExclaExciter Exciter "EXCLA EXCITER" Xexc "Vintage aural exciter" Distortion)

# EXCLA EQP1A: passive program equalizer (Pultec EQP-1A style)
excla_plugin(ExclaEQP1A EQP1A "EXCLA EQP1A" Xeqp "Program equalizer" EQ)

# EXCLA CHANNEL: console channel strip (SSL 4000 E style)
excla_plugin(ExclaChannel Channel "EXCLA CHANNEL" Xchn "Channel strip" EQ)

# EXCLA DOUBLER: two-voice doubler (Waves Doubler 2 style)
excla_plugin(ExclaDoubler Doubler "EXCLA DOUBLER" Xdbl "Doubler" Modulation)

# EXCLA SATURATOR: console saturation (Waves Abbey Road Saturator style)
excla_plugin(ExclaSaturator Saturator "EXCLA SATURATOR" Xsat "Analog harmonic saturator" Distortion)

# EXCLA MOVEMENT: AM / FM / rotation modulator (Waves MondoMod style)
excla_plugin(ExclaMovement Movement "EXCLA MOVEMENT" Xmov "AM FM rotation modulator" Modulation)

# EXCLA TAPE: tape machine and tape echo (Waves Abbey Road J37 style)
excla_plugin(ExclaTape Tape "EXCLA TAPE" Xtap "Tape machine" Distortion)

# EXCLA PLATES: four plate reverbs (Waves Abbey Road Reverb Plates style)
excla_plugin(ExclaPlates Plates "EXCLA PLATES" Xplt "Plate reverb" Reverb)

# EXCLA NICE VOX: adaptive vocal smoother (Waves Silk Vocal style)
excla_plugin(ExclaNiceVox NiceVox "EXCLA NICE VOX" Xnvx "Adaptive vocal smoother" EQ)

# EXCLA DELAY: analog tempo delay (Waves H-Delay style)
excla_plugin(ExclaDelay Delay "EXCLA DELAY" Xdly "Analog tempo delay" Delay)

# EXCLA FLANGER: tape flanger (Waves MetaFlanger style)
excla_plugin(ExclaFlanger Flanger "EXCLA FLANGER" Xflg "Tape flanger" Modulation)

# EXCLA NS1: one-fader noise suppressor (Waves NS1 style)
excla_plugin(ExclaNS1 NS1 "EXCLA NS1" Xns1 "Noise suppressor" Restoration)

# EXCLA MV2: low and high level compressor (Waves MV2 style)
excla_plugin(ExclaMV2 MV2 "EXCLA MV2" Xmv2 "Low and high level compressor" Dynamics)

# EXCLA VOCAL RIDER: automatic vocal gain rider (Waves Vocal Rider style)
excla_plugin(ExclaVocalRider VocalRider "EXCLA VOCAL RIDER" Xvrd "Automatic vocal rider" Dynamics)

# EXCLA EQ: six band parametric equalizer (FabFilter Pro-Q style)
excla_plugin(ExclaEQ EQ "EXCLA EQ" Xeq1 "Parametric equalizer" EQ)

# EXCLA LIMITER: true peak lookahead limiter (FabFilter Pro-L style)
excla_plugin(ExclaLimiter Limiter "EXCLA LIMITER" Xlim "True peak limiter" Dynamics)

# EXCLA AIR: dynamic high frequency processor (Slate Digital Fresh Air style)
excla_plugin(ExclaAir Air "EXCLA AIR" Xair "Dynamic air enhancer" EQ)

# EXCLA VERB: vintage algorithmic reverb (Valhalla VintageVerb style)
excla_plugin(ExclaVerb Verb "EXCLA VERB" Xvrb "Vintage algorithmic reverb" Reverb)

#==============================================================================
# Offline engine test tools (no JUCE)
add_executable(EngineRender tools/render.cpp)
target_include_directories(EngineRender PRIVATE Source)
add_executable(EsserRender tools/esser_render.cpp)
add_executable(EsserCheck tools/esser_check.cpp)
add_executable(TwoARender tools/twoa_render.cpp)
add_executable(SevenSixRender tools/sevensix_render.cpp)
add_executable(MBRender tools/mb_render.cpp)
add_executable(ExciterRender tools/exciter_render.cpp)
add_executable(EQP1ARender tools/eqp1a_render.cpp)
add_executable(ChannelRender tools/channel_render.cpp)
add_executable(DoublerRender tools/doubler_render.cpp)
add_executable(SaturatorRender tools/saturator_render.cpp)
add_executable(MovementRender tools/movement_render.cpp)
add_executable(TapeRender tools/tape_render.cpp)
add_executable(PlatesRender tools/plates_render.cpp)
add_executable(NiceVoxRender tools/nicevox_render.cpp)
add_executable(DelayRender tools/delay_render.cpp)
add_executable(FlangerRender tools/flanger_render.cpp)
add_executable(NS1Render tools/ns1_render.cpp)
add_executable(MV2Render tools/mv2_render.cpp)
add_executable(VocalRiderRender tools/vocalrider_render.cpp)
add_executable(EQRender tools/eq_render.cpp)
add_executable(LimiterRender tools/limiter_render.cpp)
add_executable(AirRender tools/air_render.cpp)
add_executable(VerbRender tools/verb_render.cpp)

# ---- developer tools (off by default): plugin host stress test and interface snapshots
option(EXCLA_DEV_TOOLS "Build HostCheck and the UI snapshot tools" OFF)
if(EXCLA_DEV_TOOLS)
    juce_add_console_app(HostCheck PRODUCT_NAME "HostCheck")
    juce_generate_juce_header(HostCheck)
    target_sources(HostCheck PRIVATE tools/HostCheck.cpp)
    target_compile_definitions(HostCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HostCheck PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

    foreach(p Tune Esser TwoA SevenSix MB)
        juce_add_console_app(UISnapshot${p} PRODUCT_NAME "UISnapshot${p}")
        juce_generate_juce_header(UISnapshot${p})
        if(p STREQUAL "Tune")
            set(src Source)
            set(pname "EXCLA TUNE")
            set(pver 1.1.0)
        elseif(p STREQUAL "Esser")
            set(src Esser/Source)
            set(pname "EXCLA ESSER")
            set(pver 1.0.0)
            target_compile_definitions(UISnapshot${p} PRIVATE EXCLA_SNAPSHOT_ESSER=1)
        elseif(p STREQUAL "TwoA")
            set(src TwoA/Source)
            set(pname "EXCLA 2A")
            set(pver 1.0.0)
            target_compile_definitions(UISnapshot${p} PRIVATE EXCLA_SNAPSHOT_2A=1)
        elseif(p STREQUAL "SevenSix")
            set(src SevenSix/Source)
            set(pname "EXCLA 76")
            set(pver 1.0.0)
            target_compile_definitions(UISnapshot${p} PRIVATE EXCLA_SNAPSHOT_76=1)
        else()
            set(src MB/Source)
            set(pname "EXCLA MB")
            set(pver 1.0.0)
            target_compile_definitions(UISnapshot${p} PRIVATE EXCLA_SNAPSHOT_MB=1)
        endif()
        target_sources(UISnapshot${p} PRIVATE tools/UISnapshot.cpp ${src}/PluginProcessor.cpp ${src}/PluginEditor.cpp)
        target_include_directories(UISnapshot${p} PRIVATE ${src} Shared)
        target_compile_definitions(UISnapshot${p} PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
            JucePlugin_Name="${pname}" JucePlugin_VersionString="${pver}")
        target_link_libraries(UISnapshot${p} PRIVATE ExclaFonts juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    endforeach()

    # newer plugins: one snapshot tool each, named after the folder (UISnapshotExciter ...)
    foreach(entry ${EXCLA_PLUGINS_GENERIC})
        string(REPLACE "|" ";" parts "${entry}")
        list(GET parts 0 dir)
        list(GET parts 1 pname)
        juce_add_console_app(UISnapshot${dir} PRODUCT_NAME "UISnapshot${dir}")
        juce_generate_juce_header(UISnapshot${dir})
        target_sources(UISnapshot${dir} PRIVATE tools/UISnapshot.cpp ${dir}/Source/PluginProcessor.cpp ${dir}/Source/PluginEditor.cpp)
        target_include_directories(UISnapshot${dir} PRIVATE ${dir}/Source Shared)
        target_compile_definitions(UISnapshot${dir} PRIVATE EXCLA_SNAPSHOT_GENERIC=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
            JucePlugin_Name="${pname}" JucePlugin_VersionString="1.0.0")
        target_link_libraries(UISnapshot${dir} PRIVATE ExclaFonts juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    endforeach()
endif()
