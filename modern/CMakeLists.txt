cmake_minimum_required(VERSION 3.24)
project(ResolutionHub LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CRU_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../CRU/CRU)
set(TOOLS ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(IMGUI ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)

# Original CRU EDID model, compiled unchanged (ANSI Win32, Borland PCH style).
file(GLOB CRU_MODEL ${CRU_SRC}/*Class.cpp)
list(FILTER CRU_MODEL EXCLUDE REGEX "FormClass\\.cpp$")
list(APPEND CRU_MODEL ${CRU_SRC}/Common.cpp)
add_library(cru_model STATIC ${CRU_MODEL})
target_include_directories(cru_model PUBLIC ${CRU_SRC})
target_compile_options(cru_model PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/src/core/compat.h /FICommon.h /W0 /utf-8)
target_compile_definitions(cru_model PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)

# Original SRE model (Scaled Resolution Editor 1.0), compiled unchanged. Its UI is replaced.
set(SRE_SRC ${CMAKE_CURRENT_SOURCE_DIR}/../SRE)
file(GLOB SRE_MODEL ${SRE_SRC}/SRE_*.cpp)
add_library(sre_model STATIC ${SRE_MODEL})
target_include_directories(sre_model PUBLIC ${SRE_SRC})
target_compile_definitions(sre_model PRIVATE UNICODE _UNICODE)
target_compile_options(sre_model PRIVATE /W0 /utf-8)

add_library(imgui STATIC
  ${IMGUI}/imgui.cpp ${IMGUI}/imgui_draw.cpp ${IMGUI}/imgui_tables.cpp ${IMGUI}/imgui_widgets.cpp
  ${IMGUI}/backends/imgui_impl_win32.cpp ${IMGUI}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${IMGUI} ${IMGUI}/backends)
target_compile_definitions(imgui PUBLIC UNICODE _UNICODE)

file(GLOB_RECURSE APP_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(ResolutionHub WIN32 ${APP_SRC} src/app.rc)
target_include_directories(ResolutionHub PRIVATE src)
target_compile_definitions(ResolutionHub PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_compile_options(ResolutionHub PRIVATE /utf-8 /W3 /FICommon.h)
target_link_libraries(ResolutionHub PRIVATE cru_model sre_model imgui d3d11 dxgi dwmapi setupapi comdlg32 shell32 ole32 uxtheme winhttp)
set_target_properties(ResolutionHub PROPERTIES OUTPUT_NAME "ResolutionHub")
target_link_options(ResolutionHub PRIVATE /MANIFEST:NO)
# Tool wrappers include the original C sources; those warn heavily as C++.
set_source_files_properties(
  src/tools/tool_restart.cpp src/tools/tool_resetall.cpp src/tools/tool_installer.cpp
  PROPERTIES COMPILE_OPTIONS "/W0;/permissive")
