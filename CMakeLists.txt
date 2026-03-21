cmake_minimum_required(VERSION 4.0)
project(WordleSolver)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages built by vcpkg
find_package(nlohmann_json CONFIG REQUIRED)
find_package(unofficial-uwebsockets CONFIG REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(WordleSolver main.cpp)

# Link them to your solver executable
target_link_libraries(WordleSolver PRIVATE
        Threads::Threads
        nlohmann_json::nlohmann_json
        unofficial::uwebsockets::uwebsockets
        ${OpenCV_LIBS}
)

