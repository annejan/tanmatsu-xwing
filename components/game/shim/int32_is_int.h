// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Forced in front of every file that sees an engine header (-include).
//
// The engine takes int32_t for int: it gives comparators that return s32 to
// qsort() and mixes s32 and int in min() and max(). On riscv32-esp-elf
// int32_t is long. This makes it int. The names of C++ functions change with
// it (f(s32) is "i" and not "l"), so no file may be left out, and what other
// components call must be extern "C".
#pragma once
#undef __INT32_TYPE__
#define __INT32_TYPE__ int
#undef __UINT32_TYPE__
#define __UINT32_TYPE__ unsigned int
#undef __INT_LEAST32_TYPE__
#define __INT_LEAST32_TYPE__ int
#undef __UINT_LEAST32_TYPE__
#define __UINT_LEAST32_TYPE__ unsigned int
