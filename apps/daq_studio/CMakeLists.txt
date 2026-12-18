# openDAQ Studio - a Catman-like measurement application built on openDAQ + Qt 6.
set(DAQ_STUDIO_VERSION "1.0.0")

find_package(Qt6 6.4 QUIET COMPONENTS Widgets Network Test)
if (NOT Qt6_FOUND)
    # Run again without QUIET so CMake prints why Qt could not be loaded.
    find_package(Qt6 6.4 COMPONENTS Widgets Network Test)
endif()
if (NOT Qt6_FOUND)
    message(FATAL_ERROR
        "openDAQ Studio needs Qt 6 (Widgets, Network, Test), but CMake could not find it.\n"
        "  CMAKE_PREFIX_PATH (CMake variable): ${CMAKE_PREFIX_PATH}\n"
        "  CMAKE_PREFIX_PATH (environment):    $ENV{CMAKE_PREFIX_PATH}\n"
        "  Qt6_DIR:                            ${Qt6_DIR}\n"
        "Point CMake at the MSVC build of Qt (the folder that contains bin, lib, include), e.g.\n"
        "    cmake --preset \"x64/msvc-22/daq-studio\" \"-DCMAKE_PREFIX_PATH=D:/Qt/6.12.0/msvc2022_64\"\n"
        "If Qt6_DIR above is set to a wrong folder, delete the build folder and configure again.\n"
        "See docs/BUILD_zh-TW.md for step-by-step instructions.")
endif()
message(STATUS "openDAQ Studio ${DAQ_STUDIO_VERSION}: using Qt ${Qt6_VERSION} from ${Qt6_DIR}")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(DAQ_STUDIO_CORE_SOURCES
    src/core/daq_session.h
    src/core/daq_session.cpp
    src/core/diagnostics.h
    src/core/diagnostics.cpp
    src/core/sample_buffer.h
    src/core/sample_buffer.cpp
    src/core/channel.h
    src/core/channel_registry.h
    src/core/channel_registry.cpp
    src/core/acquisition_engine.h
    src/core/acquisition_engine.cpp
    src/core/record_writers.h
    src/core/record_writers.cpp
    src/core/recorder.h
    src/core/recorder.cpp
    src/core/file_reader.h
    src/core/file_reader.cpp
    src/core/alarm_monitor.h
    src/core/alarm_monitor.cpp
    src/core/test_sequence.h
    src/core/test_sequence.cpp
    src/core/report_writer.h
    src/core/report_writer.cpp
    src/core/user_store.h
    src/core/hdf5_io.h
    src/core/hdf5_io.cpp
    src/core/user_store.cpp
    src/core/dsp.h
    src/core/dsp.cpp
    src/core/math_engine.h
    src/core/math_engine.cpp
)

set(DAQ_STUDIO_UI_SOURCES
    src/learn/learn_library.h
    src/learn/learn_library.cpp
    src/ui/code_highlighter.h
    src/ui/code_highlighter.cpp
    src/ui/learn_controller.h
    src/ui/learn_controller.cpp
    src/ui/learn_panel.h
    src/ui/learn_panel.cpp
    src/ui/property_panel.h
    src/ui/property_panel.cpp
    src/ui/theme.h
    src/ui/theme.cpp
    src/ui/main_window.h
    src/ui/main_window.cpp
    src/ui/add_device_dialog.h
    src/ui/add_device_dialog.cpp
    src/ui/yt_plot_widget.h
    src/ui/yt_plot_widget.cpp
    src/ui/dashboard_panel.h
    src/ui/dashboard_panel.cpp
    src/ui/dashboard_page.h
    src/ui/dashboard_page.cpp
    src/ui/channel_select_dialog.h
    src/ui/channel_select_dialog.cpp
    src/ui/channel_table_widget.h
    src/ui/channel_table_widget.cpp
    src/ui/panels.h
    src/ui/panels.cpp
    src/ui/panel_factory.cpp
    src/ui/alarm_panel.h
    src/ui/alarm_panel.cpp
    src/ui/app_options.h
    src/ui/logo_strip.h
    src/ui/logo_strip.cpp
    src/ui/app_options.cpp
    src/ui/sequence_panel.h
    src/ui/sequence_panel.cpp
    src/ui/user_dialogs.h
    src/ui/user_dialogs.cpp
    src/ui/playback_page.h
    src/ui/playback_page.cpp
    src/ui/math_dialog.h
    src/ui/math_dialog.cpp
    src/ui/recording_panel.h
    src/ui/recording_panel.cpp
    src/ui/panels_extra.h
    src/ui/panels_extra.cpp
)

# Core logic (openDAQ wrapper, no widgets) - kept separate so later tests can link it.
add_library(daq_studio_core STATIC ${DAQ_STUDIO_CORE_SOURCES})
target_include_directories(daq_studio_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(daq_studio_core PUBLIC cxx_std_17)
target_link_libraries(daq_studio_core PUBLIC daq::opendaq Qt6::Core Qt6::Gui Qt6::Network)
# Optional HDF5 recording (MATLAB: h5read). A system/vcpkg HDF5 is used when found, otherwise HDF5 is built from source
# (static, no zlib/szip). Turn off with -DDAQ_STUDIO_ENABLE_HDF5=OFF; the app then just hides the HDF5 option.
option(DAQ_STUDIO_ENABLE_HDF5 "Build openDAQ Studio with HDF5 recording support" ON)
if(DAQ_STUDIO_ENABLE_HDF5)
    if(NOT DAQ_STUDIO_HDF5_TARGET)
        find_package(HDF5 COMPONENTS C QUIET)
    endif()
    if(DAQ_STUDIO_HDF5_TARGET)
        # Set by the parent project (the source package links a prebuilt HDF5).
        message(STATUS "openDAQ Studio: using HDF5 target ${DAQ_STUDIO_HDF5_TARGET}")
    elseif(HDF5_FOUND)
        set(DAQ_STUDIO_HDF5_TARGET HDF5::HDF5)
        if(NOT TARGET HDF5::HDF5)
            add_library(daq_studio_hdf5_system INTERFACE)
            target_include_directories(daq_studio_hdf5_system INTERFACE ${HDF5_INCLUDE_DIRS})
            target_link_libraries(daq_studio_hdf5_system INTERFACE ${HDF5_LIBRARIES})
            set(DAQ_STUDIO_HDF5_TARGET daq_studio_hdf5_system)
        endif()
        message(STATUS "openDAQ Studio: using HDF5 ${HDF5_VERSION}")
    else()
        include(FetchContent)
        set(HDF5_ENABLE_Z_LIB_SUPPORT OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_SZIP_SUPPORT OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_CPP_LIB OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_HL_LIB OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_FORTRAN OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_JAVA OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_PARALLEL OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_THREADSAFE OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_UTILS OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_STATIC_TOOLS OFF CACHE BOOL "" FORCE)
        set(HDF5_EXTERNALLY_CONFIGURED ON CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_MIRROR_VFD OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_ROS3_VFD OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_HDFS OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_MAP_API OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_SUBFILING_VFD OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_DIRECT_VFD OFF CACHE BOOL "" FORCE)
        set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
        set(HDF5_BUILD_UTILS OFF CACHE BOOL "" FORCE)
        set(HDF5_ENABLE_SANITIZERS OFF CACHE BOOL "" FORCE)
        set(HDF5_INSTALL_NO_DEVELOPMENT ON CACHE BOOL "" FORCE)
        # HDF5 is third-party C code: keep it out of Qt's auto tools and out of the SDK's -Werror setup.
        set(BUILD_SHARED_LIBS_SAVED ${BUILD_SHARED_LIBS})
        set(DAQ_STUDIO_SAVED_AUTOMOC ${CMAKE_AUTOMOC})
        set(DAQ_STUDIO_SAVED_AUTOUIC ${CMAKE_AUTOUIC})
        set(DAQ_STUDIO_SAVED_AUTORCC ${CMAKE_AUTORCC})
        set(DAQ_STUDIO_SAVED_C_FLAGS "${CMAKE_C_FLAGS}")
        set(DAQ_STUDIO_SAVED_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        set(CMAKE_AUTOMOC OFF)
        set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
        set(CMAKE_AUTOUIC OFF)
        set(CMAKE_AUTORCC OFF)
        string(REPLACE "-Werror" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
        string(REPLACE "-Werror" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        string(REPLACE "/WX" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
        string(REPLACE "/WX" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
        set(BUILD_SHARED_LIBS OFF)
        FetchContent_Declare(daq_studio_hdf5
            GIT_REPOSITORY https://github.com/HDFGroup/hdf5.git
            GIT_TAG hdf5_1.14.6
            GIT_SHALLOW TRUE)
        # The SDK bans add_definitions()/include_directories() ("MODERN" mode); HDF5's own CMake files use them.
        if(COMMAND opendaq_get_cmake_mode)
            opendaq_get_cmake_mode(DAQ_STUDIO_SAVED_CMAKE_MODE)
            opendaq_set_cmake_mode(ANCIENT)
        endif()
        FetchContent_MakeAvailable(daq_studio_hdf5)
        if(COMMAND opendaq_set_cmake_mode AND DAQ_STUDIO_SAVED_CMAKE_MODE)
            opendaq_set_cmake_mode(${DAQ_STUDIO_SAVED_CMAKE_MODE})
        endif()
        set(BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS_SAVED})
        set(CMAKE_AUTOMOC ${DAQ_STUDIO_SAVED_AUTOMOC})
        set(CMAKE_AUTOUIC ${DAQ_STUDIO_SAVED_AUTOUIC})
        set(CMAKE_AUTORCC ${DAQ_STUDIO_SAVED_AUTORCC})
        set(CMAKE_C_FLAGS "${DAQ_STUDIO_SAVED_C_FLAGS}")
        set(CMAKE_CXX_FLAGS "${DAQ_STUDIO_SAVED_CXX_FLAGS}")
        if(TARGET hdf5-static)
            set(DAQ_STUDIO_HDF5_TARGET hdf5-static)
            # The SDK builds with warnings as errors and defines WIN32_LEAN_AND_MEAN globally; third-party HDF5 must not fail on that.
            if(MSVC)
                target_compile_options(hdf5-static PRIVATE /WX- /wd4005 /w)
            else()
                target_compile_options(hdf5-static PRIVATE -Wno-error -w)
            endif()
            set_target_properties(hdf5-static PROPERTIES COMPILE_WARNING_AS_ERROR OFF)
        elseif(TARGET hdf5::hdf5-static)
            set(DAQ_STUDIO_HDF5_TARGET hdf5::hdf5-static)
        endif()
        # "Warnings as errors" also arrives through the directory's compile options, not only through the flags above.
        if(TARGET hdf5-static)
            target_compile_options(hdf5-static PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/WX-,-Wno-error>)
        endif()
        message(STATUS "openDAQ Studio: built HDF5 from source (target ${DAQ_STUDIO_HDF5_TARGET})")
    endif()
    if(DAQ_STUDIO_HDF5_TARGET)
        target_link_libraries(daq_studio_core PUBLIC ${DAQ_STUDIO_HDF5_TARGET})
        target_compile_definitions(daq_studio_core PRIVATE DAQ_STUDIO_HAS_HDF5)
    endif()
endif()
# openDAQ headers use identifiers such as "signals"; disable Qt's lowercase
# keyword macros and use Q_SIGNALS / Q_SLOTS / Q_EMIT instead.
target_compile_definitions(daq_studio_core PUBLIC QT_NO_KEYWORDS)

# Windows and panels - a library, so that the tests can use them as well.
add_library(daq_studio_ui STATIC ${DAQ_STUDIO_UI_SOURCES})
target_link_libraries(daq_studio_ui PUBLIC daq_studio_core Qt6::Widgets)

# Help content: the topics, the examples and the source files shown by "explain" are compiled into the program.
# The topic files name their source files ("source: <file>#<region> | <label>"); add a file by naming it there.
file(GLOB DAQ_STUDIO_TOPICS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/learn/topics/*.md)
file(GLOB DAQ_STUDIO_EXAMPLES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/learn/examples/cpp/*.cpp)
file(GLOB DAQ_STUDIO_PYTHON_EXAMPLES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/learn/examples/python/*.py)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${DAQ_STUDIO_TOPICS})
set(DAQ_STUDIO_SHOWN_SOURCES)
foreach(topic IN LISTS DAQ_STUDIO_TOPICS)
    file(STRINGS ${topic} source_lines REGEX "^source: ")
    foreach(line IN LISTS source_lines)
        string(REGEX REPLACE "^source: ([^#| ]+).*$" "\\1" source_file "${line}")
        list(APPEND DAQ_STUDIO_SHOWN_SOURCES ${source_file})
    endforeach()
endforeach()
list(REMOVE_DUPLICATES DAQ_STUDIO_SHOWN_SOURCES)

set(qrc "<RCC>\n<qresource prefix=\"/learn\">\n")
foreach(file IN LISTS DAQ_STUDIO_TOPICS DAQ_STUDIO_EXAMPLES DAQ_STUDIO_PYTHON_EXAMPLES)
    file(RELATIVE_PATH alias ${CMAKE_CURRENT_SOURCE_DIR}/learn ${file})
    string(APPEND qrc "<file alias=\"${alias}\">${file}</file>\n")
endforeach()
foreach(name IN ITEMS CMakeLists.txt utf8_console.cpp README.md)
    string(APPEND qrc "<file alias=\"template/${name}\">${CMAKE_CURRENT_SOURCE_DIR}/learn/template/${name}</file>\n")
endforeach()
foreach(source_file IN LISTS DAQ_STUDIO_SHOWN_SOURCES)
    set(absolute ${CMAKE_CURRENT_SOURCE_DIR}/${source_file})          # openDAQ Studio
    if (NOT EXISTS ${absolute})
        if (NOT DAQ_STUDIO_SDK_SOURCE_DIR)
            set(DAQ_STUDIO_SDK_SOURCE_DIR ${PROJECT_SOURCE_DIR})
        endif()
        set(absolute ${DAQ_STUDIO_SDK_SOURCE_DIR}/${source_file})    # openDAQ SDK
    endif()
    if (NOT EXISTS ${absolute})
        message(FATAL_ERROR "Help topic refers to a source file that does not exist: ${source_file}")
    endif()
    string(APPEND qrc "<file alias=\"source/${source_file}\">${absolute}</file>\n")
endforeach()
string(APPEND qrc "</qresource>\n<qresource prefix=\"/logos\">\n")
foreach(name IN ITEMS hbk tolsolution opendaq)
    string(APPEND qrc "<file alias=\"${name}.png\">${CMAKE_CURRENT_SOURCE_DIR}/resources/logos/${name}.png</file>\n")
endforeach()
string(APPEND qrc "</qresource>\n</RCC>\n")
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/learn.qrc CONTENT "${qrc}" @ONLY)

# Part of each program, not of daq_studio_ui: the linker drops resources in a static library.
set(DAQ_STUDIO_LEARN_QRC ${CMAKE_CURRENT_BINARY_DIR}/learn.qrc)

add_executable(daq_studio WIN32 src/main.cpp ${DAQ_STUDIO_LEARN_QRC})
set_target_properties(daq_studio PROPERTIES OUTPUT_NAME "opendaq_studio")
target_link_libraries(daq_studio PRIVATE daq_studio_ui)

# English user interface: translations/daq_studio_en.ts is compiled to translations/daq_studio_en.qm next to the program
# (the source language of the program is Traditional Chinese). Update the .ts after changing texts with:
#   lupdate -no-obsolete -source-language zh_TW -target-language en src -ts translations/daq_studio_en.ts
find_package(Qt6 QUIET COMPONENTS LinguistTools)
if(TARGET Qt6::lrelease)
    add_custom_command(TARGET daq_studio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:daq_studio>/translations
        COMMAND Qt6::lrelease ${CMAKE_CURRENT_SOURCE_DIR}/translations/daq_studio_en.ts -qm $<TARGET_FILE_DIR:daq_studio>/translations/daq_studio_en.qm
        COMMENT "Compiling the English translation")
else()
    message(STATUS "openDAQ Studio: Qt LinguistTools not found, the English translation will not be built")
endif()

# The manuals (Help menu) are opened from the folder "manual" next to the program
file(GLOB_RECURSE DAQ_STUDIO_MANUALS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/docs/manual/dist/openDAQ_Studio_Manual_*)
if(DAQ_STUDIO_MANUALS)
    add_custom_command(TARGET daq_studio POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:daq_studio>/manual
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DAQ_STUDIO_MANUALS} $<TARGET_FILE_DIR:daq_studio>/manual
        COMMENT "Copying the manuals")
endif()

# The examples shown in the help panel are real programs; the panel starts them from the program folder.
set(DAQ_STUDIO_EXAMPLE_TARGETS)
foreach(file IN LISTS DAQ_STUDIO_EXAMPLES)
    get_filename_component(name ${file} NAME_WE)
    add_executable(example_${name} ${file} learn/template/utf8_console.cpp)
    target_compile_features(example_${name} PRIVATE cxx_std_17)
    target_link_libraries(example_${name} PRIVATE daq::opendaq)
    set_target_properties(example_${name} PROPERTIES AUTOMOC OFF AUTORCC OFF)
    if (MSVC)
        target_compile_options(example_${name} PRIVATE /utf-8)
    endif()
    list(APPEND DAQ_STUDIO_EXAMPLE_TARGETS example_${name})
endforeach()
add_dependencies(daq_studio ${DAQ_STUDIO_EXAMPLE_TARGETS})
target_compile_definitions(daq_studio PRIVATE DAQ_STUDIO_VERSION="${DAQ_STUDIO_VERSION}")

if (MSVC)
    # Source files contain Traditional Chinese UI strings stored as UTF-8.
    target_compile_options(daq_studio_core PUBLIC /utf-8)
endif()

# Make sure the device / function-block modules are built together with the app,
# so they are next to the executable at run time.
foreach(module_target IN ITEMS ref_device_module ref_fb_module native_stream_cl_module ws_stream_cl_module)
    if (TARGET daq::${module_target})
        add_dependencies(daq_studio daq::${module_target})
    elseif (TARGET ${module_target})
        add_dependencies(daq_studio ${module_target})
    endif()
endforeach()

# Windows: copy the Qt runtime DLLs next to opendaq_studio.exe after each build,
# so the app can be started by double-clicking it.
if (WIN32)
    set(_qt_bin_dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
    if (WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET daq_studio POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations --no-compiler-runtime
                    "$<TARGET_FILE:daq_studio>"
            COMMENT "Copying Qt runtime next to opendaq_studio.exe (windeployqt)"
            VERBATIM)
    else()
        message(WARNING "windeployqt not found - add ${_qt_bin_dir} to PATH before running opendaq_studio.exe")
    endif()
endif()

enable_testing()
add_executable(daq_studio_recording_test tests/recording_test.cpp)
target_link_libraries(daq_studio_recording_test PRIVATE daq_studio_core)
add_test(NAME daq_studio_recording_test COMMAND daq_studio_recording_test)
# Takes the screenshots for the user manual (not built by default): cmake --build ... --target daq_studio_manual_shots
add_executable(daq_studio_manual_shots EXCLUDE_FROM_ALL tools/manual_shots.cpp ${DAQ_STUDIO_LEARN_QRC})
target_link_libraries(daq_studio_manual_shots PRIVATE daq_studio_ui Qt6::Test)

add_executable(daq_studio_panels_shot tests/panels_shot.cpp)
target_link_libraries(daq_studio_panels_shot PRIVATE daq_studio_ui)
add_executable(daq_studio_playback_test tests/playback_test.cpp)
target_link_libraries(daq_studio_playback_test PRIVATE daq_studio_ui)
add_test(NAME daq_studio_playback_test COMMAND daq_studio_playback_test)
add_executable(daq_studio_dsp_test tests/dsp_test.cpp)
target_link_libraries(daq_studio_dsp_test PRIVATE daq_studio_core)
add_test(NAME daq_studio_dsp_test COMMAND daq_studio_dsp_test)
add_executable(daq_studio_sequence_test tests/sequence_test.cpp)
target_link_libraries(daq_studio_sequence_test PRIVATE daq_studio_core)
add_test(NAME daq_studio_sequence_test COMMAND daq_studio_sequence_test)
# the build presets only build the "daq_studio" target: build the tests with it so ctest can run them
add_dependencies(daq_studio daq_studio_recording_test daq_studio_dsp_test daq_studio_playback_test daq_studio_sequence_test)

# Smoke test: start an openDAQ instance, add a simulated device, list its channels.
add_test(NAME daq_studio_self_test COMMAND daq_studio --self-test)
set_tests_properties(daq_studio_self_test PROPERTIES TIMEOUT 120)

# Unit and window tests (Qt Test). They use simulated devices and their own settings file.
add_executable(daq_studio_tests tests/daq_studio_tests.cpp ${DAQ_STUDIO_LEARN_QRC})
target_link_libraries(daq_studio_tests PRIVATE daq_studio_ui Qt6::Test)
add_dependencies(daq_studio_tests daq_studio)
if (WIN32)
    # windeployqt copies what opendaq_studio.exe needs; the tests need Qt6Test.dll as well
    add_custom_command(TARGET daq_studio_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Qt6::Test> $<TARGET_FILE_DIR:daq_studio_tests>
        VERBATIM)
endif()
add_test(NAME daq_studio_tests COMMAND daq_studio_tests)
set_tests_properties(daq_studio_tests PROPERTIES TIMEOUT 300)

# Operates all features through the window. Simulated device by default, see the file for using a real one.
add_executable(daq_studio_feature_check tests/feature_check.cpp ${DAQ_STUDIO_LEARN_QRC})
target_link_libraries(daq_studio_feature_check PRIVATE daq_studio_ui Qt6::Test)
add_dependencies(daq_studio_feature_check daq_studio daq_studio_tests)
add_test(NAME daq_studio_feature_check COMMAND daq_studio_feature_check)
set_tests_properties(daq_studio_feature_check PROPERTIES TIMEOUT 600)
if (NOT WIN32)
    # windeployqt does not copy the offscreen plugin, so Windows uses the normal one.
    set_tests_properties(daq_studio_self_test daq_studio_tests daq_studio_feature_check daq_studio_recording_test daq_studio_dsp_test daq_studio_playback_test daq_studio_sequence_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# Every example must run with its default values.
foreach(target IN LISTS DAQ_STUDIO_EXAMPLE_TARGETS)
    add_test(NAME daq_studio_${target} COMMAND ${target} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(daq_studio_${target} PROPERTIES
        ENVIRONMENT "OPENDAQ_MODULES_PATH=$<TARGET_FILE_DIR:daq_studio>"
        TIMEOUT 60)
endforeach()
