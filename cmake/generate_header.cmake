# cmake/generate_header.cmake
# Converts a binary file into a C header (array `imgui_shader_bin`)
# Usage: cmake -DINPUT_FILE=shaders/imgui.bin -DOUTPUT_FILE=generated/imgui_shader_bin.h -P cmake/generate_header.cmake

if(NOT DEFINED INPUT_FILE)
    message(FATAL_ERROR "INPUT_FILE is not defined")
endif()
if(NOT DEFINED OUTPUT_FILE)
    message(FATAL_ERROR "OUTPUT_FILE is not defined")
endif()

file(READ "${INPUT_FILE}" BINARY_HEX HEX)
string(LENGTH "${BINARY_HEX}" HEX_LENGTH)
math(EXPR NUM_BYTES "${HEX_LENGTH} / 2")

# Write the header
file(WRITE "${OUTPUT_FILE}" "// Auto-generated from ${INPUT_FILE}\n#pragma once\n\nstatic const unsigned char imgui_shader_bin[] = {\n")

set(COUNTER 0)
set(OFFSET 0)
while(OFFSET LESS NUM_BYTES)
    math(EXPR HEX_POS "${OFFSET} * 2")
    string(SUBSTRING "${BINARY_HEX}" ${HEX_POS} 2 BYTE_HEX)
    file(APPEND "${OUTPUT_FILE}" "0x${BYTE_HEX},")
    math(EXPR COUNTER "${COUNTER} + 1")

    if(COUNTER EQUAL 12)
        file(APPEND "${OUTPUT_FILE}" "\n")
        set(COUNTER 0)
    else()
        file(APPEND "${OUTPUT_FILE}" " ")
    endif()

    math(EXPR OFFSET "${OFFSET} + 1")
endwhile()

file(APPEND "${OUTPUT_FILE}" "\n};\nstatic const size_t imgui_shader_bin_size = sizeof(imgui_shader_bin);\n")
