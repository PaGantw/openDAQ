# openDAQ Studio - source package for Visual Studio.
#
# Builds openDAQ Studio from its source code (folder "app") against the prebuilt openDAQ SDK in "sdk".
# Only the application is compiled, so a build takes a few minutes instead of building the whole SDK.
#
#   1. Install Visual Studio 2022 or 2026 (workload "Desktop development with C++") and Qt 6 for MSVC.
#   2. Double-click generate_vs_solution.bat, or open this folder in Visual Studio (File > Open > Folder).
#   3. Press Start (F5).
cmake_minimum_required(VERSION 3.24)

# Two configurations:
#   Debug   - not optimized, for stepping through the code with breakpoints (the default in Visual Studio)
#   Release - optimized
# The SDK and Qt are used in their Release builds in both: Debug here only turns off optimization and keeps the
# release C++ runtime (/MD), so no debug build of Qt is needed.
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "Build configurations" FORCE)

project(openDAQStudio VERSION 1.0.0 LANGUAGES C CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The prebuilt openDAQ SDK in this package is for 64-bit Windows and the Microsoft C++ compiler (x64).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
# The same Windows settings the openDAQ SDK was built with (NOMINMAX: std::min/std::max in the SDK headers;
# _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR: std::mutex layout shared with the SDK DLLs).
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _WIN32_WINNT=0x0601
    _DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR _ENABLE_EXTENDED_ALIGNED_STORAGE _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING)
add_compile_options(/bigobj /MP)
# The SDK and Qt Release libraries are used for Debug as well.
set(CMAKE_MAP_IMPORTED_CONFIG_DEBUG Release RelWithDebInfo "")
set(CMAKE_CXX_FLAGS_DEBUG "/Zi /Ob0 /Od" CACHE STRING "" FORCE)
set(CMAKE_C_FLAGS_DEBUG "/Zi /Ob0 /Od" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS_RELEASE "/O2 /Ob2 /DNDEBUG /Zi" CACHE STRING "" FORCE)
set(CMAKE_C_FLAGS_RELEASE "/O2 /Ob2 /DNDEBUG /Zi" CACHE STRING "" FORCE)
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "/DEBUG /INCREMENTAL:NO /OPT:REF /OPT:ICF" CACHE STRING "" FORCE)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ---- Qt 6 ------------------------------------------------------------------------------------------------------------
# Give the Qt folder with -DQT_DIR=C:/Qt/6.8.3/msvc2022_64, or set the environment variable QT_DIR.
set(QT_DIR "$ENV{QT_DIR}" CACHE PATH "Qt 6 for MSVC, the folder that contains bin, lib and include")
if(NOT QT_DIR)
    file(GLOB _qt_candidates LIST_DIRECTORIES true "C:/Qt/6.*/msvc20*_64")
    if(_qt_candidates)
        list(SORT _qt_candidates COMPARE NATURAL ORDER DESCENDING)
        list(GET _qt_candidates 0 _qt_found)
        set(QT_DIR "${_qt_found}" CACHE PATH "Qt 6 for MSVC" FORCE)
    endif()
endif()
if(QT_DIR)
    list(PREPEND CMAKE_PREFIX_PATH "${QT_DIR}")
    message(STATUS "Qt: ${QT_DIR}")
endif()

# ---- prebuilt openDAQ SDK ---------------------------------------------------------------------------------------------
set(OPENDAQ_SDK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/sdk/opendaq)
list(PREPEND CMAKE_PREFIX_PATH ${OPENDAQ_SDK_DIR})
find_package(openDAQ REQUIRED PATHS ${OPENDAQ_SDK_DIR}/lib/cmake/opendaq NO_DEFAULT_PATH)
message(STATUS "openDAQ SDK: ${OPENDAQ_SDK_DIR}")

# ---- prebuilt HDF5 (static, for the .h5 recording format) ---------------------------------------------------------------
add_library(daq_studio_hdf5_prebuilt STATIC IMPORTED GLOBAL)
set_target_properties(daq_studio_hdf5_prebuilt PROPERTIES
    IMPORTED_CONFIGURATIONS "RELEASE;DEBUG"
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/sdk/hdf5/lib/libhdf5.lib
    IMPORTED_LOCATION_RELEASE ${CMAKE_CURRENT_SOURCE_DIR}/sdk/hdf5/lib/libhdf5.lib
    IMPORTED_LOCATION_DEBUG ${CMAKE_CURRENT_SOURCE_DIR}/sdk/hdf5/lib/libhdf5.lib
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/sdk/hdf5/include
    INTERFACE_LINK_LIBRARIES shlwapi)
set(DAQ_STUDIO_HDF5_TARGET daq_studio_hdf5_prebuilt)

# The help panel shows a few files of the openDAQ SDK sources; they are in sdk/opendaq_sources.
set(DAQ_STUDIO_SDK_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/sdk/opendaq_sources)

enable_testing()
add_subdirectory(app)

# ---- copy the openDAQ DLLs and modules next to opendaq_studio.exe -------------------------------------------------------
file(GLOB OPENDAQ_RUNTIME_DLLS ${OPENDAQ_SDK_DIR}/bin/*.dll ${OPENDAQ_SDK_DIR}/bin/modules/*.dll)
add_custom_target(copy_opendaq_runtime
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:daq_studio>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${OPENDAQ_RUNTIME_DLLS} $<TARGET_FILE_DIR:daq_studio>
    COMMENT "Copying the openDAQ DLLs and modules next to opendaq_studio.exe"
    VERBATIM)
add_dependencies(daq_studio copy_opendaq_runtime)

# Visual Studio: "Start" runs openDAQ Studio.
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT daq_studio)
set_target_properties(daq_studio PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:daq_studio>)

# Group the projects in Solution Explorer.
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_target_properties(daq_studio_core daq_studio_ui PROPERTIES FOLDER "libraries")
get_property(_app_targets DIRECTORY app PROPERTY BUILDSYSTEM_TARGETS)
foreach(_t IN LISTS _app_targets)
    if(_t MATCHES "^example_")
        set_target_properties(${_t} PROPERTIES FOLDER "examples")
    elseif(_t MATCHES "test|check|shot")
        set_target_properties(${_t} PROPERTIES FOLDER "tests")
    endif()
endforeach()
set_target_properties(copy_opendaq_runtime PROPERTIES FOLDER "build")
