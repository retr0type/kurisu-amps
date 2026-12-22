# Kurisu — personal amp sim (JUCE + NeuralAmpModelerCore)
# (Renamed from HALE in Kurisu 1.0 — see KURISU-1.0-NOTES.md. Fix 26
# was the final HALE build.)
# Mac-first (VST3 + AU + Standalone), Windows VST3 from the same tree later.
#
# Pinned dependencies (vendored under libs/, see README.md):
#   JUCE                    8.0.15  (tag, shallow clone)
#   NeuralAmpModelerCore    98e6836298529c130241c3a54fc990a2c841f3ec (2026-12-17 main)
#   Eigen                   bc3b39870ecb690a623a3f49149a358b95c5781d (NAM core submodule pin)

cmake_minimum_required(VERSION 3.24)  # 3.24+ for $<LINK_LIBRARY:WHOLE_ARCHIVE,...>

project(Kurisu VERSION 1.4.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)            # NeuralAmpModelerCore requires C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary on macOS" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

add_subdirectory(libs/JUCE)

# ---------------------------------------------------------------- NAM core ---
# The core's own CMake only builds its command-line tools, so compile its
# sources into a static library here (same glob its tools/CMakeLists.txt uses).
file(GLOB_RECURSE NAM_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore/NAM/*.cpp")

# NAM architectures self-register via static objects in their .cpp files
# (container.cpp registers "SlimmableContainer", the WaveNet files register
# theirs). Nothing references those objects, so a normal static-library link
# dead-strips them and get_dsp() fails with "No config parser registered for
# architecture: SlimmableContainer" — the Mac standalone hit exactly this,
# and Fix 1 (OBJECT library) was not enough because JUCE puts the plugin's
# shared code into an intermediate static library, where stripping can still
# happen at the final link. The robust fix is below: NAMCore stays a static
# library, but each FINAL binary target (Standalone/VST3/AU) links it with
# WHOLE_ARCHIVE, forcing every object in, registration included.
add_library(NAMCore STATIC ${NAM_CORE_SOURCES})
set_target_properties(NAMCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(NAMCore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore/Dependencies/eigen"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore/Dependencies/nlohmann")
target_compile_features(NAMCore PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(NAMCore PRIVATE /O2)
else()
    target_compile_options(NAMCore PRIVATE -O3)
endif()

# ------------------------------------------------------------------ plugin ---
juce_add_plugin(Kurisu
    COMPANY_NAME                "Chris Hale"
    BUNDLE_ID                   "com.chrishale.kurisu"
    PLUGIN_MANUFACTURER_CODE    CHal
    PLUGIN_CODE                 Kuri
    FORMATS                     VST3 AU Standalone
    PRODUCT_NAME                "Kurisu"
    ICON_BIG                    Resources/icon.png
    ICON_SMALL                  Resources/icon.png
    DESCRIPTION                 "Chris Hale's 6505+ Lead (NAM) amp sim"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "Kurisu needs audio input access to hear your guitar through your interface."
    VST3_CATEGORIES             "Fx|Distortion"
    AU_MAIN_TYPE                "kAudioUnitType_Effect")

juce_generate_juce_header(Kurisu)

juce_add_binary_data(HaleBinaryData SOURCES
    Resources/Amp.nam
    Resources/Boost.nam
    Resources/Clean.nam
    Resources/IR.wav
    Resources/Reverb48.wav
    Resources/plate.png
    Resources/plate-blackout.png
    Resources/plate-seigaiha.png
    Resources/knob-sprite.png
    Resources/kuri.png
    Resources/badge.png
    Resources/badge-classic.png
    Resources/badge-blackout.png
    Resources/badge-seigaiha.png
    Resources/pedal-boost.png
    Resources/pedal-comp.png
    Resources/pedal-chorus.png
    Resources/pedal-delay.png
    Resources/pedal-reverb.png
    # Fix 42: Chris's eight factory presets ride inside the binary
    # (byte-identical copies of presets/*.xml) and are written to
    # Presets/Factory/ by installFactoryPresetsIfNeeded. The install
    # finds them through BinaryData::originalFilenames, so the
    # resource symbol names never matter.
    "Resources/80s Chorus Clean.xml"
    "Resources/Ambient Clean.xml"
    "Resources/Bluesy.xml"
    "Resources/Crunch.xml"
    "Resources/Fast Lead.xml"
    "Resources/Glass Clean.xml"
    "Resources/Heavy Rhythm.xml"
    "Resources/Soaring Lead.xml")

target_sources(Kurisu PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/UpdateChecker.cpp)

target_include_directories(Kurisu PRIVATE Source)

target_compile_definitions(Kurisu PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    # Fix 38: the ONE source of truth for user-visible version strings
    # (header stamp, About page). Bump PROJECT_VERSION above and every
    # surface follows; the sources must never hardcode the literal.
    KURISU_VERSION_STRING="${PROJECT_VERSION}")

target_include_directories(Kurisu PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore/Dependencies/eigen"
    "${CMAKE_CURRENT_SOURCE_DIR}/libs/NeuralAmpModelerCore/Dependencies/nlohmann")

target_link_libraries(Kurisu PRIVATE
    HaleBinaryData
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Force the WHOLE NAMCore archive into each final binary so the architectures'
# self-registration objects survive linking (see the NAMCore note above).
# CMake 3.24+ maps WHOLE_ARCHIVE to -force_load (Apple), --whole-archive
# (GNU) and /WHOLEARCHIVE (MSVC) as appropriate.
foreach(_hale_target Kurisu_Standalone Kurisu_VST3 Kurisu_AU)
    if(TARGET ${_hale_target})
        target_link_libraries(${_hale_target} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,NAMCore>")
    endif()
endforeach()

# ---------------------------------------------------------------------------
# Stable code signing (macOS, Fix 12; fallback fixed in Fix 31): if a
# self-signed "HALE Dev" code signing identity exists in the login
# keychain, sign every artefact with it after building. macOS ties the
# microphone (TCC) grant to the app's signing identity — ad-hoc
# signatures change every build, which is why the standalone kept
# re-asking for mic permission; a stable identity makes the grant
# persist across rebuilds. Without the identity the artefacts are
# ad-hoc signed instead, so the standalone still gets a TCC identity:
# a completely UNSIGNED app gets no microphone prompt at all (Fix 31 —
# before that fix this branch claimed "ad-hoc" but never ran codesign,
# and the unsigned standalone silently received zero input).
if(APPLE)
    execute_process(COMMAND /usr/bin/security find-identity -p codesigning -v
                    OUTPUT_VARIABLE HALE_SIGN_IDS ERROR_QUIET
                    OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(HALE_SIGN_IDS MATCHES "HALE Dev")
        foreach(_hale_target Kurisu_Standalone Kurisu_VST3 Kurisu_AU)
            if(TARGET ${_hale_target})
                add_custom_command(TARGET ${_hale_target} POST_BUILD
                    COMMAND /usr/bin/codesign --force --deep --sign "HALE Dev"
                            "$<TARGET_BUNDLE_DIR:${_hale_target}>"
                    COMMENT "Signing ${_hale_target} with the HALE Dev identity")
            endif()
        endforeach()
        message(STATUS "Kurisu: 'HALE Dev' signing identity found — artefacts will be stably signed")
    else()
        foreach(_hale_target Kurisu_Standalone Kurisu_VST3 Kurisu_AU)
            if(TARGET ${_hale_target})
                add_custom_command(TARGET ${_hale_target} POST_BUILD
                    COMMAND /usr/bin/codesign --force --deep --sign -
                            "$<TARGET_BUNDLE_DIR:${_hale_target}>"
                    COMMENT "Ad-hoc signing ${_hale_target} (no 'HALE Dev' identity found)")
            endif()
        endforeach()
        message(STATUS "Kurisu: no 'HALE Dev' signing identity — artefacts will be ad-hoc signed (macOS will re-ask mic permission per build)")
    endif()
endif()
