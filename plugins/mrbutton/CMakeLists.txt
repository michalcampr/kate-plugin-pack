add_library(mrbuttoncore STATIC src/remote.cpp src/mrpick.cpp src/mrresolver.cpp)
target_include_directories(mrbuttoncore PUBLIC src)
target_link_libraries(mrbuttoncore PUBLIC Qt6::Core)

foreach(test remotetest mrpicktest mrresolvertest)
    add_executable(${test} tests/${test}.cpp)
    target_link_libraries(${test} PRIVATE mrbuttoncore Qt6::Test)
    add_test(NAME ${test} COMMAND ${test})
endforeach()

add_library(mrbuttonui STATIC src/mrbutton.cpp)
target_link_libraries(mrbuttonui PUBLIC mrbuttoncore Qt6::Widgets)

add_executable(mrbuttontest tests/mrbuttontest.cpp)
target_link_libraries(mrbuttontest PRIVATE mrbuttonui Qt6::Test)
add_test(NAME mrbuttontest COMMAND mrbuttontest)
set_tests_properties(mrbuttontest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

if(BUILD_PLUGINS)
    kcoreaddons_add_plugin(mrbutton SOURCES src/mrbuttonplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
    target_link_libraries(mrbutton PRIVATE mrbuttonui KF6::TextEditor KF6::CoreAddons KF6::WidgetsAddons Qt6::Concurrent)
endif()
