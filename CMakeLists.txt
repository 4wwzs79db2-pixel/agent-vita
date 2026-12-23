cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(agent_vita C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Agent Vita")
set(VITA_TITLEID  "AGNT00001")
set(VITA_VERSION  "01.00")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -Wall -O2")

add_executable(agent_vita
  main.c
)

target_link_options(agent_vita PRIVATE
  -Wl,--wrap=sceDmacMemcpy
)

target_link_libraries(agent_vita
  -Wl,--start-group
  vitaGL
  vitashark
  SceShaccCg_stub
  SceAudio_stub
  SceKernelThreadMgr_stub
  SceCtrl_stub
  SceDisplay_stub
  SceGxm_stub
  ScePower_stub
  m
  -Wl,--end-group
)

vita_create_self(agent_vita.self agent_vita UNSAFE)
vita_create_vpk(agent_vita.vpk ${VITA_TITLEID} agent_vita.self
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
)
