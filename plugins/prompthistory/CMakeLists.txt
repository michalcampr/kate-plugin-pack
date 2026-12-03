add_library(prompthistorycore STATIC src/core/sessionparser.cpp src/core/transcriptstore.cpp)
target_include_directories(prompthistorycore PUBLIC src/core)
target_link_libraries(prompthistorycore PUBLIC Qt6::Core)

add_library(prompthistoryui STATIC src/ui/historytree.cpp)
target_include_directories(prompthistoryui PUBLIC src/ui)
target_link_libraries(prompthistoryui PUBLIC prompthistorycore Qt6::Widgets)

add_executable(prompthistory-dump tools/prompthistory-dump.cpp)
target_link_libraries(prompthistory-dump PRIVATE prompthistorycore)

if(BUILD_PLUGINS)
    kcoreaddons_add_plugin(prompthistoryplugin SOURCES src/plugin/prompthistoryplugin.cpp INSTALL_NAMESPACE "kf6/ktexteditor")
    target_link_libraries(prompthistoryplugin PRIVATE prompthistoryui KF6::TextEditor KF6::CoreAddons Qt6::Concurrent)
endif()

foreach(test sessionparsertest transcriptstoretest historytreetest)
    add_executable(${test} tests/${test}.cpp)
    target_link_libraries(${test} PRIVATE prompthistoryui Qt6::Test)
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
