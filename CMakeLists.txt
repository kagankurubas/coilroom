cmake_minimum_required(VERSION 3.22)

project(Coilroom VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Static MSVC runtime: Standalone .exe ve VST3, hedef makinede ayrıca
# VC++ Redistributable kurulmasını gerektirmez.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libs/JUCE/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE submodule bulunamadi. Su komutu calistirin:\n"
        "  git submodule update --init --recursive")
endif()

# Kaynak dosyalar UTF-8 (Turkce arayuz metinleri, bkz. Source/Utf8.h).
add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

add_subdirectory(libs/JUCE)

juce_add_plugin(Coilroom
    COMPANY_NAME "Coilroom"
    BUNDLE_ID com.coilroom.coilroom
    PLUGIN_MANUFACTURER_CODE Mfxd        # 4 karakter, en az bir buyuk harf
    PLUGIN_CODE Mfx1                     # 4 karakter, tam olarak bir buyuk harf
    FORMATS VST3 Standalone
    PRODUCT_NAME "Coilroom"
    ICON_BIG assets/icon.png             # uygulama/pencere ikonu; JUCE .ico uretir (kurulum da kullanir)
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE   # Program Change -> preset
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx
    # C:\Program Files\Common Files\VST3 admin yetkisi ister; build'i kirmasin.
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

# Plugin'den bagimsiz DSP/zincir kodu: hem plugin'e hem test'lere girer.
set(COILROOM_CORE_SOURCES
    Source/chain/EffectChain.cpp
    Source/chain/StateMigration.cpp
    Source/amp/AmpModels.cpp
    Source/amp/VoicedAmpModel.cpp
    Source/blocks/AmpBlock.cpp
    Source/blocks/CabBlock.cpp
    Source/blocks/DelayBlock.cpp
    Source/blocks/DriveBlock.cpp
    Source/blocks/FuzzBlock.cpp
    Source/blocks/EqBlock.cpp
    Source/blocks/GateBlock.cpp
    Source/blocks/ModulationBlock.cpp
    Source/blocks/ReverbBlock.cpp
    Source/dsp/EchoDelay.cpp
    Source/drive/DrivePedal.cpp
    Source/fuzz/FuzzPedal.cpp
    Source/eq/GuitarEq.cpp
    Source/mod/ModulationEffects.cpp
    Source/mod/RotaryEffect.cpp
    Source/mod/ChorusEffect.cpp
    Source/preset/ChainState.cpp
    Source/preset/FactoryPresets.cpp
    Source/preset/PresetManager.cpp
    Source/preset/PresetReference.cpp
    Source/preset/PresetValidator.cpp
    Source/reverb/FdnReverb.cpp
    Source/reverb/PlateReverb.cpp
    Source/reverb/ReverbAlgorithms.cpp
    Source/tuner/PitchDetector.cpp)

target_sources(Coilroom
    PRIVATE
        ${COILROOM_CORE_SOURCES}
        Source/Parameters.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ui/MainView.cpp
        Source/ui/BlockParameterPanel.cpp
        Source/ui/CoilroomLookAndFeel.cpp
        Source/ui/Theme.cpp
        Source/ui/ChainView.cpp
        Source/ui/BlockExtras.cpp
        Source/ui/GateMeterView.cpp
        Source/ui/EqCurveView.cpp
        Source/ui/IrLoaderView.cpp
        Source/ui/LevelMeter.cpp
        Source/ui/AiToneView.cpp
        Source/ui/PresetBar.cpp
        Source/ui/TunerView.cpp
        Source/ui/TapTempoView.cpp)

target_include_directories(Coilroom PRIVATE Source)

# Plugin'e gomulu dosyalar. PRESET_PROMPT.md: preset menusundeki "AI prompt'unu
# kopyala" (Docs testi dosyayi parametrelerle guncel tutar).
juce_add_binary_data(CoilroomBinaryData
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES docs/PRESET_PROMPT.md)

# Cab blogunun hazir kabin IR'lari (bkz. Source/cab/CabModels.h). Her yapimcinin
# dosyalari kendi lisansiyla: assets/ir/<yapimci>/LICENSE.txt ve CREDITS.md.
juce_add_binary_data(CoilroomCabIrs
    HEADER_NAME CabIrData.h
    NAMESPACE CabIrData
    SOURCES
        assets/ir/zachweeks/TL806-Crimson-57.wav
        assets/ir/zachweeks/TL806-AEA-N22.wav
        assets/ir/zachweeks/TL806-Summed.wav
        assets/ir/darwinscat/rock-02-4x12-grit.wav)

target_compile_definitions(Coilroom
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        # ASIO: JUCE 8.0.11+ Steinberg ASIO SDK header'larini kendi icinde
        # getiriyor (GPLv3 / Steinberg lisansi). Harici SDK gerekmez.
        JUCE_ASIO=1)

target_link_libraries(Coilroom
    PRIVATE
        CoilroomBinaryData
        CoilroomCabIrs
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

#==============================================================================
# Unit test'ler: ctest --preset debug
option(COILROOM_BUILD_TESTS "Coilroom unit test'lerini derle" ON)

if(COILROOM_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(CoilroomTests PRODUCT_NAME "CoilroomTests")

    target_sources(CoilroomTests
        PRIVATE
            ${COILROOM_CORE_SOURCES}
            Tests/TestMain.cpp
            Tests/ChainTests.cpp
            Tests/AmpTests.cpp
            Tests/AmpQualityTests.cpp
            Tests/CabTests.cpp
            Tests/GateTests.cpp
            Tests/DelayTests.cpp
            Tests/ModulationTests.cpp
            Tests/ChorusTests.cpp
            Tests/TempoTests.cpp
            Tests/ReverbTests.cpp
            Tests/DriveTests.cpp
            Tests/FuzzTests.cpp
            Tests/StateMigrationTests.cpp
            Tests/PerformanceTests.cpp
            Tests/OutputLimiterTests.cpp
            Tests/EqTests.cpp
            Tests/PresetTests.cpp
            Tests/PresetValidatorTests.cpp
            Tests/DocsTests.cpp
            Tests/OfflineRenderTests.cpp
            Tests/RobustnessTests.cpp
            Tests/TunerTests.cpp
            Tests/PedalLayoutTests.cpp
            Tools/OfflineRender/RenderCore.cpp)

    target_include_directories(CoilroomTests PRIVATE Source Tools/OfflineRender)

    target_compile_definitions(CoilroomTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            # DocsTests: docs/ ve presets/ repodan okunur.
            COILROOM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    target_link_libraries(CoilroomTests
        PRIVATE
            CoilroomCabIrs
            juce::juce_audio_processors
            juce::juce_audio_formats
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME CoilroomTests COMMAND CoilroomTests)
endif()

# Offline render araci: DI wav -> her amp modeli (varsayilan ayarlar) -> Renders/*.wav + rapor.
option(COILROOM_BUILD_TOOLS "Offline render aracini (CoilroomRender) derle" ON)

if(COILROOM_BUILD_TOOLS)
    juce_add_console_app(CoilroomRender PRODUCT_NAME "CoilroomRender")

    target_sources(CoilroomRender
        PRIVATE
            ${COILROOM_CORE_SOURCES}
            Tools/OfflineRender/RenderCore.cpp
            Tools/OfflineRender/RenderMain.cpp)

    target_include_directories(CoilroomRender PRIVATE Source Tools/OfflineRender)

    target_compile_definitions(CoilroomRender
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)

    target_link_libraries(CoilroomRender
        PRIVATE
            CoilroomCabIrs
            juce::juce_audio_processors
            juce::juce_audio_formats
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
