
add_library(glx ${GLX_LIBRARY_TYPE}
                 "${GLX_SOURCE_DIR}/include/GLX/backend/glx.h"
                 "${GLX_SOURCE_DIR}/include/GLX/backend/glxnative.h"
        internal.h platform.h mappings.h
        context.c init.c input.c monitor.c platform.c vulkan.c window.c
        egl_context.c osmesa_context.c null_platform.h null_joystick.h
        null_init.c null_monitor.c null_window.c null_joystick.c)

# SDL-kompatible Gamepad-Datenbank: C++-Parser mit eingebettetem DB-Text,
# über eine C-Brücke aus input.c und den Plattformen nutzbar.
file(READ "${GLX_SOURCE_DIR}/data/gamecontrollerdb.txt" GLX_GAMEPAD_DB_CONTENT)
configure_file("${GLX_SOURCE_DIR}/cmake/GamepadDatabaseData.hpp.in"
               "${GLX_BINARY_DIR}/src/generated/GLX/GamepadDatabaseData.hpp" @ONLY)
target_sources(glx PRIVATE gamepad_database.cpp gamepad_db.h
                           ../Glx.cpp ../Logger.cpp
                           ../Color.cpp ../Framebuffer.cpp ../Geometry.cpp
                           ../GpuTimer.cpp ../Image.cpp ../Noise.cpp
                           ../Shader.cpp ../Texture.cpp
                           ../Audio.cpp ../AudioCodecs.cpp
                           ../Font.cpp ../FontBinary.cpp ../DefaultFont.cpp
                           ../DefaultSdfFont.cpp ../Canvas2D.cpp ../Canvas2DRenderer.cpp
                           ../MeshFont.cpp ../Material.cpp ../MeshVertex.cpp ../Model.cpp
                           ../detail/ModelObj.cpp ../detail/TinyObjLoaderImpl.cpp
                           ../../third_party/model/cgltf_impl.c
                           ../../third_party/model/ufbx.c
                           audio/miniaudio.c audio/qoa_impl.c
                           audio/jar_xm_impl.c audio/stb_vorbis.c)
target_include_directories(glx PRIVATE "${GLX_BINARY_DIR}/src/generated"
                                      "${GLX_SOURCE_DIR}/src/backend/stb"
                                      "${GLX_SOURCE_DIR}/src/backend/audio"
                                      "${GLX_SOURCE_DIR}/third_party/freetype/include"
                                      "${GLX_SOURCE_DIR}/third_party/model")

# Vendored FreeType: only the modules needed for TrueType/CFF outlines.
set(GLX_FREETYPE_SOURCES
    ../../third_party/freetype/src/autofit/autofit.c
    ../../third_party/freetype/src/base/ftbase.c
    ../../third_party/freetype/src/base/ftbbox.c
    ../../third_party/freetype/src/base/ftbdf.c
    ../../third_party/freetype/src/base/ftbitmap.c
    ../../third_party/freetype/src/base/ftcid.c
    ../../third_party/freetype/src/base/ftfstype.c
    ../../third_party/freetype/src/base/ftgasp.c
    ../../third_party/freetype/src/base/ftglyph.c
    ../../third_party/freetype/src/base/ftgxval.c
    ../../third_party/freetype/src/base/ftinit.c
    ../../third_party/freetype/src/base/ftmm.c
    ../../third_party/freetype/src/base/ftotval.c
    ../../third_party/freetype/src/base/ftpatent.c
    ../../third_party/freetype/src/base/ftpfr.c
    ../../third_party/freetype/src/base/ftstroke.c
    ../../third_party/freetype/src/base/ftsynth.c
    ../../third_party/freetype/src/base/fttype1.c
    ../../third_party/freetype/src/base/ftwinfnt.c
    ../../third_party/freetype/src/cff/cff.c
    ../../third_party/freetype/src/psaux/psaux.c
    ../../third_party/freetype/src/pshinter/pshinter.c
    ../../third_party/freetype/src/psnames/psnames.c
    ../../third_party/freetype/src/raster/raster.c
    ../../third_party/freetype/src/sfnt/sfnt.c
    ../../third_party/freetype/src/smooth/smooth.c
    ../../third_party/freetype/src/truetype/truetype.c)
if (WIN32)
    list(APPEND GLX_FREETYPE_SOURCES
         ../../third_party/freetype/builds/windows/ftsystem.c
         ../../third_party/freetype/builds/windows/ftdebug.c)
elseif (UNIX)
    list(APPEND GLX_FREETYPE_SOURCES
         ../../third_party/freetype/builds/unix/ftsystem.c
         ../../third_party/freetype/src/base/ftdebug.c)
else()
    list(APPEND GLX_FREETYPE_SOURCES
         ../../third_party/freetype/src/base/ftsystem.c
         ../../third_party/freetype/src/base/ftdebug.c)
endif()
target_sources(glx PRIVATE ${GLX_FREETYPE_SOURCES}
                           GposKerning.c FreeTypeFace.cpp ../MeshFont.cpp)
target_compile_definitions(glx PRIVATE FT2_BUILD_LIBRARY)
if (UNIX)
    target_compile_definitions(glx PRIVATE HAVE_UNISTD_H=1 HAVE_FCNTL_H=1)
endif()

# Third-Party-C-Implementierungen nicht mit den Projekt-Warnungen überziehen.
set_source_files_properties(audio/miniaudio.c audio/qoa_impl.c
                            audio/jar_xm_impl.c audio/stb_vorbis.c
                            ${GLX_FREETYPE_SOURCES} GposKerning.c
                            ../../third_party/model/cgltf_impl.c
                            ../../third_party/model/ufbx.c
                            ../detail/TinyObjLoaderImpl.cpp
                            PROPERTIES COMPILE_OPTIONS "-w")
set_target_properties(glx PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

# Der Target wird für Shared Builds mit -fvisibility=hidden kompiliert. Die
# C++-API muss jedoch aus der .so nutzbar sein.
if (UNIX AND GLX_BUILD_SHARED_LIBRARY)
    set_source_files_properties(../Glx.cpp ../Logger.cpp ../Color.cpp
                                ../Framebuffer.cpp ../Geometry.cpp ../GpuTimer.cpp
                                ../Image.cpp ../Noise.cpp ../Shader.cpp ../Texture.cpp
                                ../Audio.cpp ../AudioCodecs.cpp
                                ../Font.cpp ../FontBinary.cpp ../DefaultFont.cpp
                                ../DefaultSdfFont.cpp ../Canvas2D.cpp ../Canvas2DRenderer.cpp
                                ../MeshFont.cpp ../Material.cpp
                                ../MeshVertex.cpp ../Model.cpp
                                PROPERTIES COMPILE_OPTIONS "-fvisibility=default")
endif()

# glad 4.6 Core: generierter Loader liegt unter include/glad und wird direkt
# in die Bibliothek compiliert. Ohne GLX_BUILD_GLAD bleibt der Loader weg.
if (GLX_BUILD_GLAD)
    target_sources(glx PRIVATE glad.c)
    # Die glad-Funktionszeiger müssen auch aus der Shared Library sichtbar sein.
    if (UNIX AND GLX_BUILD_SHARED_LIBRARY)
        set_source_files_properties(glad.c PROPERTIES COMPILE_OPTIONS "-fvisibility=default")
    endif()
    target_compile_definitions(glx PUBLIC GLX_HAS_GLAD=1)
endif()

# The time, thread and module code is shared between all backends on a given OS,
# including the null backend, which still needs those bits to be functional
if (APPLE)
    target_sources(glx PRIVATE macos_time.h macos_time.c posix_thread.h
            posix_module.c posix_thread.c)
elseif (WIN32)
    target_sources(glx PRIVATE win32_time.h win32_thread.h win32_module.c
            win32_time.c win32_thread.c)
else()
    target_sources(glx PRIVATE posix_time.h posix_thread.h posix_module.c
            posix_time.c posix_thread.c)
endif()

add_custom_target(update_mappings
    COMMAND "${CMAKE_COMMAND}" -P "${GLX_SOURCE_DIR}/CMake/GenerateMappings.cmake" mappings.h.in mappings.h
    WORKING_DIRECTORY ".."
    COMMENT "Updating gamepad mappings from upstream repository"
    SOURCES mappings.h.in "${GLX_SOURCE_DIR}/CMake/GenerateMappings.cmake"
    VERBATIM)

set_target_properties(update_mappings PROPERTIES FOLDER "GLX")

if (GLX_BUILD_COCOA)
    enable_language(OBJC)
    target_compile_definitions(glx PRIVATE _GLX_COCOA)
    target_sources(glx PRIVATE cocoa_platform.h cocoa_joystick.h cocoa_init.m
            cocoa_joystick.m cocoa_monitor.m cocoa_window.m
            nsgl_context.m)
endif()

if (GLX_BUILD_WIN32)
    target_compile_definitions(glx PRIVATE _GLX_WIN32)
    target_sources(glx PRIVATE win32_platform.h win32_joystick.h win32_init.c
            win32_joystick.c win32_monitor.c win32_window.c
            wgl_context.c)
endif()

if (GLX_BUILD_X11)
    target_compile_definitions(glx PRIVATE _GLX_X11)
    target_sources(glx PRIVATE x11_platform.h x11_init.c
            x11_monitor.c x11_window.c xkb_unicode.c
            glx_context.c)
endif()

if (GLX_BUILD_WAYLAND)
    target_compile_definitions(glx PRIVATE _GLX_WAYLAND)
    target_sources(glx PRIVATE wl_platform.h wl_init.c
            wl_monitor.c wl_window.c)
endif()

if (GLX_BUILD_X11 OR GLX_BUILD_WAYLAND)
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_sources(glx PRIVATE linux_joystick.h linux_joystick.c)
    endif()
    target_sources(glx PRIVATE posix_poll.h posix_poll.c)
endif()

if (GLX_BUILD_WAYLAND)
    include(CheckIncludeFiles)
    include(CheckFunctionExists)
    check_function_exists(memfd_create HAVE_MEMFD_CREATE)
    if (HAVE_MEMFD_CREATE)
        target_compile_definitions(glx PRIVATE HAVE_MEMFD_CREATE)
    endif()

    find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
    if (NOT WAYLAND_SCANNER_EXECUTABLE)
        message(FATAL_ERROR "Failed to find wayland-scanner")
    endif()

    macro(generate_wayland_protocol protocol_file)
        set(protocol_path "${GLX_SOURCE_DIR}/deps/wayland/${protocol_file}")

        string(REGEX REPLACE "\\.xml$" "-client-protocol.h" header_file ${protocol_file})
        string(REGEX REPLACE "\\.xml$" "-client-protocol-code.h" code_file ${protocol_file})

        add_custom_command(OUTPUT ${header_file}
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header "${protocol_path}" ${header_file}
            DEPENDS "${protocol_path}"
            VERBATIM)

        add_custom_command(OUTPUT ${code_file}
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code "${protocol_path}" ${code_file}
            DEPENDS "${protocol_path}"
            VERBATIM)

        target_sources(glx PRIVATE ${header_file} ${code_file})
    endmacro()

    generate_wayland_protocol("wayland.xml")
    generate_wayland_protocol("viewporter.xml")
    generate_wayland_protocol("xdg-shell.xml")
    generate_wayland_protocol("idle-inhibit-unstable-v1.xml")
    generate_wayland_protocol("pointer-constraints-unstable-v1.xml")
    generate_wayland_protocol("relative-pointer-unstable-v1.xml")
    generate_wayland_protocol("fractional-scale-v1.xml")
    generate_wayland_protocol("xdg-activation-v1.xml")
    generate_wayland_protocol("xdg-decoration-unstable-v1.xml")
endif()

if (WIN32 AND GLX_BUILD_SHARED_LIBRARY)
    configure_file(glx.rc.in glx.rc @ONLY)
    target_sources(glx PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/glx.rc")
endif()

if (UNIX AND GLX_BUILD_SHARED_LIBRARY)
    # On Unix-like systems, shared libraries can use the soname system.
    set(GLX_LIB_NAME glx)
else()
    set(GLX_LIB_NAME glx)
endif()
set(GLX_LIB_NAME_SUFFIX "")

set_target_properties(glx PROPERTIES
                      OUTPUT_NAME ${GLX_LIB_NAME}
                      VERSION ${GLX_VERSION_MAJOR}.${GLX_VERSION_MINOR}
                      SOVERSION ${GLX_VERSION_MAJOR}
                      POSITION_INDEPENDENT_CODE ON
                      C_STANDARD 99
                      C_EXTENSIONS OFF
                      DEFINE_SYMBOL _GLX_BUILD_DLL
                      FOLDER "GLX")

target_include_directories(glx PUBLIC
                           "$<BUILD_INTERFACE:${GLX_SOURCE_DIR}/include>"
                           "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_include_directories(glx PRIVATE
                           "${GLX_SOURCE_DIR}/src"
                           "${GLX_BINARY_DIR}/src"
                           "${GLX_BINARY_DIR}/src/backend")
target_link_libraries(glx PRIVATE Threads::Threads)

if (GLX_BUILD_WIN32)
    list(APPEND glx_PKG_LIBS "-lgdi32")
endif()

if (GLX_BUILD_COCOA)
    target_link_libraries(glx PRIVATE "-framework Cocoa"
                                       "-framework IOKit"
                                       "-framework QuartzCore")

    list(APPEND glx_PKG_LIBS "-framework Cocoa"
                              "-framework IOKit"
                              "-framework QuartzCore")
endif()

if (GLX_BUILD_WAYLAND)
    include(FindPkgConfig)

    pkg_check_modules(Wayland REQUIRED
        wayland-client>=0.2.7
        wayland-cursor>=0.2.7
        wayland-egl>=0.2.7
        xkbcommon>=0.5.0)

    target_include_directories(glx PRIVATE ${Wayland_INCLUDE_DIRS})

    if (NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(EpollShim)
        if (EPOLLSHIM_FOUND)
            target_include_directories(glx PRIVATE ${EPOLLSHIM_INCLUDE_DIRS})
            target_link_libraries(glx PRIVATE ${EPOLLSHIM_LIBRARIES})
        endif()
    endif()
endif()

if (GLX_BUILD_X11)
    find_package(X11 REQUIRED)
    target_include_directories(glx PRIVATE "${X11_X11_INCLUDE_PATH}")

    # Check for XRandR (modern resolution switching and gamma control)
    if (NOT X11_Xrandr_INCLUDE_PATH)
        message(FATAL_ERROR "RandR headers not found; install libxrandr development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xrandr_INCLUDE_PATH}")

    # Check for Xinerama (legacy multi-monitor support)
    if (NOT X11_Xinerama_INCLUDE_PATH)
        message(FATAL_ERROR "Xinerama headers not found; install libxinerama development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xinerama_INCLUDE_PATH}")

    # Check for Xkb (X keyboard extension)
    if (NOT X11_Xkb_INCLUDE_PATH)
        message(FATAL_ERROR "XKB headers not found; install X11 development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xkb_INCLUDE_PATH}")

    # Check for Xcursor (cursor creation from RGBA images)
    if (NOT X11_Xcursor_INCLUDE_PATH)
        message(FATAL_ERROR "Xcursor headers not found; install libxcursor development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xcursor_INCLUDE_PATH}")

    # Check for XInput (modern HID input)
    if (NOT X11_Xi_INCLUDE_PATH)
        message(FATAL_ERROR "XInput headers not found; install libxi development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xi_INCLUDE_PATH}")

    # Check for X Shape (custom window input shape)
    if (NOT X11_Xshape_INCLUDE_PATH)
        message(FATAL_ERROR "X Shape headers not found; install libxext development package")
    endif()
    target_include_directories(glx PRIVATE "${X11_Xshape_INCLUDE_PATH}")
endif()

if (UNIX AND NOT APPLE)
    find_library(RT_LIBRARY rt)
    mark_as_advanced(RT_LIBRARY)
    if (RT_LIBRARY)
        target_link_libraries(glx PRIVATE "${RT_LIBRARY}")
        list(APPEND glx_PKG_LIBS "-lrt")
    endif()

    find_library(MATH_LIBRARY m)
    mark_as_advanced(MATH_LIBRARY)
    if (MATH_LIBRARY)
        target_link_libraries(glx PRIVATE "${MATH_LIBRARY}")
        list(APPEND glx_PKG_LIBS "-lm")
    endif()

    if (CMAKE_DL_LIBS)
        target_link_libraries(glx PRIVATE "${CMAKE_DL_LIBS}")
        list(APPEND glx_PKG_LIBS "-l${CMAKE_DL_LIBS}")
    endif()
endif()

if (APPLE)
    target_link_libraries(glx PRIVATE "-framework CoreFoundation")
    list(APPEND glx_PKG_LIBS "-framework CoreFoundation")
endif()

if (WIN32)
    if (GLX_USE_HYBRID_HPG)
        target_compile_definitions(glx PRIVATE _GLX_USE_HYBRID_HPG)
    endif()
endif()

# Enable a reasonable set of warnings
# NOTE: The order matters here, Clang-CL matches both MSVC and Clang
if (MSVC)
    target_compile_options(glx PRIVATE "/W3")
elseif (CMAKE_C_COMPILER_ID STREQUAL "GNU" OR
        CMAKE_C_COMPILER_ID STREQUAL "Clang" OR
        CMAKE_C_COMPILER_ID STREQUAL "AppleClang")

    target_compile_options(glx PRIVATE "-Wall")
endif()

if (GLX_BUILD_WIN32)
    target_compile_definitions(glx PRIVATE UNICODE _UNICODE)
endif()

# Workaround for the MS CRT deprecating parts of the standard library
if (MSVC OR CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    target_compile_definitions(glx PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Workaround for -std=c99 on Linux disabling _DEFAULT_SOURCE (POSIX 2008 and more)
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(glx PRIVATE _DEFAULT_SOURCE)
endif()

if (GLX_BUILD_SHARED_LIBRARY)
    if (WIN32)
        if (MINGW)
            # Remove the lib prefix on the DLL (but not the import library)
            set_target_properties(glx PROPERTIES PREFIX "")

            # Add a suffix to the import library to avoid naming conflicts
            set_target_properties(glx PROPERTIES IMPORT_SUFFIX "dll.a")
        else()
            # Add a suffix to the import library to avoid naming conflicts
            set_target_properties(glx PROPERTIES IMPORT_SUFFIX "dll.lib")
        endif()
        set (GLX_LIB_NAME_SUFFIX "dll")

        target_compile_definitions(glx INTERFACE GLX_DLL)
    endif()

    if (MINGW)
        # Enable link-time exploit mitigation features enabled by default on MSVC
        include(CheckCCompilerFlag)
        include(CMakePushCheckState)

        # Compatibility with data execution prevention (DEP)
        cmake_push_check_state()
        set(CMAKE_REQUIRED_FLAGS "-Wl,--nxcompat")
        check_c_compiler_flag("" _GLX_HAS_DEP)
        if (_GLX_HAS_DEP)
            target_link_libraries(glx PRIVATE "-Wl,--nxcompat")
        endif()
        cmake_pop_check_state()

        # Compatibility with address space layout randomization (ASLR)
        cmake_push_check_state()
        set(CMAKE_REQUIRED_FLAGS "-Wl,--dynamicbase")
        check_c_compiler_flag("" _GLX_HAS_ASLR)
        if (_GLX_HAS_ASLR)
            target_link_libraries(glx PRIVATE "-Wl,--dynamicbase")
        endif()
        cmake_pop_check_state()

        # Compatibility with 64-bit address space layout randomization (ASLR)
        cmake_push_check_state()
        set(CMAKE_REQUIRED_FLAGS "-Wl,--high-entropy-va")
        check_c_compiler_flag("" _GLX_HAS_64ASLR)
        if (_GLX_HAS_64ASLR)
            target_link_libraries(glx PRIVATE "-Wl,--high-entropy-va")
        endif()
        cmake_pop_check_state()
    endif()

    if (UNIX)
        # Hide symbols not explicitly tagged for export from the shared library
        target_compile_options(glx PRIVATE "-fvisibility=hidden")
    endif()
endif()

list(JOIN glx_PKG_DEPS " " deps)
list(JOIN glx_PKG_LIBS " " libs)

set(GLX_PKG_CONFIG_REQUIRES_PRIVATE "${deps}" CACHE INTERNAL
    "GLX pkg-config Requires.private")
set(GLX_PKG_CONFIG_LIBS_PRIVATE "${libs}" CACHE INTERNAL
    "GLX pkg-config Libs.private")

configure_file("${GLX_SOURCE_DIR}/CMake/glx.pc.in" glx.pc @ONLY)

if (GLX_INSTALL)
    install(TARGETS glx
            EXPORT glxTargets
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
            ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
endif()

