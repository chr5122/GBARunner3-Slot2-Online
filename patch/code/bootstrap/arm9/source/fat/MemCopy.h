#pragma once
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline void mem_copy32(const void* src, void* dst, u32 byteCount)
{
    memcpy(dst, src, byteCount);
}

static inline void mem_copy16(const void* src, void* dst, u32 byteCount)
{
    memcpy(dst, src, byteCount);
}

#ifdef __cplusplus
}
#endif
