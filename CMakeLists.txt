cmake_minimum_required(VERSION 3.20)
project(STLViewer VERSION 0.5.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "STLViewer requires Windows.")
endif()

enable_language(RC)
# Ship the viewer and Explorer integration without a separate VC++ runtime installer.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(STLViewerMesh STATIC src/mesh.cpp src/mesh.h src/obj.cpp src/language.h)
target_include_directories(STLViewerMesh PUBLIC src)
target_compile_features(STLViewerMesh PUBLIC cxx_std_20)

add_library(STLViewerSettings STATIC src/settings.cpp src/settings.h src/translations.cpp src/translations.h)
# Embed the same English dictionary in each executable for a standalone fallback.
target_sources(STLViewerSettings INTERFACE src/language.rc)
target_include_directories(STLViewerSettings PUBLIC src INTERFACE Languages)
target_compile_features(STLViewerSettings PUBLIC cxx_std_20)
target_link_libraries(STLViewerSettings PRIVATE shell32 ole32)

set_source_files_properties(src/viewer.hlsl PROPERTIES HEADER_FILE_ONLY TRUE)
set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS "STLVIEWER_VERSION=\"${PROJECT_VERSION}\"")
add_executable(STLViewer WIN32
    src/main.cpp
    src/renderer.cpp src/renderer.h
    src/overlay.cpp src/view.h src/camera.h
    src/theme.cpp src/theme.h
    src/recent.cpp src/recent.h
    src/resource.h src/viewer.hlsl viewer.rc
)
target_include_directories(STLViewer PRIVATE assets)
target_link_libraries(STLViewer PRIVATE STLViewerMesh STLViewerSettings
    d3d11 dxgi d3dcompiler d2d1 dwrite comdlg32 shell32 ole32 dwmapi advapi32)
target_compile_definitions(STLViewer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

if(MSVC)
    target_compile_options(STLViewer PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/MP;/W4;/permissive-;/utf-8>")
endif()

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT STLViewer)

# The shell loads this module separately. Never link the viewer window into Explorer.
add_library(STLThumbnail SHARED
    src/shell/provider.cpp src/shell/provider.def src/shell/identity.h
    src/shell/preview.cpp src/shell/preview.h src/camera.h
)
target_link_libraries(STLThumbnail PRIVATE STLViewerMesh gdi32 ole32 uuid)
add_executable(STLThumbnails WIN32 src/shell/control.cpp src/shell/identity.h)
target_link_libraries(STLThumbnails PRIVATE STLViewerSettings advapi32 shell32 shlwapi ole32 uuid)
add_dependencies(STLThumbnails STLThumbnail)

# Copy dictionaries even if only an INI changed and neither executable needs linking.
add_custom_target(ViewerLanguages
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:STLViewer>/Languages"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/Languages/EN.ini" "${CMAKE_CURRENT_SOURCE_DIR}/Languages/RU.ini"
        "$<TARGET_FILE_DIR:STLViewer>/Languages"
    SOURCES Languages/EN.ini Languages/RU.ini
    VERBATIM)
add_dependencies(STLViewer ViewerLanguages)
add_dependencies(STLThumbnails ViewerLanguages)

foreach(module IN ITEMS STLViewerMesh STLViewerSettings STLThumbnail STLThumbnails)
    target_compile_definitions(${module} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    if(MSVC)
        target_compile_options(${module} PRIVATE /MP /W4 /permissive- /utf-8)
    endif()
endforeach()

option(BUILD_TESTING "Build model loader and settings tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    add_executable(MeshTests tests/mesh_tests.cpp)
    target_link_libraries(MeshTests PRIVATE STLViewerMesh)
    add_test(NAME MeshTests COMMAND MeshTests)
    add_executable(SettingsTests tests/settings_tests.cpp)
    target_link_libraries(SettingsTests PRIVATE STLViewerSettings)
    add_dependencies(SettingsTests ViewerLanguages)
    if(MSVC)
        target_compile_options(SettingsTests PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
    endif()
    add_test(NAME SettingsTests COMMAND SettingsTests)
endif()

# Packaging is optional. A normal build does not require the Inno Setup compiler.
if(MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    find_program(ISCC_EXECUTABLE NAMES ISCC.exe
        HINTS "${CMAKE_CURRENT_SOURCE_DIR}/build/tools/Inno Setup 6"
              "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6"
              "$ENV{ProgramFiles\(x86\)}/Inno Setup 6"
              "$ENV{ProgramFiles}/Inno Setup 6"
        DOC "Inno Setup command-line compiler (6.6 or newer)")
    if(ISCC_EXECUTABLE)
        add_custom_target(installer
            COMMAND "${ISCC_EXECUTABLE}"
                "/DBinDir=$<TARGET_FILE_DIR:STLViewer>"
                "/DViewerVersion=${PROJECT_VERSION}"
                "/O${CMAKE_BINARY_DIR}/installer"
                "${CMAKE_CURRENT_SOURCE_DIR}/installer/STLViewer.iss"
            DEPENDS STLViewer STLThumbnail STLThumbnails
            SOURCES installer/STLViewer.iss
            COMMENT "Building STL Viewer setup for Windows x64"
            VERBATIM)
    endif()
endif()
