cmake_minimum_required(VERSION 3.16)
project(TextExport VERSION 1.0.0 LANGUAGES C)

option(TEXTEXPORT_BUILD_EXAMPLES "Build the TextExport example program" ON)
option(TEXTEXPORT_BUILD_TESTS "Build the TextExport test programs" ON)

include(GNUInstallDirs)

add_library(textexport textexport.c)
target_include_directories(textexport PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(textexport PUBLIC c_std_99)

if(MSVC)
    target_compile_options(textexport PRIVATE /W4)
else()
    target_compile_options(textexport PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(textexport PUBLIC m)
endif()

install(TARGETS textexport
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES textexport.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(TEXTEXPORT_BUILD_EXAMPLES)
    add_executable(export_demo examples/export_demo.c)
    target_link_libraries(export_demo PRIVATE textexport)
endif()

if(TEXTEXPORT_BUILD_TESTS)
    enable_testing()
    set(TEXTEXPORT_TEST_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/test_output")

    add_executable(test_textexport tests/test_textexport.c textexport.c)
    target_include_directories(test_textexport PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_textexport PRIVATE TE_TEST_HOOKS)
    if(NOT MSVC)
        target_compile_options(test_textexport PRIVATE -Wall -Wextra -Wpedantic)
        target_link_libraries(test_textexport PRIVATE m)
    endif()
    add_test(NAME c_api
             COMMAND test_textexport "${TEXTEXPORT_TEST_OUTPUT}")

    find_package(Threads)
    set(TEXTEXPORT_HAVE_THREADS OFF)
    if(Threads_FOUND)
        add_executable(test_threads tests/test_threads.c textexport.c)
        target_include_directories(test_threads PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(test_threads PRIVATE Threads::Threads)
        if(MSVC)
            target_compile_options(test_threads PRIVATE /W4)
        else()
            target_compile_options(test_threads PRIVATE -Wall -Wextra -Wpedantic)
            target_link_libraries(test_threads PRIVATE m)
        endif()
        add_test(NAME threads
                 COMMAND test_threads "${TEXTEXPORT_TEST_OUTPUT}")
        set_tests_properties(threads PROPERTIES DEPENDS c_api)
        set(TEXTEXPORT_HAVE_THREADS ON)
    endif()

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND AND TEXTEXPORT_HAVE_THREADS)
        add_test(NAME python_outputs
                 COMMAND Python3::Interpreter
                         "${CMAKE_CURRENT_SOURCE_DIR}/tests/validate_outputs.py"
                         "${TEXTEXPORT_TEST_OUTPUT}")
        set_tests_properties(python_outputs PROPERTIES DEPENDS "c_api;threads")
    endif()
endif()
