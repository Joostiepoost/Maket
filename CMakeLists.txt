# Maket — composing with snippets: a roll with slots, a build surface, a render
# Build instructions: see README.md (short version: ./build.sh)

cmake_minimum_required(VERSION 3.22)

# Apple Silicon only, macOS 12 or newer.
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")

project(Maket VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# The build stage this source stands at. Maket shows it behind its version
# number as the release candidate ("0.2.0 rc18b"), at the right of the tab row
# and in About Maket, so that it is clear which build is being tested.
set(MAKET_BUILD_STAGE "18b")

# --- JUCE --------------------------------------------------------------------
# By default JUCE is downloaded automatically (first build takes a few minutes).
# Set MAKET_JUCE_PATH to use a local copy instead (for example Projet's or
# Trajet's build/_deps/juce-src, to skip the download).
set(MAKET_JUCE_PATH "" CACHE PATH "Optional path to a local JUCE checkout")

if(MAKET_JUCE_PATH)
    add_subdirectory(${MAKET_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- Verovio (stage 11e) -----------------------------------------------------
# The engraving library that draws the preview of a quantized roll (LGPL 3,
# github.com/rism-digital/verovio). Like JUCE it is downloaded at the first
# build (about 50 MB) and built once, which takes a few minutes. Set
# MAKET_VEROVIO_PATH to use a local copy of version 6.4.1 instead.
# Only its sources are used, in a library of Maket's own with what Maket
# needs of it: MusicXML in, SVG out. Its other readers (Humdrum, Plaine and
# Easie, ABC ...) are left out. It needs C++20; Maket's own code stays C++17.
set(MAKET_VEROVIO_PATH "" CACHE PATH "Optional path to a local Verovio checkout (version-6.4.1)")

if(MAKET_VEROVIO_PATH)
    set(MAKET_VEROVIO_DIR "${MAKET_VEROVIO_PATH}")
else()
    include(FetchContent)
    # (SOURCE_SUBDIR names a folder without a build file, so that only the download is done)
    FetchContent_Declare(verovio
        GIT_REPOSITORY https://github.com/rism-digital/verovio.git
        GIT_TAG        version-6.4.1
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  include/vrv)
    FetchContent_MakeAvailable(verovio)
    set(MAKET_VEROVIO_DIR "${verovio_SOURCE_DIR}")
endif()

file(GLOB MAKET_VEROVIO_SOURCES
    "${MAKET_VEROVIO_DIR}/src/*.cpp"
    "${MAKET_VEROVIO_DIR}/src/midi/*.cpp"
    "${MAKET_VEROVIO_DIR}/src/crc/*.cpp"
    "${MAKET_VEROVIO_DIR}/libmei/dist/*.cpp"
    "${MAKET_VEROVIO_DIR}/libmei/addons/*.cpp")
list(APPEND MAKET_VEROVIO_SOURCES
    "${MAKET_VEROVIO_DIR}/src/json/jsonxx.cc"
    "${MAKET_VEROVIO_DIR}/src/pugi/pugixml.cpp")
if(NOT EXISTS "${MAKET_VEROVIO_DIR}/src/toolkit.cpp")
    message(FATAL_ERROR "Verovio's sources were not found in ${MAKET_VEROVIO_DIR}")
endif()

add_library(MaketEngraver STATIC ${MAKET_VEROVIO_SOURCES} Source/Engraving/Engraver.cpp)
target_include_directories(MaketEngraver SYSTEM PRIVATE
    "${MAKET_VEROVIO_DIR}/include"
    "${MAKET_VEROVIO_DIR}/include/crc"
    "${MAKET_VEROVIO_DIR}/include/hum"
    "${MAKET_VEROVIO_DIR}/include/json"
    "${MAKET_VEROVIO_DIR}/include/midi"
    "${MAKET_VEROVIO_DIR}/include/pugi"
    "${MAKET_VEROVIO_DIR}/include/tuning-library"
    "${MAKET_VEROVIO_DIR}/include/vrv"
    "${MAKET_VEROVIO_DIR}/include/zip"
    "${MAKET_VEROVIO_DIR}/libmei/dist"
    "${MAKET_VEROVIO_DIR}/libmei/addons")
target_compile_definitions(MaketEngraver PRIVATE
    NO_HUMDRUM_SUPPORT NO_PAE_SUPPORT NO_ABC_SUPPORT NO_GABC_SUPPORT NO_DARMS_SUPPORT NO_MXL_SUPPORT NO_RUNTIME
    RESOURCE_DIR="${MAKET_VEROVIO_DIR}/data")
set_target_properties(MaketEngraver PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
# Somebody else's code: built without warnings (Maket's own file in this library keeps the compiler's usual ones).
set_source_files_properties(${MAKET_VEROVIO_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

# --- Sources without interface code --------------------------------------------
# Model, file formats, engines and notation. They are listed apart because the
# console test program builds them too, without the window. Nothing in this
# list may include interface code (Source/UI, MainComponent).
set(MAKET_CORE_SOURCES
    Source/Model/AppInfo.cpp
    Source/Model/Settings.cpp
    Source/Model/WindowState.cpp
    Source/Model/Project.cpp
    Source/Sound/Resampler.cpp
    Source/Sound/Sound.cpp
    Source/Sound/SoundPlayer.cpp
    Source/Sound/SurfaceEngine.cpp
    Source/Engine/SurfaceNotes.cpp
    Source/Model/Surface.cpp
    Source/Model/Render.cpp
    Source/Model/SnippetFolders.cpp
    Source/Model/HelpText.cpp
    Source/Model/Bindings.cpp
    Source/Model/RollEdit.cpp
    Source/Model/SlotPlan.cpp
    Source/Model/SlotEdit.cpp
    Source/Model/CurveEdit.cpp
    Source/Model/SlotClip.cpp
    Source/Model/Dynamics.cpp
    Source/Model/DynamicsApply.cpp
    Source/Model/Edition.cpp
    Source/Model/Formula.cpp
    Source/Model/Script.cpp
    Source/Model/HelperServer.cpp
    Source/Model/Helper.cpp
    Source/Model/RollExport.cpp
    Source/Model/RollImport.cpp
    Source/Model/VoiceEdit.cpp
    Source/Model/MarkerEdit.cpp
    Source/Model/Bars.cpp
    Source/Model/Quantize.cpp
    Source/Model/MusicalTime.cpp
    Source/Model/Proportion.cpp
    Source/Model/ProportionStrip.cpp
    Source/Notation/Miniature.cpp
    Source/Model/Llll.cpp
    Source/Model/Roll.cpp
    Source/Formats/LlllText.cpp
    Source/Formats/BachRoll.cpp
    Source/Formats/BachScore.cpp
    Source/Formats/BachShelf.cpp
    Source/Formats/MusicXml.cpp
    Source/Engraving/EngravedText.cpp
    Source/Formats/MidiFile.cpp
    Source/Formats/OpenMusic.cpp
    Source/Formats/RollFiles.cpp
    Source/Formats/Spear.cpp
    Source/Engine/Osc.cpp
    Source/Engine/OscSender.cpp
    Source/Engine/OpenEngine.cpp
    Source/Engine/OscScheduler.cpp
    Source/Engine/ConTimbre.cpp
    Source/Engine/TimingTest.cpp
    Source/Engine/ConTimbreMapping.cpp
    Source/Engine/PlayerStudy.cpp
    Source/Engine/Playing.cpp
    Source/Engine/StreamClock.cpp
    Source/Engine/Synth.cpp
    Source/Engine/Soundfont.cpp
    Source/Engine/TinySoundFont.cpp
    Source/Engine/Transport.cpp
    Source/Engine/MidiMapping.cpp
    Source/Engine/MidiScheduler.cpp
    Source/Engine/PluginRack.cpp
    Source/Model/PluginGuard.cpp
    Source/Notation/Chords.cpp
    Source/Notation/Glides.cpp
    Source/Notation/Spelling.cpp
    Source/Notation/Staves.cpp)

# MAKET_VEROVIO_DATA: where Verovio's music fonts stand in its source. The app carries its own copy (below); this
# is where it looks when that copy is not there, and where the test program reads them.
set(MAKET_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    MAKET_VERSION="${PROJECT_VERSION}"
    MAKET_BUILD_STAGE="${MAKET_BUILD_STAGE}"
    MAKET_VEROVIO_DATA="${MAKET_VEROVIO_DIR}/data")


# --- The app -----------------------------------------------------------------
# NSAppSleepDisabled: macOS does not "nap" Maket when it is not in front. A
# napping app's timers fire up to a tenth of a second late, and so would its
# notes (measured at stage 1d). Source/Platform/BusyActivity says the same to
# the system while Maket plays; this entry holds whatever the app is doing.
juce_add_gui_app(Maket
    PRODUCT_NAME        "Maket"
    COMPANY_NAME        "Maket"
    BUNDLE_ID           "com.maket.app"
    VERSION             ${PROJECT_VERSION}
    MICROPHONE_PERMISSION_ENABLED FALSE
    PLIST_TO_MERGE      "<plist><dict><key>NSAppSleepDisabled</key><true/><key>LSAppNapIsDisabled</key><true/></dict></plist>")

juce_generate_juce_header(Maket)

target_sources(Maket PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/UI/Theme.cpp
    Source/UI/Tabs.cpp
    Source/UI/TabBar.cpp
    Source/UI/EmptyPage.cpp
    Source/UI/Inspector.cpp
    Source/UI/PanelButton.cpp
    Source/UI/PreferencesPage.cpp
    Source/UI/KeysPage.cpp
    Source/UI/SlotsPage.cpp
    Source/UI/InstrumentsPage.cpp
    Source/UI/ImportWindow.cpp
    Source/UI/SlotWindow.cpp
    Source/UI/EditionPanel.cpp
    Source/UI/ScriptWindow.cpp
    Source/UI/HelpWindow.cpp
    Source/UI/CurveGraph.cpp
    Source/UI/UtilitiesPage.cpp
    Source/UI/MusicFont.cpp
    Source/UI/RollView.cpp
    Source/UI/EditionPage.cpp
    Source/UI/EngravedPreview.cpp
    Source/UI/LibraryPage.cpp
    Source/UI/SoundPage.cpp
    Source/UI/SurfacePage.cpp
    Source/UI/ProportionStripView.cpp
    Source/Audio/AudioOutput.cpp
    Source/Audio/MidiPorts.cpp
    Source/Plugins/PluginCatalogue.cpp
    Source/Plugins/PluginHost.cpp
    Source/UI/OscTestPage.cpp
    Source/UI/TimingTestPage.cpp
    Source/UI/ConTimbreTestPage.cpp
    Source/UI/PlayerStudyPage.cpp
    ${MAKET_CORE_SOURCES})

# What differs per operating system. On macOS a few lines of Objective-C.
if(APPLE)
    target_sources(Maket PRIVATE Source/Platform/BusyActivity.mm)
else()
    target_sources(Maket PRIVATE Source/Platform/BusyActivity.cpp)
endif()

target_compile_definitions(Maket PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Maket,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Maket,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_LADSPA=0
    ${MAKET_DEFINITIONS})

# Stage 8a: instrument plugins inside Maket. Audio Units exist on a Mac only; VST3 everywhere.
# CoreAudioKit holds the plain panel macOS gives an Audio Unit that has no window of its own (AUGenericView). JUCE's
# hosting code uses it but names the framework only in its module juce_audio_utils, which Maket does not use, so it
# is linked here by name. (Without it the app does not link on a Mac: found on Joost's Mac, 13 Dec 2026.)
if(APPLE)
    target_compile_definitions(Maket PRIVATE JUCE_PLUGINHOST_AU=1)
    target_link_libraries(Maket PRIVATE "-framework CoreAudioKit")
endif()

# Files built into the app: the Bravura music font (SIL Open Font License, see Resources/Fonts), and what the
# Help window shows: the topics of the folder Help (every help-*.md there, in the order of their names), the
# credits, and the licence.
file(GLOB MAKET_HELP_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Help/help-*.md")
juce_add_binary_data(MaketData SOURCES
    Resources/Fonts/Bravura.otf
    ${MAKET_HELP_FILES}
    Help/credits.txt
    LICENSE.md)

target_link_libraries(Maket
    PRIVATE
        MaketData
        MaketEngraver
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_gui_extra
        juce::juce_javascript
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Verovio's music fonts go with the app: in a Mac's app bundle under Resources, elsewhere beside the program.
if(APPLE)
    set(MAKET_ENGRAVER_DATA "$<TARGET_BUNDLE_CONTENT_DIR:Maket>/Resources/verovio")
else()
    set(MAKET_ENGRAVER_DATA "$<TARGET_FILE_DIR:Maket>/verovio")
endif()
add_custom_command(TARGET Maket POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MAKET_VEROVIO_DIR}/data" "${MAKET_ENGRAVER_DATA}"
    COMMENT "Copying Verovio's music fonts into the app")

# TinySoundFont (ThirdParty/TinySoundFont, MIT licence) is somebody else's code: built without Maket's warnings.
set_source_files_properties(Source/Engine/TinySoundFont.cpp PROPERTIES COMPILE_OPTIONS "-w")

# --- Test program (./build.sh tests) -----------------------------------------
# A console program that builds the sources without interface code, runs its
# checks on them and writes Measurements/report.md. Each build step adds its
# own section to it (Tests/MaketTests.cpp).
option(MAKET_BUILD_TESTS "Build the MaketTests console program" OFF)

if(MAKET_BUILD_TESTS)
    juce_add_console_app(MaketTests PRODUCT_NAME "MaketTests")
    juce_generate_juce_header(MaketTests)
    target_sources(MaketTests PRIVATE Tests/MaketTests.cpp Tests/BachTests.cpp Tests/BachWriteTests.cpp Tests/OscTests.cpp Tests/TimingTests.cpp Tests/MappingTests.cpp Tests/StudyTests.cpp Tests/NotationTests.cpp Tests/PlayingTests.cpp Tests/SynthTests.cpp Tests/SpeedTests.cpp Tests/StateTests.cpp Tests/ProjectTests.cpp Tests/SoundTests.cpp Tests/SurfaceTests.cpp Tests/EditTests.cpp Tests/MouseEditTests.cpp Tests/KeyEditTests.cpp Tests/LinearEditTests.cpp Tests/ClipTests.cpp Tests/SlotTests.cpp Tests/GlideTests.cpp Tests/SlotEditTests.cpp Tests/CurveTests.cpp Tests/SlotClipTests.cpp Tests/DynamicsTests.cpp Tests/DynamicsApplyTests.cpp Tests/RollExportTests.cpp Tests/RollImportTests.cpp Tests/VoiceEditTests.cpp Tests/MarkerEditTests.cpp Tests/SoundfontTests.cpp Tests/ClosingTests.cpp Tests/InstrumentTests.cpp Tests/ClosingStep7Tests.cpp Tests/MidiTests.cpp Tests/PluginTests.cpp Tests/PitchTests.cpp Tests/ClosingStep8Tests.cpp Tests/EditionTests.cpp Tests/ScriptTests.cpp Tests/MidiFileTests.cpp Tests/OpenMusicTests.cpp Tests/SpearTests.cpp Tests/ShelfTests.cpp Tests/BarTests.cpp Tests/ScoreTests.cpp Tests/QuantizeTests.cpp Tests/MusicXmlTests.cpp Tests/MusicalTimeTests.cpp Tests/ProportionTests.cpp Tests/RollStripTests.cpp Tests/ComfortTests.cpp
        Tests/StretchTests.cpp Tests/ContainerTests.cpp Tests/FolderTests.cpp Tests/LinkTests.cpp Tests/RenderTests.cpp Tests/OpenEngineTests.cpp
    Tests/OpenFollowTests.cpp Tests/LastStageTests.cpp Tests/HelperTests.cpp ${MAKET_CORE_SOURCES})
    target_compile_definitions(MaketTests PRIVATE
        ${MAKET_DEFINITIONS} JUCE_STANDALONE_APPLICATION=1
        MAKET_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(MaketTests
        PRIVATE
            MaketEngraver
            juce::juce_core
            juce::juce_audio_formats
            juce::juce_javascript
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()
