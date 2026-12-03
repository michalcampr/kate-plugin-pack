cmake_minimum_required(VERSION 3.22)
project(kate-plugin-pack
    VERSION 0.2.0
    DESCRIPTION "Kate plugins: Git panel auto refresh, middle-drag carets, Claude Code prompt history, merge request button"
    HOMEPAGE_URL "https://github.com/michalcampr/kate-plugin-pack"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BUILD_PLUGINS "Build the Kate plugins (needs KF6); OFF builds only the parts without Kate" ON)
if(BUILD_PLUGINS)
    # Before find_package(Qt6): Qt pulls in GNUInstallDirs and KDE paths would inherit from it.
    # KDECMakeSettings must stay: without it kcoreaddons_add_plugin fails on a missing output dir.
    find_package(ECM 6.0 REQUIRED NO_MODULE)
    list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
    include(KDEInstallDirs6)
    include(KDECMakeSettings)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Widgets Concurrent Test)
if(BUILD_PLUGINS)
    find_package(KF6 6.0 REQUIRED COMPONENTS TextEditor CoreAddons XmlGui WidgetsAddons)
endif()

enable_testing()
add_subdirectory(plugins/gitautorefresh)
if(BUILD_PLUGINS)
    add_subdirectory(plugins/middledragcarets)
endif()
add_subdirectory(plugins/prompthistory)
add_subdirectory(plugins/mrbutton)

# The package must be built with CMAKE_INSTALL_PREFIX=/usr: only then does KDEInstallDirs put
# the plugins into Qt's own plugin dir, where Kate finds them without QT_PLUGIN_PATH.
if(BUILD_PLUGINS)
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
    # The pack replaces the plugins' former separate packages, which installed the same files.
    set(former "kate-git-autorefresh, kate-middle-drag-carets, kate-prompt-history")
    set(CPACK_DEBIAN_PACKAGE_CONFLICTS ${former})
    set(CPACK_DEBIAN_PACKAGE_REPLACES ${former})
    set(CPACK_DEBIAN_PACKAGE_PROVIDES ${former})
    include(CPack)
endif()
