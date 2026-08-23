cmake_minimum_required(VERSION 3.21)

# ============================================================
# Project / target name (change this single variable to rename)
# ============================================================
set(TARGET_NAME subsdk9)

project(${TARGET_NAME} CXX C ASM)

## Error if not using switch toolchain file
if(NOT SWITCH)
  message(FATAL_ERROR "Not targeting switch, make sure to specify -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain.cmake")
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 23)

if(LOGGER_IP)
  add_compile_definitions(LOGGER_IP="${LOGGER_IP}")
endif()

## Title Id
set(TITLE_ID 0100C2500FC20000)
set(CONFIG_TITLE_ID 0x${TITLE_ID})
add_compile_definitions(EXL_PROGRAM_ID=${CONFIG_TITLE_ID} IMGUI_USER_CONFIG="imgui_backend/nvn_imgui_config.h")

# Use variables for configuration / linker files
set(TARGET_JSON_TEMPLATE ${CMAKE_CURRENT_SOURCE_DIR}/module/${TARGET_NAME}.json.template)
set(TARGET_LD_PATH ${CMAKE_CURRENT_SOURCE_DIR}/module/${TARGET_NAME}.ld)
set(TARGET_SPECS_TEMPLATE ${CMAKE_CURRENT_SOURCE_DIR}/module/${TARGET_NAME}.specs.template)

configure_file(${TARGET_JSON_TEMPLATE} ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.json)

# ============================================================
# FetchContent for ImGui
# ============================================================
include(FetchContent)
FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG f1cc2ae15
)
FetchContent_MakeAvailable(imgui)

## Project sources
include_directories(${PROJECT_SOURCE_DIR}/src/lib)
include_directories(${PROJECT_SOURCE_DIR}/src/nvn)
include_directories(${PROJECT_SOURCE_DIR}/src/nn)
include_directories(${PROJECT_SOURCE_DIR}/src/program)
include_directories(${PROJECT_SOURCE_DIR}/src)
include_directories(${imgui_SOURCE_DIR})

file(GLOB_RECURSE SOURCES_ASM ${PROJECT_SOURCE_DIR}/src/*.s)
file(GLOB_RECURSE SOURCES_H ${PROJECT_SOURCE_DIR}/src/*.h ${PROJECT_SOURCE_DIR}/src/*.hpp)
file(GLOB_RECURSE SOURCES_CXX ${PROJECT_SOURCE_DIR}/src/*.cpp ${PROJECT_SOURCE_DIR}/src/*.c)
file(GLOB IMGUI_SOURCES ${imgui_SOURCE_DIR}/*.cpp)
file(GLOB_RECURSE LOCAL_LIBRARIES ${PROJECT_SOURCE_DIR}/libs/*.a)

## Include nx tools
include(${CMAKE_SOURCE_DIR}/cmake/SwitchTools.cmake)

# ============================================================
# Generate header from shaders/imgui.bin
# ============================================================
set(SHADER_BIN ${PROJECT_SOURCE_DIR}/shaders/imgui.bin)
set(GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
set(GENERATED_SHADER_HEADER ${GENERATED_DIR}/imgui_shader_bin.h)

add_custom_command(
  OUTPUT ${GENERATED_SHADER_HEADER}
  COMMAND ${CMAKE_COMMAND}
  -DINPUT_FILE=${SHADER_BIN}
  -DOUTPUT_FILE=${GENERATED_SHADER_HEADER}
  -P ${PROJECT_SOURCE_DIR}/cmake/generate_header.cmake
  DEPENDS ${SHADER_BIN}
  WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
  COMMENT "Generating header from ${SHADER_BIN}"
  VERBATIM
)

add_custom_target(generate_shader_header DEPENDS ${GENERATED_SHADER_HEADER})

# Add the generated directory to include path
include_directories(${GENERATED_DIR})

# ============================================================
# Main target
# ============================================================
set(CMAKE_EXECUTABLE_SUFFIX ".elf")
add_executable(${TARGET_NAME} ${SOURCES_ASM} ${SOURCES_C} ${SOURCES_H} ${SOURCES_CXX} ${IMGUI_SOURCES})
add_compile_definitions(EXL_LOAD_KIND=Module EXL_LOAD_KIND_ENUM=EXL_LOAD_KIND_MODULE)
target_compile_options(${TARGET_NAME} PRIVATE
  $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics> # Added this because for no reason ImGui::ShowDemoWindow() will block the thread (in imgui 1.91.6)
)
target_link_libraries(${TARGET_NAME} ${LOCAL_LIBRARIES})

# Ensure the generated header is ready before compilation
add_dependencies(${TARGET_NAME} generate_shader_header)

## Prepare linker script
set(SUBSDK_LD_PATH ${CMAKE_CURRENT_SOURCE_DIR}/module/${TARGET_NAME}.ld)
execute_process(COMMAND uname OUTPUT_VARIABLE uname)
if(uname MATCHES "^MINGW")
  string(REGEX REPLACE "^/([a-zA-Z])/" "\\1:/" SUBSDK_LD_PATH "${SUBSDK_LD_PATH}")
endif()
configure_file(${TARGET_SPECS_TEMPLATE} ${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.specs)

## Build nso & generate npdm
add_nso_target_subsdk(${TARGET_NAME})
set_target_properties(${TARGET_NAME} PROPERTIES CONFIG_JSON "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.json")
__generate_npdm(${TARGET_NAME})
set_target_properties(${TARGET_NAME} PROPERTIES LINK_FLAGS "-specs ${CMAKE_BINARY_DIR}/${TARGET_NAME}.specs -g3 ${ARCH} -nostartfiles")

add_custom_target(${TARGET_NAME}_meta DEPENDS create_npdm ${TARGET_NAME}_nso)

if(FTP_IP)
  ## Upload to target switch
  add_custom_command(TARGET ${TARGET_NAME}_meta POST_BUILD
    COMMAND ncftpput -u crafty -p boss -P 5000 -m ${FTP_IP} /atmosphere/contents/${TITLE_ID}/exefs ${CMAKE_BINARY_DIR}/main.npdm ${CMAKE_BINARY_DIR}/${TARGET_NAME}
  )
endif()

if(RYU_PATH)
  add_custom_command(TARGET ${TARGET_NAME}_meta POST_BUILD
    COMMAND cp ${CMAKE_BINARY_DIR}/main.npdm ${RYU_PATH}/mods/contents/${TITLE_ID}/mods/exefs/main.npdm
  )
  add_custom_command(TARGET ${TARGET_NAME}_meta POST_BUILD
    COMMAND cp ${CMAKE_BINARY_DIR}/${TARGET_NAME} ${RYU_PATH}/mods/contents/${TITLE_ID}/mods/exefs/${TARGET_NAME}
  )
endif()
