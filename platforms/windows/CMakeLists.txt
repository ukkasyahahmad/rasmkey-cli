cmake_minimum_required(VERSION 3.24)
project(RasmKeyWindows LANGUAGES C CXX)

add_subdirectory(../../engine rasmkey-engine)
add_library(RasmKey SHARED dll.cpp registration.cpp text_service.cpp RasmKey.def)
target_compile_features(RasmKey PRIVATE cxx_std_17)
target_compile_definitions(RasmKey PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(RasmKey PRIVATE /utf-8 /W4)
target_link_libraries(RasmKey PRIVATE rasmkey_engine ole32 oleaut32 uuid advapi32 user32 gdi32)
