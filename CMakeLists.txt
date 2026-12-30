cmake_minimum_required(VERSION 3.21)
project(VITube CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

# A pasta SDK do ViceHook, igual ou mais velha que o ViceHook.dll instalado. Veja docs/COMPILAR.md.
set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/deps/vicehook/SDK" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")

# Kerosene's addon interface: a single header, so the mod has its page in the Kerosene menu.
set(KEROSENE_ADDON "${CMAKE_SOURCE_DIR}/terceiros/kerosene-addon-1.3" CACHE PATH "Folder with kerosene_addon.h")

add_library(VITube SHARED src/plugin.cpp src/celular.cpp src/linux.cpp)
set_target_properties(VITube PROPERTIES SUFFIX ".asi")
target_include_directories(VITube PRIVATE "${VICEHOOK_SDK}/inc" "${KEROSENE_ADDON}")
target_link_libraries(VITube PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib" ws2_32 ole32 windowscodecs)
target_compile_definitions(VITube PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(VITube PRIVATE /W4 /WX /utf-8)

# O tocador: programa separado com o YouTube Music num WebView2 (pacote oficial da Microsoft).
set(WEBVIEW2 "${CMAKE_SOURCE_DIR}/deps/webview2/build/native" CACHE PATH "WebView2 SDK")
add_executable(tocador WIN32 src/tocador.cpp src/espelho.cpp src/remoto.cpp src/site.rc)
set_target_properties(tocador PROPERTIES OUTPUT_NAME "VITube")
target_include_directories(tocador SYSTEM PRIVATE "${WEBVIEW2}/include")
target_link_libraries(tocador PRIVATE "${WEBVIEW2}/x64/WebView2LoaderStatic.lib" ole32 shell32 user32 shlwapi gdi32 advapi32 version ws2_32 bcrypt crypt32 windowscodecs)
target_compile_definitions(tocador PRIVATE NOMINMAX UNICODE _UNICODE)
target_compile_options(tocador PRIVATE /W4 /WX /utf-8)

# vhsim, the plugin simulator, in build/vhsim: tests the plugin without opening the game.
option(VICEHOOK_SIM "Build vhsim, the plugin simulator" ON)
if(VICEHOOK_SIM AND EXISTS "${VICEHOOK_SDK}/sim/CMakeLists.txt")
  add_subdirectory("${VICEHOOK_SDK}/sim" vhsim-build)
endif()

set_source_files_properties(src/site.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/src/site.html")

# A logica do atalho e do radio, sem o jogo: ctest --test-dir build -C Release
enable_testing()
foreach(t atalho motor ambiente ombros)
  add_executable(teste_${t} testes/${t}.cpp)
  target_include_directories(teste_${t} PRIVATE src)
  target_compile_options(teste_${t} PRIVATE /utf-8)
  add_test(NAME ${t} COMMAND teste_${t})
endforeach()

# O lado do mod na conversa com o tocador do Linux, sem o jogo. Usado pelos testes de testes/linux.
add_executable(ponte_teste testes/linux/ponte_teste.cpp src/linux.cpp)
target_include_directories(ponte_teste PRIVATE src)
target_link_libraries(ponte_teste PRIVATE ws2_32 ole32 windowscodecs)
target_compile_definitions(ponte_teste PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(ponte_teste PRIVATE /W4 /WX /utf-8)
