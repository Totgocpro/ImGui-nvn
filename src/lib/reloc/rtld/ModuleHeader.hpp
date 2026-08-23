#pragma once

#include <stdint.h>

const uint32_t MOD0_MAGIC = 0x30444F4D;

namespace rtld {
    struct ModuleHeader {
        uint32_t magic;
        uint32_t dynamic_offset;
        uint32_t bss_start_offset;
        uint32_t bss_end_offset;
        uint32_t unwind_start_offset;
        uint32_t unwind_end_offset;
        uint32_t module_object_offset;
        // New fields for newer rtld version
        uint32_t data_offset;
        uint32_t initialized_offset;
        uint32_t module_name_start_offset;
        uint32_t module_name_end_offset;
        uint32_t gnu_build_id_start_offset;
        uint32_t gnu_build_id_end_offset;
    };
} // namespace rtld