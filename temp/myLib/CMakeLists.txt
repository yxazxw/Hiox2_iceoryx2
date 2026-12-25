cmake_minimum_required(VERSION 3.10 FATAL_ERROR)

set(PROJECT_NAME_PERFIX testIceoryx)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project(${PROJECT_NAME_PERFIX})

# set(CMAKE_VERBOSE_MAKEFILE on)


set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fPIC -g")


# 打印找到的信息
message(STATUS "==================CMAKE==================")
message(STATUS "CPU_TYPE =====>${CPU_TYPE}")
message(STATUS "WIN32 =====>${WIN32}")
message(STATUS "UNIX =====>${UNIX}")
message(STATUS "==================CMAKE==================")
message(STATUS "CMAKE_SYSROOT =====>${CMAKE_SYSROOT}")
message(STATUS "CMAKE_SOURCE_DIR =====>${CMAKE_SOURCE_DIR}")
message(STATUS "CMAKE_CXX_COMPILER =====>${CMAKE_CXX_COMPILER}")
message(STATUS "CMAKE_CXX_FLAGS =====>${CMAKE_CXX_FLAGS}")

message(STATUS "CMAKE_PREFIX_PATH: ${CMAKE_PREFIX_PATH}")
message(STATUS "CMAKE_FIND_ROOT_PATH: ${CMAKE_FIND_ROOT_PATH}")
message(STATUS "CMAKE_FIND_ROOT_PATH_MODE_PACKAGE: ${CMAKE_FIND_ROOT_PATH_MODE_PACKAGE}")
message(STATUS "CMAKE_INSTALL_PREFIX: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "CMAKE_CURRENT_SOURCE_DIR: ${CMAKE_CURRENT_SOURCE_DIR}")

message(STATUS "===================SYSROOT_DIR=====================")
message(STATUS "SYSROOT_DIR =====>${SYSROOT_DIR}")

# 定义函数：函数名(参数1 参数2 ...)
function(start_build)
message(STATUS "===================Server Start Compile=====================")
####配置和编译 Server
file(GLOB SRC_SERVER_FILES
        "${CMAKE_SOURCE_DIR}/src/common/*.cpp"
        "${CMAKE_SOURCE_DIR}/src/*.cpp"
        )
# message(STATUS "===================Server Start Compile===============1======")
add_executable(${PROJECT_NAME_PERFIX} ${SRC_SERVER_FILES})

# message(STATUS "===================Server Start Compile===============2======")
target_include_directories(${PROJECT_NAME_PERFIX}  PRIVATE  ${CMAKE_CURRENT_SOURCE_DIR}/src/common)

# message(STATUS "===================Server Start Compile===============3======")
target_link_libraries(${PROJECT_NAME_PERFIX} PRIVATE iceoryx2-cxx::shared-lib-cxx pthread rt)


endfunction()

if(CPU_TYPE STREQUAL "x86")
message(STATUS "x86....................")
list(APPEND CMAKE_PREFIX_PATH "/home/work/work/0myTest/iceoryxTest/zip/iceoryx2-0.9.3/target/ffi/cpp/0installx86")
find_package(iceoryx2-cxx REQUIRED)
start_build()

elseif(CPU_TYPE STREQUAL "arm")
message(STATUS "arm....................")

list(APPEND CMAKE_PREFIX_PATH "/home/work/work/0myTest/iceoryxTest/zip/iceoryx2-0.9.3/target/ffi/cpp/0installArm")
find_package(iceoryx2-cxx REQUIRED)
start_build()

else()
message(STATUS "${CPU_TYPE}....................end")

endif()


# add_definitions(-DHSM_CLIENT_TRANSFER_MODE=1)


# include_directories(${CMAKE_SOURCE_DIR}/inc)




