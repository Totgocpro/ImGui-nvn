#pragma once

#include "sys/mem_layout.hpp"
#include <common.hpp>

namespace exl::util::modules {

    inline uintptr_t GetSelfStart() { return GetSelfModuleInfo().m_Total.m_Start; }

    inline uintptr_t GetTargetOffset(uintptr_t offset) { return GetMainModuleInfo().m_Total.m_Start + offset; }

    inline uintptr_t GetTargetStart() { return GetTargetOffset(0); }

} // namespace exl::util::modules