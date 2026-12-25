
link_libraries(glx)

include_directories("${GLX_SOURCE_DIR}/deps")

if (MATH_LIBRARY)
    link_libraries("${MATH_LIBRARY}")
endif()

# Workaround for the MS CRT deprecating parts of the standard library
if (MSVC OR CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
endif()

if (WIN32)
    set(ICON glx.rc)
elseif (APPLE)
    set(ICON glx.icns)
endif()

set(GLAD_GL "${GLX_SOURCE_DIR}/deps/glad/gl.h")
set(GLAD_GLES2 "${GLX_SOURCE_DIR}/deps/glad/gles2.h")
set(GETOPT "${GLX_SOURCE_DIR}/deps/getopt.h"
           "${GLX_SOURCE_DIR}/deps/getopt.c")
set(TINYCTHREAD "${GLX_SOURCE_DIR}/deps/tinycthread.h"
                "${GLX_SOURCE_DIR}/deps/tinycthread.c")

add_executable(boing WIN32 MACOSX_BUNDLE boing.c ${ICON} ${GLAD_GL})
add_executable(gears WIN32 MACOSX_BUNDLE gears.c ${ICON} ${GLAD_GL})
add_executable(heightmap WIN32 MACOSX_BUNDLE heightmap.c ${ICON} ${GLAD_GL})
add_executable(offscreen offscreen.c ${ICON} ${GLAD_GL})
add_executable(joystick-info joystick-info.c ${GETOPT})
# glad2 aus include/ statt des glad1-headers unter deps/ verwenden.
target_include_directories(joystick-info BEFORE PRIVATE "${GLX_SOURCE_DIR}/include")

# Mesh-shader example: window/context/input/shaders come from libGLX, only the
# camera math needs GLM (header-only).
find_path(GLX_GLM_INCLUDE_DIR glm/glm.hpp)
if (NOT GLX_GLM_INCLUDE_DIR)
    message(FATAL_ERROR "GLM headers are required for the mesh-shader example")
endif()
add_executable(mesh-shader WIN32 MACOSX_BUNDLE
               mesh-shader/main.cpp mesh-shader/camera.cpp
               mesh-shader/classic_path.cpp ${ICON})
target_include_directories(mesh-shader BEFORE PRIVATE
                           "${GLX_SOURCE_DIR}/include" "${GLX_GLM_INCLUDE_DIR}")
target_compile_definitions(mesh-shader PRIVATE GLX_INCLUDE_NONE
                           MESH_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/mesh-shader/shaders")
set_target_properties(mesh-shader PROPERTIES CXX_STANDARD 23
                      CXX_STANDARD_REQUIRED ON FOLDER "GLX/Examples")

# Atlas font text rendering (bitmap/SDF/MSDF through glx::Font).
add_executable(font-text WIN32 MACOSX_BUNDLE font-text/main.cpp ${ICON})
target_include_directories(font-text BEFORE PRIVATE "${GLX_SOURCE_DIR}/include")
target_compile_definitions(font-text PRIVATE GLX_INCLUDE_NONE
                           GLX_FONT_SGLFONT_PATH="${GLX_SOURCE_DIR}/examples/CloisterBlack.sglfont")
set_target_properties(font-text PROPERTIES CXX_STANDARD 23
                      CXX_STANDARD_REQUIRED ON FOLDER "GLX/Examples")

# Canvas2D: statische und dynamische 2D-Ebene.
add_executable(canvas2d WIN32 MACOSX_BUNDLE canvas2d/main.cpp ${ICON})
target_include_directories(canvas2d BEFORE PRIVATE "${GLX_SOURCE_DIR}/include")
target_compile_definitions(canvas2d PRIVATE GLX_INCLUDE_NONE)
set_target_properties(canvas2d PROPERTIES CXX_STANDARD 23
                      CXX_STANDARD_REQUIRED ON FOLDER "GLX/Examples")

# Extruded 3D mesh font with FreeType outlines and lighting.
add_executable(meshfont-3d WIN32 MACOSX_BUNDLE meshfont-3d.cpp ${ICON})
target_include_directories(meshfont-3d BEFORE PRIVATE
                           "${GLX_SOURCE_DIR}/include" "${GLX_GLM_INCLUDE_DIR}")
target_compile_definitions(meshfont-3d PRIVATE GLX_INCLUDE_NONE)
set_target_properties(meshfont-3d PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON
                                            FOLDER "GLX/Examples")

# Model viewer: full untitled assets if available, otherwise the bundled tests/resources.
add_executable(model-viewer WIN32 MACOSX_BUNDLE model-viewer.cpp ${ICON})
target_include_directories(model-viewer BEFORE PRIVATE "${GLX_SOURCE_DIR}/include"
                                                      ${GLX_GLM_INCLUDE_DIR})
set(GLX_VIEWER_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/model-viewer/resources"
    CACHE PATH "Model-Viewer Assets")
if (NOT EXISTS "${GLX_VIEWER_RESOURCES}/FuturisticGirl.obj")
    set(GLX_VIEWER_RESOURCES "${GLX_SOURCE_DIR}/tests/resources")
endif()
target_compile_definitions(model-viewer PRIVATE GLX_INCLUDE_NONE
                           GLX_MODEL_RESOURCES="${GLX_VIEWER_RESOURCES}")
set_target_properties(model-viewer PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON
                                             FOLDER "GLX/Examples")
add_executable(particles WIN32 MACOSX_BUNDLE particles.c ${ICON} ${TINYCTHREAD} ${GETOPT} ${GLAD_GL})
add_executable(sharing WIN32 MACOSX_BUNDLE sharing.c ${ICON} ${GLAD_GL})
add_executable(splitview WIN32 MACOSX_BUNDLE splitview.c ${ICON} ${GLAD_GL})
add_executable(triangle-opengl WIN32 MACOSX_BUNDLE triangle-opengl.c ${ICON} ${GLAD_GL})
add_executable(triangle-opengles WIN32 MACOSX_BUNDLE triangle-opengles.c ${ICON} ${GLAD_GLES2})
add_executable(wave WIN32 MACOSX_BUNDLE wave.c ${ICON} ${GLAD_GL})
add_executable(windows WIN32 MACOSX_BUNDLE windows.c ${ICON} ${GLAD_GL})

target_link_libraries(particles Threads::Threads)
if (RT_LIBRARY)
    target_link_libraries(particles "${RT_LIBRARY}")
endif()

set(GUI_ONLY_BINARIES boing gears heightmap particles sharing splitview
    triangle-opengl triangle-opengles wave windows mesh-shader font-text meshfont-3d
    model-viewer canvas2d)
set(CONSOLE_BINARIES offscreen joystick-info)

set_target_properties(${GUI_ONLY_BINARIES} ${CONSOLE_BINARIES} PROPERTIES
                      C_STANDARD 99
                      FOLDER "GLX/Examples")

if (MSVC)
    # Tell MSVC to use main instead of WinMain
    set_target_properties(${GUI_ONLY_BINARIES} PROPERTIES
                          LINK_FLAGS "/ENTRY:mainCRTStartup")
elseif (CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    # Tell Clang using MS CRT to use main instead of WinMain
    set_target_properties(${GUI_ONLY_BINARIES} PROPERTIES
                          LINK_FLAGS "-Wl,/entry:mainCRTStartup")
endif()

if (APPLE)
    set_target_properties(boing PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Boing")
    set_target_properties(gears PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Gears")
    set_target_properties(heightmap PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Heightmap")
    set_target_properties(particles PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Particles")
    set_target_properties(sharing PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Sharing")
    set_target_properties(triangle-opengl PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "OpenGL Triangle")
    set_target_properties(triangle-opengles PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "OpenGL ES Triangle")
    set_target_properties(splitview PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "SplitView")
    set_target_properties(wave PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Wave")
    set_target_properties(windows PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "Windows")

    set_source_files_properties(glx.icns PROPERTIES
                                MACOSX_PACKAGE_LOCATION "Resources")
    set_target_properties(${GUI_ONLY_BINARIES} PROPERTIES
                          MACOSX_BUNDLE_SHORT_VERSION_STRING ${GLX_VERSION}
                          MACOSX_BUNDLE_LONG_VERSION_STRING ${GLX_VERSION}
                          MACOSX_BUNDLE_ICON_FILE glx.icns
                          MACOSX_BUNDLE_INFO_PLIST "${GLX_SOURCE_DIR}/CMake/Info.plist.in")
endif()

