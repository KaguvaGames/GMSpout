cmake_minimum_required(VERSION 3.18)

# =============================================================================
# third_party/spout: the parts of the official Spout 2 SDK that GMSpout uses, unchanged (2.007.018, BSD 2-Clause,
# https://github.com/leadedge/Spout2): sender names, shared memory, the access mutex and the frame counter.
# To update: copy the same files of the new release over them and change GMSPOUT_SPOUT_VERSION in spout_backend.cpp.
# =============================================================================
set(TP_DIR "${CMAKE_CURRENT_LIST_DIR}")
add_library(ext_third_party INTERFACE)
set(SPOUT_DIR "${TP_DIR}/spout")
if(NOT EXISTS "${SPOUT_DIR}/SpoutSenderNames.cpp")
  message(FATAL_ERROR "[third_party] Spout sources not found. Searched: ${SPOUT_DIR}/SpoutSenderNames.cpp")
endif()
add_library(tp_spout OBJECT "${SPOUT_DIR}/SpoutSenderNames.cpp" "${SPOUT_DIR}/SpoutFrameCount.cpp"
            "${SPOUT_DIR}/SpoutSharedMemory.cpp" "${SPOUT_DIR}/SpoutUtils.cpp")
target_include_directories(tp_spout PUBLIC "${SPOUT_DIR}")
target_compile_definitions(tp_spout PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(tp_spout PRIVATE /W1 /wd4996)
target_sources(${EXT_MAIN_TARGET} PRIVATE $<TARGET_OBJECTS:tp_spout>)
target_include_directories(ext_third_party SYSTEM INTERFACE "${SPOUT_DIR}")
