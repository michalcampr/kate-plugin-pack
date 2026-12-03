add_library(middledrag STATIC src/middledrag.cpp)
target_include_directories(middledrag PUBLIC src)
target_link_libraries(middledrag PUBLIC KF6::TextEditor Qt6::Widgets)

kcoreaddons_add_plugin(middledragcarets SOURCES src/middledragplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
target_link_libraries(middledragcarets PRIVATE middledrag KF6::TextEditor KF6::CoreAddons)

add_executable(middledragtest tests/middledragtest.cpp)
target_link_libraries(middledragtest PRIVATE middledrag Qt6::Test)
add_test(NAME middledragtest COMMAND middledragtest)
set_tests_properties(middledragtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
