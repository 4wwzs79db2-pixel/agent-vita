cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(agent_vita)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Agent Vita")
set(VITA_TITLEID  "AGVT00001")
set(VITA_VERSION  "03.00")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -Wall -Wno-unused-function -Wno-misleading-indentation")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-T,${VITASDK}/arm-vita-eabi/lib/ldscripts/vita.x -Wl,--no-warn-rwx-segments")

add_executable(${PROJECT_NAME}
  main.c
)

set(VITA_LIB_DIR "${VITASDK}/arm-vita-eabi/lib")
file(GLOB SHARK_LIBS "${VITASDK}/arm-vita-eabi/lib/lib*shark*.a")
file(GLOB SHACC_LIBS "${VITA_LIB_DIR}/lib*Shacc*.a" "${VITA_LIB_DIR}/lib*shacc*.a")

target_link_libraries(${PROJECT_NAME}
  -Wl,--start-group
  vitaGL
  ${SHARK_LIBS}
  ${SHACC_LIBS}
  mathneon
  taihen_stub
  SceKernelDmacMgr_stub
  SceDisplay_stub
  SceCtrl_stub
  SceGxm_stub
  SceCommonDialog_stub
  SceSysmodule_stub
  SceKernelThreadMgr_stub
  SceSysmem_stub
  SceAppMgr_stub
  stdc++
  m
  -Wl,--end-group
)

vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME} UNSAFE)
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
)
