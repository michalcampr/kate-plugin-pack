cmake_minimum_required(VERSION 3.22)
project(kate-git-autorefresh
    VERSION 0.1.0
    DESCRIPTION "Kate plugin: the Git panel refreshes itself when files in the working tree change"
    HOMEPAGE_URL "https://github.com/michalcampr/kate-git-autorefresh"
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
find_package(KF6 6.0 REQUIRED COMPONENTS TextEditor CoreAddons XmlGui)

add_library(worktreewatcher STATIC src/worktreewatcher.cpp)
target_include_directories(worktreewatcher PUBLIC src)
target_link_libraries(worktreewatcher PUBLIC Qt6::Core)

kcoreaddons_add_plugin(gitautorefresh SOURCES src/gitautorefreshplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
target_link_libraries(gitautorefresh PRIVATE worktreewatcher KF6::TextEditor KF6::CoreAddons KF6::XmlGui)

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
set(CPACK_DEBIAN_PACKAGE_DEPENDS "kate, git")
include(CPack)

enable_testing()
add_executable(worktreewatchertest tests/worktreewatchertest.cpp)
target_link_libraries(worktreewatchertest PRIVATE worktreewatcher Qt6::Test)
add_test(NAME worktreewatchertest COMMAND worktreewatchertest)
