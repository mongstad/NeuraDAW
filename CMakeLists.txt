# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.21)
set(NEURADAW_LICENSE "GPL-3.0-only")
# The project() SPDX keyword was added in CMake 4.3.
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.3)
    set(license_metadata SPDX_LICENSE "${NEURADAW_LICENSE}")
endif()
project(NeuraDAW VERSION 0.1.0 ${license_metadata} LANGUAGES CXX)
include(GNUInstallDirs)
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets Concurrent)
qt_standard_project_setup()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(neura_core
    src/project.cpp src/library.cpp
    src/audio/engine.cpp src/audio/analysis.cpp
    src/audio/export.cpp src/audio/player.cpp)
target_include_directories(neura_core PUBLIC src)
target_link_libraries(neura_core PUBLIC Qt6::Core)
add_library(neura_ui src/ui/style.cpp src/ui/timeline.cpp src/ui/monitor.cpp
    src/ui/timeline.h src/ui/inspector.h src/ui/librarypanel.h src/ui/window.h
    src/ui/inspector.cpp src/ui/librarypanel.cpp src/ui/window.cpp)
target_link_libraries(neura_ui PUBLIC neura_core Qt6::Widgets Qt6::Concurrent)
qt_add_executable(neuradaw src/main.cpp)
target_link_libraries(neuradaw PRIVATE neura_ui)
set_property(TARGET neuradaw neura_ui neura_core PROPERTY SPDX_LICENSE "${NEURADAW_LICENSE}")

# Supply the same documents in the executable and the install tree.
file(GLOB dependency_notices CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
    "third_party/licenses/*.txt")
qt_add_resources(neura_ui "neuradaw_licenses" PREFIX "/legal"
    FILES LICENSE THIRD_PARTY_NOTICES.md ${dependency_notices})
set(license_dir "${CMAKE_INSTALL_DATADIR}/licenses/NeuraDAW")
install(FILES LICENSE THIRD_PARTY_NOTICES.md DESTINATION "${license_dir}")
install(FILES ${dependency_notices} DESTINATION "${license_dir}/third_party/licenses")
install(TARGETS neuradaw RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(UNIX AND NOT APPLE)
    install(FILES assets/neuradaw.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES assets/neuradaw.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(suite core ui)
        add_executable(test_${suite} tests/${suite}.cpp)
        target_link_libraries(test_${suite} PRIVATE neura_${suite} Qt6::Test)
        add_test(NAME ${suite} COMMAND test_${suite})
    endforeach()
    add_test(NAME license COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DAPP=$<TARGET_FILE:neuradaw>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/license.cmake")
    set_tests_properties(ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
