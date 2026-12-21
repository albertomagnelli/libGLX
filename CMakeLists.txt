cmake_minimum_required(VERSION 3.16...3.28 FATAL_ERROR)

project(GLX VERSION 3.6.0 LANGUAGES C CXX HOMEPAGE_URL "https://www.glx.org/")

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

string(COMPARE EQUAL "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}" GLX_STANDALONE)

option(BUILD_SHARED_LIBS "Build shared libraries" OFF)
option(GLX_BUILD_EXAMPLES "Build the GLX example programs" ${GLX_STANDALONE})
option(GLX_BUILD_TESTS "Build the GLX test programs" ${GLX_STANDALONE})
option(GLX_BUILD_TOOLS "Build the GLX tools" ${GLX_STANDALONE})
option(GLX_BUILD_DOCS "Build the GLX documentation" ON)
option(GLX_BUILD_GLAD "Include the generated glad OpenGL 4.6 core loader" ON)
option(GLX_INSTALL "Generate installation target" ON)

enable_testing()

include(GNUInstallDirs)
include(CMakeDependentOption)

if (GLX_USE_OSMESA)
    message(FATAL_ERROR "GLX_USE_OSMESA has been removed; set the GLX_PLATFORM init hint")
endif()

if (DEFINED GLX_USE_WAYLAND AND UNIX AND NOT APPLE)
    message(FATAL_ERROR
        "GLX_USE_WAYLAND has been removed; delete the CMake cache and set GLX_BUILD_WAYLAND and GLX_BUILD_X11 instead")
endif()

cmake_dependent_option(GLX_BUILD_WIN32 "Build support for Win32" ON "WIN32" OFF)
cmake_dependent_option(GLX_BUILD_COCOA "Build support for Cocoa" ON "APPLE" OFF)
cmake_dependent_option(GLX_BUILD_X11 "Build support for X11" ON "UNIX;NOT APPLE" OFF)
cmake_dependent_option(GLX_BUILD_WAYLAND "Build support for Wayland" ON "UNIX;NOT APPLE" OFF)

cmake_dependent_option(GLX_USE_HYBRID_HPG "Force use of high-performance GPU on hybrid systems" OFF
                       "WIN32" OFF)
cmake_dependent_option(USE_MSVC_RUNTIME_LIBRARY_DLL "Use MSVC runtime library DLL" ON
                       "MSVC" OFF)

set(GLX_LIBRARY_TYPE "${GLX_LIBRARY_TYPE}" CACHE STRING
    "Library type override for GLX (SHARED, STATIC, OBJECT, or empty to follow BUILD_SHARED_LIBS)")

if (GLX_LIBRARY_TYPE)
    string(COMPARE EQUAL "${GLX_LIBRARY_TYPE}" "SHARED" GLX_BUILD_SHARED_LIBRARY)
else()
    set(GLX_BUILD_SHARED_LIBRARY ${BUILD_SHARED_LIBS})
endif()

list(APPEND CMAKE_MODULE_PATH "${GLX_SOURCE_DIR}/CMake/modules")

find_package(Threads REQUIRED)

#--------------------------------------------------------------------
# Report backend selection
#--------------------------------------------------------------------
if (GLX_BUILD_WIN32)
    message(STATUS "Including Win32 support")
endif()
if (GLX_BUILD_COCOA)
    message(STATUS "Including Cocoa support")
endif()
if (GLX_BUILD_WAYLAND)
    message(STATUS "Including Wayland support")
endif()
if (GLX_BUILD_X11)
    message(STATUS "Including X11 support")
endif()

#--------------------------------------------------------------------
# Apply Microsoft C runtime library option
# This is here because it also applies to tests and examples
#--------------------------------------------------------------------
if (MSVC AND NOT USE_MSVC_RUNTIME_LIBRARY_DLL)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

#--------------------------------------------------------------------
# Create generated files
#--------------------------------------------------------------------
include(CMakePackageConfigHelpers)

set(GLX_CONFIG_PATH "${CMAKE_INSTALL_LIBDIR}/cmake/glx")

configure_package_config_file(CMake/glxConfig.cmake.in
                              src/glxConfig.cmake
                              INSTALL_DESTINATION "${GLX_CONFIG_PATH}"
                              NO_CHECK_REQUIRED_COMPONENTS_MACRO)

write_basic_package_version_file(src/glxConfigVersion.cmake
                                 VERSION ${GLX_VERSION}
                                 COMPATIBILITY SameMajorVersion)

#--------------------------------------------------------------------
# Add subdirectories
#--------------------------------------------------------------------
add_subdirectory(src/backend)

if (GLX_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if (GLX_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if (GLX_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

if (GLX_BUILD_DOCS)
    add_subdirectory(docs)
endif()

#--------------------------------------------------------------------
# Install files other than the library
# The library is installed by src/CMakeLists.txt
#--------------------------------------------------------------------
if (GLX_INSTALL)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
            FILES_MATCHING PATTERN glx.h PATTERN glxnative.h
                           PATTERN gl.h PATTERN khrplatform.h
                           PATTERN *.hpp)

    install(FILES "${GLX_BINARY_DIR}/src/glxConfig.cmake"
                  "${GLX_BINARY_DIR}/src/glxConfigVersion.cmake"
            DESTINATION "${GLX_CONFIG_PATH}")

    install(EXPORT glxTargets FILE glxTargets.cmake
            EXPORT_LINK_INTERFACE_LIBRARIES
            DESTINATION "${GLX_CONFIG_PATH}")
    install(FILES "${GLX_BINARY_DIR}/src/glx.pc"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")

    # Only generate this target if no higher-level project already has
    if (NOT TARGET uninstall)
        configure_file(CMake/cmake_uninstall.cmake.in
                       cmake_uninstall.cmake IMMEDIATE @ONLY)

        add_custom_target(uninstall
                          "${CMAKE_COMMAND}" -P
                          "${GLX_BINARY_DIR}/cmake_uninstall.cmake")
        set_target_properties(uninstall PROPERTIES FOLDER "GLX")
    endif()
endif()

