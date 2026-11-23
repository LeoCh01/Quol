cmake_minimum_required(VERSION 3.16)
project(Quol LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOMOC_COMPILER_PREDEFINES OFF)

# MinGW windres passes include paths unquoted to cc1, breaking paths with spaces.
# The RC file needs no autogen includes, so strip -I flags from windres entirely.
if(MINGW)
    set(CMAKE_RC_COMPILE_OBJECT
        "<CMAKE_RC_COMPILER> -O coff <DEFINES> <SOURCE> <OBJECT>")
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)

add_library(quol_core SHARED
    src/core/InputManager.cpp
    src/core/InputManager.hpp
    src/core/JsonFile.cpp
    src/core/JsonFile.hpp
    src/plugin_api/PluginConfig.cpp
    src/plugin_api/PluginConfig.hpp
    src/ui/TitleBar.cpp
    src/ui/TitleBar.hpp
    src/ui/QuolWindowLayout.cpp
    src/ui/QuolWindowLayout.hpp
    src/ui/QuolPopupWindow.cpp
    src/ui/QuolPopupWindow.hpp
    src/ui/MessageBoard.cpp
    src/ui/MessageBoard.hpp
)

target_include_directories(quol_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(quol_core PUBLIC Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)

set_target_properties(quol_core PROPERTIES
    AUTOMOC_COMPILER_PREDEFINES OFF
)

add_executable(Quol WIN32
    src/main.cpp
    src/core/AppSettingsManager.cpp
    src/core/LogManager.cpp
    src/core/PluginManager.cpp
    src/core/PluginStoreManager.cpp
    src/core/QuolApplication.cpp
    src/ui/ConfigWindow.cpp
    src/ui/QuolWindow.cpp
    src/ui/QuolMainWindow.cpp
    src/ui/SplashScreen.cpp
    src/ui/TransitionManager.cpp
    src/ui/UpdateNotifier.cpp
)

if (WIN32)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/res/app_icon.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc
        @ONLY
    )
    target_sources(Quol PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc)
endif()

target_include_directories(Quol PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(Quol PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network quol_core)

# Assets are link dependencies so editing them re-runs the copies below without a recompile.
file(GLOB_RECURSE _quol_assets CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/res/*"
    "${CMAKE_CURRENT_SOURCE_DIR}/plugins/quol/res/*"
)
set_property(TARGET Quol APPEND PROPERTY LINK_DEPENDS
    ${_quol_assets}
    "${CMAKE_CURRENT_SOURCE_DIR}/settings.json"
)

add_custom_command(TARGET Quol POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/settings.json
        $<TARGET_FILE_DIR:Quol>/settings.json
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/quol/res
        $<TARGET_FILE_DIR:Quol>/plugins/quol/res
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/res
        $<TARGET_FILE_DIR:Quol>/res
)
