# SPDX-FileCopyrightText: 2026 Khaoyu Studio
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.22)

project(cutefish-font-manager
    VERSION 1.1.0
    DESCRIPTION "Font Manager for Cutefish OS"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)

# Prefer the local .toolkit-prefix if present.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.toolkit-prefix/lib/cmake/CutefishToolkit")
    list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.toolkit-prefix")
endif()

find_package(CutefishToolkit REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Fontconfig REQUIRED IMPORTED_TARGET fontconfig)
pkg_check_modules(Freetype REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(HarfBuzz REQUIRED IMPORTED_TARGET harfbuzz)

add_executable(cutefish-font-manager
    src/main.cpp
    src/font_database.cpp
    src/font_installer.cpp
    src/font_preview_cache.cpp
    src/font_repository.cpp
    src/ui/colors.cpp
    src/ui/widgets.cpp
    src/ui/preview_canvas.cpp
    src/ui/glyph_grid.cpp
    src/ui/install_dialog.cpp
    src/ui/font_manager_window.cpp
)

target_include_directories(cutefish-font-manager PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(cutefish-font-manager PRIVATE
    Cutefish::Toolkit
    PkgConfig::Fontconfig
    PkgConfig::Freetype
    PkgConfig::HarfBuzz
)

target_compile_definitions(cutefish-font-manager PRIVATE
    FONT_MANAGER_VERSION="${PROJECT_VERSION}"
)

install(TARGETS cutefish-font-manager
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES cutefish-font-manager.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

include(CTest)
if(BUILD_TESTING)
    add_executable(classification-test
        tests/classification_test.cpp
        src/font_database.cpp
    )
    target_include_directories(classification-test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(classification-test PRIVATE
        Cutefish::Toolkit
        PkgConfig::Fontconfig
        PkgConfig::Freetype
        PkgConfig::HarfBuzz
    )
    add_test(NAME classification COMMAND classification-test)
    # The test links the toolkit, so it needs to find it from the build tree
    # the same way the app does, wherever the toolkit was installed.
    if(TARGET Cutefish::Toolkit)
        get_target_property(_toolkit_location Cutefish::Toolkit IMPORTED_LOCATION_RELEASE)
        if(_toolkit_location)
            get_filename_component(_toolkit_dir "${_toolkit_location}" DIRECTORY)
            set_tests_properties(classification PROPERTIES
                ENVIRONMENT "LD_LIBRARY_PATH=${_toolkit_dir}:$ENV{LD_LIBRARY_PATH}"
            )
        endif()
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/icon.png")
    install(FILES assets/icons/icon.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
        RENAME cutefish-font-manager.png
    )
    install(FILES assets/icons/icon.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps
        RENAME cutefish-font-manager.png
    )
endif()
