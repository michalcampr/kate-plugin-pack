cmake_minimum_required(VERSION 3.22)
project(kate-middle-drag-carets
    VERSION 0.1.0
    DESCRIPTION "Kate plugin: drag with the middle mouse button to put a caret on every line"
    HOMEPAGE_URL "https://github.com/michalcampr/kate-middle-drag-carets"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Before find_package(Qt6): Qt pulls in GNUInstallDirs and KDE paths would inherit from it.
find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs6)
include(KDECMakeSettings)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Widgets Test)
find_package(KF6 6.0 REQUIRED COMPONENTS TextEditor CoreAddons)

add_library(middledrag STATIC src/middledrag.cpp)
target_include_directories(middledrag PUBLIC src)
target_link_libraries(middledrag PUBLIC KF6::TextEditor Qt6::Widgets)

kcoreaddons_add_plugin(middledragcarets SOURCES src/middledragplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
target_link_libraries(middledragcarets PRIVATE middledrag KF6::TextEditor KF6::CoreAddons)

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

enable_testing()
add_executable(middledragtest tests/middledragtest.cpp)
target_link_libraries(middledragtest PRIVATE middledrag Qt6::Test)
add_test(NAME middledragtest COMMAND middledragtest)
set_tests_properties(middledragtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
