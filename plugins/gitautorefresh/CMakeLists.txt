add_library(worktreewatcher STATIC src/worktreewatcher.cpp)
target_include_directories(worktreewatcher PUBLIC src)
target_link_libraries(worktreewatcher PUBLIC Qt6::Core)

if(BUILD_PLUGINS)
    kcoreaddons_add_plugin(gitautorefresh SOURCES src/gitautorefreshplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
    target_link_libraries(gitautorefresh PRIVATE worktreewatcher KF6::TextEditor KF6::CoreAddons KF6::XmlGui)
endif()

add_executable(worktreewatchertest tests/worktreewatchertest.cpp)
target_link_libraries(worktreewatchertest PRIVATE worktreewatcher Qt6::Test)
add_test(NAME worktreewatchertest COMMAND worktreewatchertest)
