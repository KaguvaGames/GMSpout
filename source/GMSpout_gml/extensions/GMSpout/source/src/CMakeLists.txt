set(SRC_DIR ${CMAKE_CURRENT_LIST_DIR})

# =============================================================================
# Sources
#  - native/GMSpout_native.cpp: the API (handles, checks, settings, callbacks)
#  - native/spout_backend.cpp: Spout (third_party/spout) and the watcher thread
#  - native/vs_d3d11.cpp: the game's Direct3D 11 device and the one draw call that copies a picture;
#    vs_blit.h is its shader, compiled by tools/windows/shaders.ps1 from vs_blit.hlsl
# =============================================================================
set(TARGET_SRCS "${SRC_DIR}/native/GMSpout_native.cpp")

if(NOT WIN32)
  message(FATAL_ERROR "GMSpout is Windows only (Spout shares Direct3D textures). On macOS use GMSyphon.")
endif()
list(APPEND TARGET_SRCS "${SRC_DIR}/native/spout_backend.cpp" "${SRC_DIR}/native/vs_d3d11.cpp")
target_link_libraries(${PROJECT_NAME} PRIVATE d3d11 dxgi)

target_sources(${PROJECT_NAME} PRIVATE ${TARGET_SRCS})
target_include_directories(${PROJECT_NAME} PRIVATE "${SRC_DIR}" "${SRC_DIR}/native")
