cmake_minimum_required(VERSION 3.10)
project(raster-2d-cutting CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenMP)

add_executable(empacotador
    src/main.cpp
    src/grid.cpp
    src/molde.cpp
    src/empacotador.cpp
    src/genetico.cpp
    src/conversor.cpp
    src/io.cpp
)

target_include_directories(empacotador PRIVATE include)

if(OpenMP_CXX_FOUND)
    target_link_libraries(empacotador PRIVATE OpenMP::OpenMP_CXX)
endif()

# Converte todos os .ppm de um diretório (padrão: "outputs") para outputs/*.png
add_executable(ppm2png
    src/ppm2png.cpp
    src/conversor.cpp
)

target_include_directories(ppm2png PRIVATE include)
