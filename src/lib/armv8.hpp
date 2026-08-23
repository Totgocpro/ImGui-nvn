#pragma once

#include "armv8/register.hpp"
#include "util/math/bitset.hpp"
#include <common.hpp>

namespace exl::armv8 {

    using InstType = uint;

    template <InstType... Args>
    using InstMask = util::Mask<InstType, Args...>;

    using InstBitSet = util::BitSet<InstType>;
} // namespace exl::armv8

#include "armv8/instructions.hpp"