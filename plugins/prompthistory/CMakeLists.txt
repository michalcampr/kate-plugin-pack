cmake_minimum_required(VERSION 3.22)
project(kate-prompt-history
    VERSION 0.1.1
    DESCRIPTION "Kate plugin listing your Claude Code prompts with the first line of each answer"
    HOMEPAGE_URL "https://github.com/michalcampr/kate-prompt-history"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BUILD_PLUGIN "Build the Kate plugin (needs KF6 TextEditor)" ON)
if(BUILD_PLUGIN)
    # Before find_package(Qt6): Qt pulls in GNUInstallDirs and KDE paths would inherit from it.
    find_package(ECM 6.0 REQUIRED NO_MODULE)
    list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
    include(KDEInstallDirs6)
    include(KDECMakeSettings)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Widgets Concurrent Test)

add_library(prompthistorycore STATIC src/core/sessionparser.cpp src/core/transcriptstore.cpp)
target_include_directories(prompthistorycore PUBLIC src/core)
target_link_libraries(prompthistorycore PUBLIC Qt6::Core)

add_library(prompthistoryui STATIC src/ui/historytree.cpp)
target_include_directories(prompthistoryui PUBLIC src/ui)
target_link_libraries(prompthistoryui PUBLIC prompthistorycore Qt6::Widgets)

add_executable(prompthistory-dump tools/prompthistory-dump.cpp)
target_link_libraries(prompthistory-dump PRIVATE prompthistorycore)

if(BUILD_PLUGIN)
    find_package(KF6 6.0 REQUIRED COMPONENTS TextEditor CoreAddons)
    kcoreaddons_add_plugin(prompthistoryplugin SOURCES src/plugin/prompthistoryplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
    target_link_libraries(prompthistoryplugin PRIVATE prompthistoryui KF6::TextEditor KF6::CoreAddons Qt6::Concurrent)

    # The package must be built with CMAKE_INSTALL_PREFIX=/usr: only then does KDEInstallDirs put
    # the plugin into Qt's own plugin dir, where Kate finds it without QT_PLUGIN_PATH.
    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
    set(CPACK_PACKAGE_VENDOR "Michal Campr")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${PROJECT_DESCRIPTION})
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Michal Campr")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE ${PROJECT_HOMEPAGE_URL})
    set(CPACK_DEBIAN_PACKAGE_SECTION editors)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS kate)
    include(CPack)
endif()

enable_testing()
foreach(test sessionparsertest transcriptstoretest historytreetest)
    add_executable(${test} tests/${test}.cpp)
    target_link_libraries(${test} PRIVATE prompthistoryui Qt6::Test)
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
