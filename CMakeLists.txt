cmake_minimum_required(VERSION 3.16)
project(RobRunOptimizer VERSION 1.4.0 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(RobRunOptimizer WIN32
    src/main.cpp
    src/common/json_mini.cpp
    src/common/win_utils.cpp
    src/optimizer/power_manager.cpp
    src/optimizer/game_optimizer.cpp
    src/optimizer/system_network.cpp
    src/optimizer/restore_manager.cpp
    src/ui/main_window.cpp
    src/resources/resource.rc
)

target_include_directories(RobRunOptimizer PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src>
)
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
