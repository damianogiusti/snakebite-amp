cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
project(Snakebite VERSION 0.1.0 LANGUAGES C CXX)

# Off, only the parts without JUCE are built: engine, core and their tests.
option(SNAKEBITE_INSTALL "Copy the AU and VST3 into ~/Library/Audio/Plug-Ins after building" ON)
option(SNAKEBITE_PLUGIN "Build the standalone app, AU and VST3 (macOS)" ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The amp's sound, header-only. Must stay free of JUCE.
add_library(SnakebiteEngine INTERFACE)
target_include_directories(SnakebiteEngine INTERFACE engine)

# Controls, presets, signal chain. Must stay free of JUCE.
add_library(SnakebiteCore STATIC core/Parameters.cpp core/PresetLibrary.cpp core/SignalChain.cpp)
target_include_directories(SnakebiteCore PUBLIC core)
target_link_libraries(SnakebiteCore PUBLIC SnakebiteEngine)
target_compile_options(SnakebiteCore PRIVATE -Wall -Wextra)

enable_testing()
find_package(Threads REQUIRED)

add_executable(PresetLibraryTest tests/PresetLibraryTest.cpp)
target_link_libraries(PresetLibraryTest PRIVATE SnakebiteCore)
add_test(NAME PresetLibrary COMMAND PresetLibraryTest)

add_executable(SignalChainTest tests/SignalChainTest.cpp)
target_compile_options(SignalChainTest PRIVATE -Wall -Wextra)
target_link_libraries(SignalChainTest PRIVATE SnakebiteCore Threads::Threads)
add_test(NAME SignalChain COMMAND SignalChainTest)

add_executable(EngineTest tests/EngineTest.cpp)
target_compile_options(EngineTest PRIVATE -ffp-contract=fast -Wall -Wextra)
target_link_libraries(EngineTest PRIVATE SnakebiteEngine Threads::Threads)
add_test(NAME Engine COMMAND EngineTest)

# Bench tools: listening renders and measurements.
foreach(tool render measure spectrum tuner cabinets)
  add_executable(snakebite-${tool} tools/${tool}.cpp)
  target_compile_options(snakebite-${tool} PRIVATE -ffp-contract=fast)
  target_link_libraries(snakebite-${tool} PRIVATE SnakebiteEngine Threads::Threads)
endforeach()

if(EMSCRIPTEN)
  # Tests and tools run under Node: real files, and one thread ready for the test that needs it.
  foreach(program PresetLibraryTest SignalChainTest EngineTest snakebite-render snakebite-measure snakebite-spectrum snakebite-tuner
          snakebite-cabinets)
    target_compile_options(${program} PRIVATE -pthread -msimd128)
    target_link_options(${program} PRIVATE -pthread -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1MB -sPTHREAD_POOL_SIZE=2
                        -sNODERAWFS=1 -sEXIT_RUNTIME=1)
  endforeach()
  target_compile_options(SnakebiteCore PRIVATE -pthread -msimd128)

  # A clean guitar recording for the page's Riff tape. None is in the repository; without it the tape is left out.
  set(SNAKEBITE_RIFF "" CACHE FILEPATH "WAV recorded direct, copied next to the page")

  # The page: one module without threads, loaded by the page and by its audio worklet.
  set(SNAKEBITE_PAGE ${CMAKE_BINARY_DIR}/page)
  add_executable(snakebite web/Bridge.cpp web/BrowserPresetStore.cpp core/Parameters.cpp core/PresetLibrary.cpp
                           core/SignalChain.cpp)
  target_include_directories(snakebite PRIVATE core engine)
  target_compile_options(snakebite PRIVATE -msimd128 -Wall -Wextra)
  target_link_options(snakebite PRIVATE -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,worklet -sFILESYSTEM=0
                      -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB --no-entry
                      -sEXPORTED_FUNCTIONS=_malloc,_free -sINCOMING_MODULE_JS_API=wasmBinary
                      -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToNewUTF8,HEAPF32,HEAPU8)
  set_target_properties(snakebite PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${SNAKEBITE_PAGE} SUFFIX .js)
  add_custom_target(page ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/web/page ${SNAKEBITE_PAGE}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/plugin/images ${SNAKEBITE_PAGE}/images
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/web/images ${SNAKEBITE_PAGE}/images
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/plugin/fonts/BarlowCondensed-SemiBold.ttf
            ${CMAKE_SOURCE_DIR}/plugin/fonts/OFL.txt ${SNAKEBITE_PAGE}
    DEPENDS snakebite)
  if(SNAKEBITE_RIFF)
    add_custom_command(TARGET page POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy ${SNAKEBITE_RIFF} ${SNAKEBITE_PAGE}/riff.wav)
  endif()
endif()

if(NOT SNAKEBITE_PLUGIN)
  return()
endif()

enable_language(OBJC OBJCXX)
add_subdirectory(external/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(Snakebite
  PRODUCT_NAME "Snakebite"
  COMPANY_NAME "Snakebite"
  BUNDLE_ID com.snakebite.amp
  PLUGIN_MANUFACTURER_CODE Snkb
  PLUGIN_CODE Snk1
  FORMATS Standalone AU VST3
  AU_MAIN_TYPE kAudioUnitType_Effect
  VST3_CATEGORIES Fx Distortion
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Snakebite needs the audio input to hear your guitar."
  PLIST_TO_MERGE "<plist><dict><key>CFBundleDevelopmentRegion</key><string>en</string><key>CFBundleLocalizations</key><array><string>en</string><string>it</string></array></dict></plist>"
  COPY_PLUGIN_AFTER_BUILD ${SNAKEBITE_INSTALL})

# rendered by art/make.sh
juce_add_binary_data(SnakebiteImages SOURCES
  plugin/images/amp.jpg plugin/images/pedals.jpg plugin/images/board.jpg plugin/images/paper.jpg plugin/images/knob.png
  plugin/images/selector.png plugin/images/toggle-on.png plugin/images/toggle-off.png
  plugin/images/lamp-amber.png plugin/images/lamp-red.png plugin/images/lamp-board.png
  plugin/fonts/BarlowCondensed-SemiBold.ttf)

target_sources(Snakebite PRIVATE plugin/Processor.cpp plugin/Presets.cpp plugin/FilePresetStore.cpp plugin/Language.mm plugin/Editor.cpp)
target_sources(Snakebite_Standalone PRIVATE plugin/Standalone.cpp)
target_include_directories(Snakebite PRIVATE engine plugin)
target_compile_definitions(Snakebite PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(Snakebite
  PRIVATE SnakebiteImages SnakebiteCore
  PUBLIC juce::juce_audio_utils juce::juce_audio_formats
         juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Drives the real plugin code without a host: sound, state and a picture of the window.
juce_add_console_app(SnakebiteTest PRODUCT_NAME "SnakebiteTest")
target_sources(SnakebiteTest PRIVATE tests/PluginTest.cpp plugin/Processor.cpp plugin/Presets.cpp plugin/FilePresetStore.cpp plugin/Language.mm plugin/Editor.cpp)
target_include_directories(SnakebiteTest PRIVATE engine plugin tools)
target_link_libraries(SnakebiteTest PRIVATE SnakebiteImages SnakebiteCore juce::juce_audio_utils juce::juce_audio_formats)
