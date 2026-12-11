cmake_minimum_required(VERSION 3.22)

project(MultiFX VERSION 0.1.0 LANGUAGES C CXX)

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

add_subdirectory(libs/JUCE)

juce_add_plugin(MultiFX
    COMPANY_NAME "MultiFX Dev"
    BUNDLE_ID com.multifxdev.multifx
    PLUGIN_MANUFACTURER_CODE Mfxd        # 4 karakter, en az bir buyuk harf
    PLUGIN_CODE Mfx1                     # 4 karakter, tam olarak bir buyuk harf
    FORMATS VST3 Standalone
    PRODUCT_NAME "MultiFX"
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
set(MULTIFX_CORE_SOURCES
    Source/chain/EffectChain.cpp
    Source/chain/StateMigration.cpp
    Source/amp/AmpModels.cpp
    Source/amp/VoicedAmpModel.cpp
    Source/blocks/AmpBlock.cpp
    Source/blocks/CabBlock.cpp
    Source/blocks/DelayBlock.cpp
    Source/blocks/DriveBlock.cpp
    Source/blocks/EqBlock.cpp
    Source/blocks/GateBlock.cpp
    Source/blocks/ModulationBlock.cpp
    Source/blocks/ReverbBlock.cpp
    Source/cab/BuiltInCab.cpp
    Source/dsp/EchoDelay.cpp
    Source/drive/DrivePedal.cpp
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

target_sources(MultiFX
    PRIVATE
        ${MULTIFX_CORE_SOURCES}
        Source/Parameters.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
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

target_include_directories(MultiFX PRIVATE Source)

# Plugin'e gomulu dosyalar. PRESET_PROMPT.md: preset menusundeki "AI prompt'unu
# kopyala" (Docs testi dosyayi parametrelerle guncel tutar).
juce_add_binary_data(MultiFXBinaryData
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES docs/PRESET_PROMPT.md)

target_compile_definitions(MultiFX
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        # ASIO: JUCE 8.0.11+ Steinberg ASIO SDK header'larini kendi icinde
        # getiriyor (GPLv3 / Steinberg lisansi). Harici SDK gerekmez.
        JUCE_ASIO=1)

target_link_libraries(MultiFX
    PRIVATE
        MultiFXBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

#==============================================================================
# Unit test'ler: ctest --preset debug
option(MULTIFX_BUILD_TESTS "MultiFX unit test'lerini derle" ON)

if(MULTIFX_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(MultiFXTests PRODUCT_NAME "MultiFXTests")

    target_sources(MultiFXTests
        PRIVATE
            ${MULTIFX_CORE_SOURCES}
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
            Tools/OfflineRender/RenderCore.cpp)

    target_include_directories(MultiFXTests PRIVATE Source Tools/OfflineRender)

    target_compile_definitions(MultiFXTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            # DocsTests: docs/ ve presets/ repodan okunur.
            MULTIFX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    target_link_libraries(MultiFXTests
        PRIVATE
            juce::juce_audio_processors
            juce::juce_audio_formats
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    add_test(NAME MultiFXTests COMMAND MultiFXTests)
endif()

# Offline render araci: DI wav -> her amp modeli (varsayilan ayarlar) -> Renders/*.wav + rapor.
option(MULTIFX_BUILD_TOOLS "Offline render aracini (MultiFXRender) derle" ON)

if(MULTIFX_BUILD_TOOLS)
    juce_add_console_app(MultiFXRender PRODUCT_NAME "MultiFXRender")

    target_sources(MultiFXRender
        PRIVATE
            ${MULTIFX_CORE_SOURCES}
            Tools/OfflineRender/RenderCore.cpp
            Tools/OfflineRender/RenderMain.cpp)

    target_include_directories(MultiFXRender PRIVATE Source Tools/OfflineRender)

    target_compile_definitions(MultiFXRender
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)

    target_link_libraries(MultiFXRender
        PRIVATE
            juce::juce_audio_processors
            juce::juce_audio_formats
            juce::juce_dsp
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
