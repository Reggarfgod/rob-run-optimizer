cmake_minimum_required(VERSION 3.16)
project(RobRunOptimizer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(RobRunOptimizer WIN32 main.cpp resource.rc)

target_compile_definitions(RobRunOptimizer PRIVATE UNICODE _UNICODE)

target_link_libraries(RobRunOptimizer PRIVATE
    gdiplus
    dwmapi
    dxgi
    powrprof
    iphlpapi
    setupapi
    ole32
    shell32
    comctl32
    gdi32
    user32
    advapi32
    uuid
    ws2_32
)

if (MINGW)
    target_compile_options(RobRunOptimizer PRIVATE -municode -Wall -Wextra)
    target_link_options(RobRunOptimizer PRIVATE -static -static-libgcc -static-libstdc++ -s -municode)
endif()
