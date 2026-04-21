cmake_minimum_required(VERSION 4.0)
project(WordleSolver)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(unofficial-uwebsockets CONFIG REQUIRED)
find_package(simpleble CONFIG REQUIRED)
find_package(OpenCV REQUIRED COMPONENTS core imgproc videoio)
find_package(Threads REQUIRED)
find_package(OpenMP REQUIRED)

add_executable(WordleSolver main.cpp
        BleDongleClient.cpp
        WordleSolver.cpp
        WordListLoader.cpp
        Benchmark.cpp
)

target_link_libraries(WordleSolver PRIVATE
        Threads::Threads
        OpenMP::OpenMP_CXX
        nlohmann_json::nlohmann_json
        unofficial::uwebsockets::uwebsockets
        simpleble::simpleble
        opencv_core
        opencv_imgproc
        opencv_videoio
)