# DAQ Studio - a Catman-like measurement application built on openDAQ + Qt 6.
set(DAQ_STUDIO_VERSION "0.1.0")

find_package(Qt6 6.4 QUIET COMPONENTS Widgets Network)
if (NOT Qt6_FOUND)
    # Run again without QUIET so CMake prints why Qt could not be loaded.
    find_package(Qt6 6.4 COMPONENTS Widgets Network)
endif()
if (NOT Qt6_FOUND)
    message(FATAL_ERROR
        "DAQ Studio needs Qt 6 (Widgets), but CMake could not find it.\n"
        "  CMAKE_PREFIX_PATH (CMake variable): ${CMAKE_PREFIX_PATH}\n"
        "  CMAKE_PREFIX_PATH (environment):    $ENV{CMAKE_PREFIX_PATH}\n"
        "  Qt6_DIR:                            ${Qt6_DIR}\n"
        "Point CMake at the MSVC build of Qt (the folder that contains bin, lib, include), e.g.\n"
        "    cmake --preset \"x64/msvc-22/daq-studio\" \"-DCMAKE_PREFIX_PATH=D:/Qt/6.12.0/msvc2022_64\"\n"
        "If Qt6_DIR above is set to a wrong folder, delete the build folder and configure again.\n"
        "See docs/BUILD_zh-TW.md for step-by-step instructions.")
endif()
message(STATUS "DAQ Studio ${DAQ_STUDIO_VERSION}: using Qt ${Qt6_VERSION} from ${Qt6_DIR}")

set(CMAKE_AUTOMOC ON)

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
    src/core/dsp.h
    src/core/dsp.cpp
    src/core/math_engine.h
    src/core/math_engine.cpp
)

set(DAQ_STUDIO_UI_SOURCES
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
    src/ui/panels_extra.h
    src/ui/panels_extra.cpp
)

# Core logic (openDAQ wrapper, no widgets) - kept separate so later tests can link it.
add_library(daq_studio_core STATIC ${DAQ_STUDIO_CORE_SOURCES})
target_include_directories(daq_studio_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(daq_studio_core PUBLIC cxx_std_17)
target_link_libraries(daq_studio_core PUBLIC daq::opendaq Qt6::Core Qt6::Gui Qt6::Network)
# openDAQ headers use identifiers such as "signals"; disable Qt's lowercase
# keyword macros and use Q_SIGNALS / Q_SLOTS / Q_EMIT instead.
target_compile_definitions(daq_studio_core PUBLIC QT_NO_KEYWORDS)

add_executable(daq_studio WIN32
    src/main.cpp
    ${DAQ_STUDIO_UI_SOURCES}
)
target_link_libraries(daq_studio PRIVATE daq_studio_core Qt6::Widgets)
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

# Windows: copy the Qt runtime DLLs next to daq_studio.exe after each build,
# so the app can be started by double-clicking it.
if (WIN32)
    set(_qt_bin_dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")
    if (WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET daq_studio POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations --no-compiler-runtime
                    "$<TARGET_FILE:daq_studio>"
            COMMENT "Copying Qt runtime next to daq_studio.exe (windeployqt)"
            VERBATIM)
    else()
        message(WARNING "windeployqt not found - add ${_qt_bin_dir} to PATH before running daq_studio.exe")
    endif()
endif()

# Smoke test: start an openDAQ instance, add a simulated device, list its channels.
enable_testing()
add_executable(daq_studio_recording_test tests/recording_test.cpp)
target_link_libraries(daq_studio_recording_test PRIVATE daq_studio_core)
add_test(NAME daq_studio_recording_test COMMAND daq_studio_recording_test)
set(DAQ_STUDIO_PANEL_SOURCES ${DAQ_STUDIO_UI_SOURCES})
list(FILTER DAQ_STUDIO_PANEL_SOURCES EXCLUDE REGEX "main_window|add_device_dialog")
add_executable(daq_studio_panels_shot tests/panels_shot.cpp ${DAQ_STUDIO_PANEL_SOURCES})
target_link_libraries(daq_studio_panels_shot PRIVATE daq_studio_core Qt6::Widgets)
add_executable(daq_studio_dsp_test tests/dsp_test.cpp)
target_link_libraries(daq_studio_dsp_test PRIVATE daq_studio_core)
add_test(NAME daq_studio_dsp_test COMMAND daq_studio_dsp_test)
# the build presets only build the "daq_studio" target: build the tests with it so ctest can run them
add_dependencies(daq_studio daq_studio_recording_test daq_studio_dsp_test)
add_test(NAME daq_studio_self_test COMMAND daq_studio --self-test)
set_tests_properties(daq_studio_self_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    TIMEOUT 120)
