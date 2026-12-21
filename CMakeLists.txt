cmake_minimum_required(VERSION 3.22)

# Queste impostazioni devono precedere project(): macOS universal + target minimo; MSVC con runtime statico
# (il plugin non richiede il Visual C++ Redistributable).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Versione minima di macOS")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Architetture macOS (universal)")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Limitify VERSION 1.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(LMF_LICENSING "Prova gratuita di 7 giorni + chiave Payhip (server Supabase, prodotto 4) + seriale offline firmato; senza licenza il plug-in e' muto" ON)
option(LMF_BUILD_PLUGIN "Compila il plug-in JUCE (VST3/AU)" ON)
option(LMF_BUILD_TESTS "Compila i test automatici" ON)
option(LMF_BUILD_TOOLS "Compila gli strumenti di sviluppo (snapshot GUI)" OFF)

if(LMF_LICENSING)
    set(LMF_LICENSING_VALUE 1)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Source/LicensePublicKey.h" LMF_PUBKEY_TEXT)
    if(LMF_PUBKEY_TEXT MATCHES "kIsDevKey = true")
        message(WARNING "Licensing uses the DEV public key (Source/LicensePublicKey.h): replace it with the public key of your real key pair (docs/LICENSING.md).")
    endif()
else()
    set(LMF_LICENSING_VALUE 0)
endif()

# NON abilitare mai fast-math: il limiter e il misuratore dipendono dalla semantica IEEE (NaN/inf).
if(MSVC)
    add_compile_options(/fp:precise)
else()
    add_compile_options(-fno-fast-math)
endif()

# ---- DSP (header-only, senza JUCE) e relativi test ----------------------------------------------------------------
add_library(lmf_dsp INTERFACE)
target_include_directories(lmf_dsp INTERFACE Source)
target_compile_features(lmf_dsp INTERFACE cxx_std_17)

if(LMF_BUILD_TESTS)
    enable_testing()
    add_executable(lmf_dsp_tests Tests/dsp_tests.cpp)
    target_link_libraries(lmf_dsp_tests PRIVATE lmf_dsp)
    target_compile_options(lmf_dsp_tests PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-O2 -Wall -Wextra>)
    add_test(NAME dsp_tests COMMAND lmf_dsp_tests)
endif()

if(LMF_BUILD_PLUGIN)
    # JUCE: -DJUCE_DIR=/percorso/JUCE (offline) oppure third_party/JUCE (se presente) oppure FetchContent (8.0.15).
    set(JUCE_DIR "" CACHE PATH "Percorso di un sorgente JUCE (opzionale)")
    if(NOT JUCE_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
        set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE")
    endif()
    if(JUCE_DIR)
        add_subdirectory("${JUCE_DIR}" juce EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    set(LMF_FORMATS VST3)
    if(APPLE)
        list(APPEND LMF_FORMATS AU)
    endif()

    juce_add_plugin(Limitify
        COMPANY_NAME "Creative Audio Tools"
        COMPANY_WEBSITE "https://creativeaudiotools.com"
        PRODUCT_NAME "Limitify"
        PLUGIN_NAME "Limitify"
        PLUGIN_MANUFACTURER_CODE CrAt
        PLUGIN_CODE Lmfy
        FORMATS ${LMF_FORMATS}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        VST3_CATEGORIES "Fx" "Dynamics"
        AU_MAIN_TYPE "kAudioUnitType_Effect"
        COPY_PLUGIN_AFTER_BUILD FALSE
        BUNDLE_ID com.creativeaudiotools.limitify)

    target_sources(Limitify PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(Limitify PUBLIC Source)

    target_compile_definitions(Limitify PUBLIC
        LMF_LICENSING=${LMF_LICENSING_VALUE}
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=${LMF_LICENSING_VALUE}
        JUCE_LOAD_CURL_SYMBOLS_LAZILY=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0)

    target_link_libraries(Limitify
        PRIVATE
            lmf_dsp
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if(MSVC)
        target_compile_options(Limitify PUBLIC /utf-8)
    endif()

    if(LMF_BUILD_TESTS)
        juce_add_console_app(LimitifyTests PRODUCT_NAME "LimitifyTests")
        target_sources(LimitifyTests PRIVATE Tests/JuceTests.cpp)
        target_include_directories(LimitifyTests PRIVATE Source)
        target_compile_definitions(LimitifyTests PRIVATE JUCE_UNIT_TESTS=1 JUCE_MODAL_LOOPS_PERMITTED=1)
        target_link_libraries(LimitifyTests PRIVATE Limitify juce::juce_audio_utils
            PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
        add_test(NAME LimitifyTests COMMAND LimitifyTests)
    endif()
endif()
