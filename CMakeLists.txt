cmake_minimum_required(VERSION 3.21)
project(GlassDS VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt 6.5+ recommandé (effet de flou « verre »). Le build de dév Linux tolère 6.4 (flou désactivé automatiquement).
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia Network)
# Shader du filtre HD : facultatif (si le module manque, le filtre HD retombe automatiquement sur « Lissée »)
find_package(Qt6 OPTIONAL_COMPONENTS ShaderTools)
qt_standard_project_setup()

qt_add_executable(glassds WIN32 src/main.cpp src/libretro_host.cpp src/audio_out.cpp src/gamepad.cpp src/gl_backend.cpp)

set(GLASS_QML
    Main.qml ScreensLayer.qml ScreenPanel.qml SideBar.qml IconButton.qml Icon.qml GlassPanel.qml
    BlurBackdrop.qml Ambient.qml Background.qml SettingsPanel.qml Toast.qml Theme.qml Icons.qml)
set(GLASS_QML_PATHS "")
foreach(f ${GLASS_QML})
    set_source_files_properties(qml/${f} PROPERTIES QT_RESOURCE_ALIAS ${f})
    list(APPEND GLASS_QML_PATHS qml/${f})
endforeach()
set_source_files_properties(qml/Theme.qml qml/Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(glassds
    URI GlassDS
    VERSION 1.0
    RESOURCE_PREFIX /
    SOURCES
        src/emulator.h src/emulator.cpp
        src/prefs.h src/prefs.cpp
        src/screen_item.h src/screen_item.cpp
        src/updater.h src/updater.cpp
    QML_FILES ${GLASS_QML_PATHS}
)

if(Qt6ShaderTools_FOUND)
    qt_add_shaders(glassds "glassds_shaders"
        PREFIX "/GlassDS"
        FILES shaders/hd.frag
    )
else()
    message(WARNING "Qt6ShaderTools introuvable : le filtre HD (4K) sera indisponible.")
endif()

target_include_directories(glassds PRIVATE third_party/libretro src)
target_link_libraries(glassds PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Network)
target_compile_definitions(glassds PRIVATE GLASSDS_VERSION="${PROJECT_VERSION}")
qt_add_resources(glassds "app_assets" PREFIX "/" FILES resources/icon.png)
if(WIN32)
    enable_language(RC)
    target_sources(glassds PRIVATE resources/glassds.rc)   # icône de l'exécutable
    target_link_libraries(glassds PRIVATE winmm xinput)
    set_target_properties(glassds PROPERTIES OUTPUT_NAME GlassDS)
endif()

# Faux core de démonstration (optionnel) : cmake -DGLASSDS_TESTCORE=ON
option(GLASSDS_TESTCORE "Compiler le faux core libretro de test" OFF)
if(GLASSDS_TESTCORE)
    add_library(testcore_libretro SHARED tools/testcore/testcore.c)
    target_include_directories(testcore_libretro PRIVATE third_party/libretro)
    if(NOT WIN32)
        target_link_libraries(testcore_libretro PRIVATE m)
    endif()
    set_target_properties(testcore_libretro PROPERTIES PREFIX "")
endif()
