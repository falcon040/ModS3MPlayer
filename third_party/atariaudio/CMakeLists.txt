cmake_minimum_required(VERSION 3.20)
project(AtariAudioReduced LANGUAGES CXX)
option(ATARIAUDIO_ENABLE_YM "Include optional standalone YM/YMT/MIX1 playback" OFF)
add_library(AtariAudio STATIC
    src/AtariAudioRenderer.cpp src/AtariMachine.cpp src/Blitter.cpp
    src/Mk68901.cpp src/SndhRenderer.cpp src/SteDac.cpp src/ym2149c.cpp
    src/external/ice_24.cpp
    src/external/Musashi/m68k.cpp src/external/Musashi/m68kcpu.cpp
    src/external/Musashi/m68kops.cpp)
target_include_directories(AtariAudio PUBLIC src)
target_compile_features(AtariAudio PUBLIC cxx_std_17)
target_compile_definitions(AtariAudio PUBLIC ATARIAUDIO_ENABLE_YM=$<BOOL:${ATARIAUDIO_ENABLE_YM}>)
if(ATARIAUDIO_ENABLE_YM)
    target_sources(AtariAudio PRIVATE src/YmRenderer.cpp)
endif()
if(MSVC)
    target_compile_options(AtariAudio PRIVATE /W3 /Gy /Gw)
    set_property(TARGET AtariAudio PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
else()
    target_compile_options(AtariAudio PRIVATE -ffunction-sections -fdata-sections)
endif()
