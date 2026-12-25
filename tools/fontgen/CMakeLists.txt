set(GLX_IMGUI_DIR "${GLX_SOURCE_DIR}/deps/imgui")

add_library(glx_imgui STATIC
    "${GLX_IMGUI_DIR}/imgui.cpp"
    "${GLX_IMGUI_DIR}/imgui_draw.cpp"
    "${GLX_IMGUI_DIR}/imgui_tables.cpp"
    "${GLX_IMGUI_DIR}/imgui_widgets.cpp"
    "${GLX_IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp"
    "${GLX_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
)
target_include_directories(glx_imgui PUBLIC
    "${GLX_IMGUI_DIR}"
    "${GLX_IMGUI_DIR}/backends"
    "${GLX_IMGUI_DIR}/misc/cpp"
)
target_compile_features(glx_imgui PRIVATE cxx_std_17)
set_target_properties(glx_imgui PROPERTIES FOLDER "GLX/Tools")
if (MSVC)
    target_compile_options(glx_imgui PRIVATE /w)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(glx_imgui PRIVATE -w)
endif()

add_executable(sgl_fontgen WIN32 MACOSX_BUNDLE
    main.cpp FontGenerator.cpp GimpGold.cpp StbTrueType.cpp
)
target_link_libraries(sgl_fontgen PRIVATE glx glx_imgui)
target_include_directories(sgl_fontgen BEFORE PRIVATE
    "${GLX_SOURCE_DIR}/include"
    "${GLX_IMGUI_DIR}"
    "${GLX_IMGUI_DIR}/backends"
    "${GLX_IMGUI_DIR}/misc/cpp"
)
target_compile_features(sgl_fontgen PRIVATE cxx_std_23)
target_compile_definitions(sgl_fontgen PRIVATE
    GLX_INCLUDE_NONE
    GLX_FONTGEN_GIMP_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/gimp_gold_font_atlas.py")
set_target_properties(sgl_fontgen PROPERTIES FOLDER "GLX/Tools")

# stb_truetype-Implementierung ohne Projektwarnungen uebersetzen.
if (MSVC)
    set_source_files_properties(StbTrueType.cpp PROPERTIES COMPILE_OPTIONS "/w")
elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(StbTrueType.cpp PROPERTIES COMPILE_OPTIONS "-w")
    target_compile_options(sgl_fontgen PRIVATE -Wall -Wextra -Wpedantic)
endif()

if (MSVC)
    target_link_options(sgl_fontgen PRIVATE /ENTRY:mainCRTStartup)
elseif (CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    target_link_options(sgl_fontgen PRIVATE -Wl,/entry:mainCRTStartup)
endif()

# Bettet die Standard-SDF-Schrift neu ein (nur auf ausdrücklichen Aufruf).
add_executable(glx_sdf_embedder EXCLUDE_FROM_ALL
    embed_sdf.cpp FontGenerator.cpp GimpGold.cpp StbTrueType.cpp
)
target_link_libraries(glx_sdf_embedder PRIVATE glx)
target_include_directories(glx_sdf_embedder BEFORE PRIVATE
    "${GLX_SOURCE_DIR}/include" "${GLX_IMGUI_DIR}")
target_compile_features(glx_sdf_embedder PRIVATE cxx_std_23)
target_compile_definitions(glx_sdf_embedder PRIVATE
    GLX_INCLUDE_NONE
    GLX_FONTGEN_GIMP_SCRIPT="${CMAKE_CURRENT_SOURCE_DIR}/gimp_gold_font_atlas.py")
set_target_properties(glx_sdf_embedder PROPERTIES FOLDER "GLX/Tools")

set(GLX_DEFAULT_SDF_TTF "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    CACHE FILEPATH "TTF für die eingebettete SDF-Schrift")
add_custom_target(glx_embed_default_sdf
    COMMAND glx_sdf_embedder "${GLX_DEFAULT_SDF_TTF}" "${GLX_SOURCE_DIR}/src/DefaultSdfFont.cpp"
    VERBATIM)

if (GLX_INSTALL)
    install(TARGETS sgl_fontgen
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
