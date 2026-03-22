# Define the target system
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# 1. Point to your specific GCC 15.2.0 cross-compilers
set(CMAKE_C_COMPILER /home/amuhak/bin/aarch64-linux-gnu-gcc-15.2.0)
set(CMAKE_CXX_COMPILER /home/amuhak/bin/aarch64-linux-gnu-g++-15.2.0)

# 2. Inject Cortex-A53 and LTO flags
set(COMMON_FLAGS "-mcpu=cortex-a53 -flto")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${COMMON_FLAGS}" CACHE STRING "C Flags" FORCE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMMON_FLAGS}" CACHE STRING "C++ Flags" FORCE)

# 3. Inject static standard library and LTO into the linker
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libstdc++ -static-libgcc -flto" CACHE STRING "Linker Flags" FORCE)