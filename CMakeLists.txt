cmake_minimum_required(VERSION 3.22)
project(Verline VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(VERLINE_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.tools/JUCE-8.0.6" CACHE PATH "JUCE 8.0.6 source tree")
set(VERLINE_CORE Source/core/Engine.cpp)
enable_testing()
add_executable(VerlineTests Tests/main.cpp ${VERLINE_CORE})
target_include_directories(VerlineTests PRIVATE Source)
add_test(NAME VerlineDSP COMMAND VerlineTests)
if(NOT MSVC)
    target_compile_options(VerlineTests PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
if(MINGW)
    target_link_options(VerlineTests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
if(EXISTS "${VERLINE_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${VERLINE_JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce" EXCLUDE_FROM_ALL)
    if(APPLE)
        set(IOLINE_ICON_ARGS
            ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon-1024.png"
            ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon-256.png")
    endif()
    # AU is Apple-only (Logic, GarageBand); VST3 and Standalone stay the same.
    set(VERLINE_PLUGIN_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND VERLINE_PLUGIN_FORMATS AU)
    endif()
    juce_add_plugin(Verline
        ${IOLINE_ICON_ARGS}
        COMPANY_NAME "Cdbx"
        BUNDLE_ID "com.codebuff.verline"
        PLUGIN_MANUFACTURER_CODE Cdbx
        PLUGIN_CODE Vrln
        PRODUCT_NAME "verline"
        DESCRIPTION "Echo, backwards"
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "verline needs audio input to process your signal."
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS ${VERLINE_PLUGIN_FORMATS}
        VST3_CATEGORIES "Fx" "Delay")
    target_sources(Verline PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp ${VERLINE_CORE})
    target_include_directories(Verline PRIVATE Source)
    target_compile_definitions(Verline PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_STRICT_REFCOUNTEDPOINTER=1)
    set(VERLINE_WIN_LIBS)
    if(WIN32)
        set(VERLINE_WIN_LIBS wininet winmm ws2_32 ole32 oleaut32 uuid version shlwapi user32 gdi32
            shell32 comdlg32 imm32 rstrtmgr dwmapi d2d1 d3d11 dxgi dcomp windowscodecs setupapi
            crypt32 secur32 winhttp uxtheme oleacc propsys hid shcore dbghelp comctl32 avrt ksuser)
        target_sources(Verline_Standalone PRIVATE Source/platform/win_manifest.rc)
        target_sources(Verline_VST3 PRIVATE Source/platform/dll_manifest.rc)
        if(MSVC)
            set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} /I\"${CMAKE_CURRENT_SOURCE_DIR}/Source/platform\"")
        else()
            set_source_files_properties(Source/platform/win_manifest.rc Source/platform/dll_manifest.rc
                PROPERTIES COMPILE_FLAGS "--include-dir=${CMAKE_CURRENT_SOURCE_DIR}/Source/platform")
        endif()
    endif()
    target_link_libraries(Verline PRIVATE juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags ${VERLINE_WIN_LIBS})
    add_executable(VerlineSmoke Tests/smoke.cpp)
    target_include_directories(VerlineSmoke PRIVATE Source "${VERLINE_JUCE_DIR}/modules")
    target_compile_definitions(VerlineSmoke PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
        JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(VerlineSmoke PRIVATE Verline ${VERLINE_WIN_LIBS})
    if(WIN32)
        target_sources(VerlineSmoke PRIVATE Source/platform/win_manifest.rc)
        if(MSVC)
            foreach(verlineTarget Verline_VST3 Verline_Standalone VerlineSmoke)
                target_link_options(${verlineTarget} PRIVATE /MANIFEST:NO)
            endforeach()
        endif()
    endif()
    if(MINGW)
        foreach(verlineTarget Verline Verline_VST3 Verline_Standalone VerlineSmoke)
            target_link_options(${verlineTarget} PRIVATE -static -static-libgcc -static-libstdc++)
        endforeach()
    endif()
    add_test(NAME VerlineSmoke COMMAND VerlineSmoke --snapshot "${CMAKE_CURRENT_SOURCE_DIR}/docs/screenshots/verline.png")
    if(WIN32)
        add_executable(VerlineVST3Check Tests/vst3.cpp)
        target_include_directories(VerlineVST3Check PRIVATE "${VERLINE_JUCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK")
        if(MINGW)
            target_link_options(VerlineVST3Check PRIVATE -static -static-libgcc -static-libstdc++)
        endif()
        add_test(NAME VerlineVST3Binary COMMAND VerlineVST3Check "$<TARGET_FILE:Verline_VST3>")
    endif()
else()
    message(WARNING "JUCE not found at ${VERLINE_JUCE_DIR}; only DSP tests are available.")
endif()
