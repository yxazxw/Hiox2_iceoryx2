project(ConfMMapClass)

# LOCAL 区分是 ubuntu 环境 还是 集成环境
# U_ENV A_ENV NAD_ENV 区分运行环境：ubuntu  A核 Nad核
# 其中有部分环境 A_ENV U_ENV 是一样的

option(LOCAL "Compile LOCAL" OFF)
if(LOCAL)
    option(A_ENV "Compile A_ENV or U_ENV" OFF)
    option(USE_CONFMMAP_LIB "Compile test ConfMMap" OFF)
else()
    set(A_ENV ON)#A核 跟NAD核 只修改这里即可
    set(U_ENV OFF)
    set(USE_CONFMMAP_LIB OFF)
    set(HS_APP ${DEST_DIR}/oemapp)
    set(QL_TOOLCHAIN_DIR "/opt/ql_crosstools/ql-ag35-1806e-gcc-8.4.0-glibc-v1-toolchain")
endif()

message(STATUS "LOCAL:${LOCAL} A_ENV:${A_ENV} NAD_ENV:${NAD_ENV}")


if(A_ENV OR U_ENV) 
#A_ENV U_ENV
    message(STATUS "Start Compile by A_ENV or U_ENV")
    cmake_minimum_required(VERSION 2.8.8 FATAL_ERROR)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}  -std=c++17 -g -O3 -Wall -fpermissive")
else() 
# NAD_ENV 
    message(STATUS "Start Compile by NAD_ENV")
    cmake_minimum_required(VERSION 3.0)
    # setup arm linux project
    set(CMAKE_SYSTEM_NAME Linux)
    set(CMAKE_SYSTEM_PROCESSOR arm)
    set(CMAKE_C_COMPILER	${QL_TOOLCHAIN_DIR}/bin/arm-openwrt-linux-gnueabi-gcc)
    set(CMAKE_CXX_COMPILER	${QL_TOOLCHAIN_DIR}/bin/arm-openwrt-linux-gnueabi-g++)
    # setup qlsdk cflags
    set(QL_SDK_FLAGS "-march=armv7-a -marm -mfpu=neon -mfloat-abi=hard -pthread") 
    set(CMAKE_C_FLAGS ${QL_SDK_FLAGS})
    set(CMAKE_CXX_FLAGS ${QL_SDK_FLAGS} )
endif()
add_definitions(-D_LOG) # 日志输出

include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${CMAKE_SOURCE_DIR}/src/can)
include_directories(${CMAKE_SOURCE_DIR}/src/utility)

file(GLOB SRC_LIST
    "${CMAKE_SOURCE_DIR}/src/*.h"
    "${CMAKE_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/can/*.h"
    "${CMAKE_SOURCE_DIR}/src/can/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/utility/*.h"
    "${CMAKE_SOURCE_DIR}/src/utility/*.cpp"
    "${CMAKE_SOURCE_DIR}/doc/*")


if(U_ENV)
    add_definitions(-DU_ENV)  
elseif(A_ENV)
    add_definitions(-DA_ENV)
endif()  


add_library(confMMap SHARED ${SRC_LIST})
target_link_libraries(confMMap rt)

set(HEADERS 
    ${PROJECT_SOURCE_DIR}/src/ConfMMapClass.h
    ${PROJECT_SOURCE_DIR}/src/can/ICanUtil.h
    ${PROJECT_SOURCE_DIR}/src/can/IntelCanUtil.h
    ${PROJECT_SOURCE_DIR}/src/can/MotorolaCanUtil.h
)

if(LOCAL)
    # set(CMAKE_INSTALL_PREFIX "/home/work/ext/yiqi/sambaDir")
    # install(TARGETS confMMap LIBRARY        DESTINATION ${CMAKE_INSTALL_PREFIX}/confmmap
    # PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE    )
    if(U_ENV)
        install(FILES ${HEADERS} 
            DESTINATION ${PROJECT_SOURCE_DIR}/build/lib/)
        install(TARGETS confMMap LIBRARY        
            DESTINATION ${PROJECT_SOURCE_DIR}/build/lib/
            PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    elseif(A_ENV)
        install(FILES ${HEADERS}      
            DESTINATION ${A_ENV_INSTALL_PATH}/usr/include/)
        install(TARGETS confMMap LIBRARY        
            DESTINATION ${A_ENV_INSTALL_PATH}/usr/lib/
            PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    else()
        install(FILES ${HEADERS}      
            DESTINATION ${QL_TOOLCHAIN_DIR}/include/)
        install(TARGETS confMMap LIBRARY        
            DESTINATION ${QL_TOOLCHAIN_DIR}/lib/
            PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    endif()

else()
    install(TARGETS confMMap LIBRARY
        DESTINATION "/usr/lib/"
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    install(FILES ${HEADERS}      
        DESTINATION "/usr/include/")  
endif()



message(STATUS "Compile test ConfMMap? ${USE_CONFMMAP_LIB}")

if(USE_CONFMMAP_LIB)
    add_executable(testConfMMap ${CMAKE_SOURCE_DIR}/testConfMMap.cpp)
    if(A_ENV)
        target_link_libraries(testConfMMap confMMap)
    else()
        target_link_libraries(testConfMMap confMMap rt pthread) #rt -NAD need
    endif()

    add_executable(testotagetcaninfo ${CMAKE_SOURCE_DIR}/testOTAGetCanInfo.cpp)
    if(A_ENV)
        target_link_libraries(testotagetcaninfo confMMap)
    else()
        target_link_libraries(testotagetcaninfo confMMap rt pthread) #rt -NAD need
    endif()
endif()
