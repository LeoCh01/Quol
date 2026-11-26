cmake_minimum_required(VERSION 3.23)
project(Quol LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC_COMPILER_PREDEFINES OFF)

# MinGW windres passes include paths unquoted to cc1, breaking paths with spaces.
# The RC file needs no autogen includes, so strip -I flags from windres entirely.
if(MINGW)
    set(CMAKE_RC_COMPILE_OBJECT
        "<CMAKE_RC_COMPILER> -O coff <DEFINES> <SOURCE> <OBJECT>")
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

qt_add_library(quol_core SHARED
    src/core/InputManager.cpp
    src/core/JsonFile.cpp
    src/plugin_api/PluginConfig.cpp
    src/ui/MessageBoard.cpp
    src/ui/QuolPopupWindow.cpp
    src/ui/TitleBar.cpp
    src/ui/QuolWindowLayout.cpp
)

# Public headers define the include root for the executable and are the stable
# surface that plugins compile against.
target_sources(quol_core PUBLIC
    FILE_SET HEADERS
    BASE_DIRS src
    FILES
        src/core/InputManager.hpp
        src/core/JsonFile.hpp
        src/plugin_api/PluginConfig.hpp
        src/ui/MessageBoard.hpp
        src/ui/QuolPopupWindow.hpp
        src/ui/TitleBar.hpp
        src/ui/QuolWindowLayout.hpp
)

target_link_libraries(quol_core PUBLIC Qt6::Widgets Qt6::Network)

qt_add_executable(Quol WIN32
    src/main.cpp
    src/core/AppSettingsManager.cpp
    src/core/LogManager.cpp
    src/core/PluginManager.cpp
    src/core/PluginStoreManager.cpp
    src/core/QuolApplication.cpp
    src/ui/ConfigWindow.cpp
    src/ui/QuolMainWindow.cpp
    src/ui/QuolWindow.cpp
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

target_link_libraries(Quol PRIVATE Qt6::Widgets Qt6::Network quol_core)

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
