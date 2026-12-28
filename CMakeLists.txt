cmake_minimum_required(VERSION 3.22)

# macOS: binario universal (Apple Silicon + Intel), desde macOS 11. Debe ir antes de project().
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(AudioToMidi VERSION 1.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Diagnóstico: -DATM_ASAN=ON compila todo con AddressSanitizer (accesos fuera de sitio y memoria ya liberada). En su propia carpeta: build_asan.bat.
option(ATM_ASAN "Compilar con AddressSanitizer" OFF)
if(ATM_ASAN AND MSVC)
    add_compile_options(/fsanitize=address /Zi /Oy-)
    add_link_options(/DEBUG /INCREMENTAL:NO)
endif()

# JUCE y el adaptador CLAP: los de external/ si están; si no (en los Mac de GitHub), se descargan las mismas versiones.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    add_subdirectory(external/JUCE)
    add_subdirectory(external/clap-juce-extensions EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
    FetchContent_Declare(clapjuce GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG 6bde108329ff9fc24404b79b8b397261a75cf6a8)
    FetchContent_MakeAvailable(juce clapjuce)
endif()

set(ATM_FORMATOS VST3 Standalone)
if(APPLE)
    list(APPEND ATM_FORMATOS AU)
endif()

set(ATM_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    # Carpeta de desarrollo del motor (Python y modelos). Mandan antes WAVIDI_HOME y la que apunta el instalador en el registro.
    ATM_RAIZ="${CMAKE_CURRENT_SOURCE_DIR}")
set(ATM_SOURCES src/Processor.cpp src/Exportador.cpp src/Edicion.cpp src/Tonalidad.cpp src/Afinacion.cpp src/Picos.cpp src/Escucha.cpp src/Sintesis.cpp src/Arrastre.cpp src/Editor.cpp src/ui/Teclas.cpp src/ui/Vista.cpp src/ui/Onda.cpp src/ui/Rollo.cpp src/ui/RolloEditar.cpp src/ui/BarraEdicion.cpp src/ui/Vistas.cpp src/ui/Ficha.cpp src/ui/Conversion.cpp src/ui/MenuPistas.cpp src/ui/Recientes.cpp src/ui/FichaMotor.cpp src/Sesiones.cpp src/Live.cpp src/link/MasterLink.cpp)

# El objetivo conserva el nombre anterior; el producto se llama WAVIDI. Los códigos Bpnd/Atmd no se cambian nunca:
# de ellos sale el identificador VST3 con el que Live encuentra el plugin en los proyectos ya guardados.
juce_add_plugin(AudioToMidi
    COMPANY_NAME "Blackpanda"
    BUNDLE_ID com.blackpanda.wavidi
    PLUGIN_MANUFACTURER_CODE Bpnd
    PLUGIN_CODE Atmd
    FORMATS ${ATM_FORMATOS}
    PRODUCT_NAME "WAVIDI"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE   # en Mac, sin esto el sistema cierra el programa suelto al abrir la entrada de audio
    MICROPHONE_PERMISSION_TEXT "WAVIDI deja pasar el audio de la entrada. No lo graba."
    COPY_PLUGIN_AFTER_BUILD FALSE)

# JUCE no regenera la etiqueta de version de Windows si ya existe: se borra la que sea de otra version o de otro nombre.
set(ATM_RC "${CMAKE_CURRENT_BINARY_DIR}/AudioToMidi_artefacts/JuceLibraryCode/AudioToMidi_resources.rc")
if(EXISTS "${ATM_RC}")
    file(READ "${ATM_RC}" ATM_ETIQUETA)
    string(FIND "${ATM_ETIQUETA}" "\"${PROJECT_VERSION}\\0\"" ATM_MISMA_VERSION)
    string(FIND "${ATM_ETIQUETA}" "\"WAVIDI\\0\"" ATM_MISMO_NOMBRE)
    if(ATM_MISMA_VERSION EQUAL -1 OR ATM_MISMO_NOMBRE EQUAL -1)
        file(REMOVE "${ATM_RC}")
    endif()
endif()
target_sources(AudioToMidi PRIVATE ${ATM_SOURCES})
target_compile_options(AudioToMidi PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(AudioToMidi PUBLIC ${ATM_DEFS})
target_link_libraries(AudioToMidi PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# CLAP mediante el adaptador de la comunidad: JUCE 9.0.4 no trae CLAP propio.
clap_juce_extensions_plugin(TARGET AudioToMidi
    CLAP_ID "com.blackpanda.wavidi"
    CLAP_FEATURES audio-effect analyzer utility stereo)

juce_add_console_app(AtmTests PRODUCT_NAME "AtmTests")
target_sources(AtmTests PRIVATE pruebas/HostTests.cpp pruebas/OndaTests.cpp pruebas/AfinacionTests.cpp pruebas/EdicionTests.cpp pruebas/FlujoTests.cpp pruebas/ControlesTests.cpp pruebas/AguanteTests.cpp pruebas/LiveTests.cpp pruebas/ArrastreWindows.cpp ${ATM_SOURCES})
target_compile_options(AtmTests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(AtmTests PRIVATE ${ATM_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX MASTERLINK_FIRST_PORT=47900
    JucePlugin_Name="WAVIDI" JucePlugin_VersionString="${PROJECT_VERSION}")
target_link_libraries(AtmTests PRIVATE juce::juce_audio_utils $<$<PLATFORM_ID:Windows>:shell32>
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Programa que el motor llama para nombrar los golpes de batería (red de BeatShuffler).
juce_add_console_app(NombrarBateria PRODUCT_NAME "NombrarBateria")
target_sources(NombrarBateria PRIVATE src/bateria/nombrar.cpp src/bateria/dsp/HitClassifier.cpp src/bateria/dsp/NeuralClassifier.cpp)
target_include_directories(NombrarBateria PRIVATE src/bateria)
target_compile_options(NombrarBateria PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(NombrarBateria PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(NombrarBateria PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
add_custom_command(TARGET NombrarBateria POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_FILE:NombrarBateria> "${CMAKE_CURRENT_SOURCE_DIR}/motor/bin/$<TARGET_FILE_NAME:NombrarBateria>")

# Un DAW de prueba: carga el VST3 ya compilado, este o los de versiones anteriores.
juce_add_console_app(AtmHost PRODUCT_NAME "AtmHost")
target_sources(AtmHost PRIVATE pruebas/HostVst3.cpp)
target_compile_options(AtmHost PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_compile_definitions(AtmHost PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 NOMINMAX)
target_link_libraries(AtmHost PRIVATE juce::juce_audio_utils $<$<PLATFORM_ID:Windows>:winmm> $<$<PLATFORM_ID:Windows>:shell32> juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Las pruebas y el motor solo se usan en el propio Mac: compilar también la otra mitad sería tiempo perdido.
if(APPLE)
    set_target_properties(AtmTests AtmHost NombrarBateria PROPERTIES OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")
endif()

# Las guías que abre el botón ? (docs/manual/construir.py). Se copian en cada compilación: pueden cambiar sin que cambie el plugin.
foreach(guia WAVIDI-Guia-rapida.pdf WAVIDI-Guia-completa.pdf)
    list(APPEND ATM_GUIAS "${CMAKE_CURRENT_SOURCE_DIR}/docs/manual/${guia}")
endforeach()
# En Mac, dentro del paquete: lo que hay en Contents/MacOS se firma como programa.
set(ATM_MANUAL_APP Manual)
set(ATM_GUIAS_AU)
if(APPLE)
    set(ATM_MANUAL_APP ../Resources)
    set(ATM_GUIAS_AU "AU|../Resources" "CLAP|../Resources")
endif()
foreach(par "VST3|../Resources" "Standalone|${ATM_MANUAL_APP}" ${ATM_GUIAS_AU})
    string(REPLACE "|" ";" par "${par}")
    list(GET par 0 fmt)
    list(GET par 1 sitio)
    set(sitio "$<TARGET_FILE_DIR:AudioToMidi_${fmt}>/${sitio}")
    add_custom_target(Guias_${fmt} ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${sitio}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ATM_GUIAS} "${sitio}/")
    add_dependencies(Guias_${fmt} AudioToMidi_${fmt})
endforeach()
