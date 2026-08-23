#include "helpers/memoryHelper.h"

// Need a function to act as the default value
inline void catch_all() {}

static void* (*Malloc)(size_t) = reinterpret_cast<void* (*)(size_t)>(catch_all);
static void (*Free)(void*) = reinterpret_cast<void (*)(void*)>(catch_all);
static void* (*Realloc)(void*, size_t) = reinterpret_cast<void* (*)(void*, size_t)>(catch_all);
static void* (*AlignedAlloc)(size_t, size_t) = reinterpret_cast<void* (*)(size_t, size_t)>(catch_all);
static void* (*RealMemset)(void*, int, size_t) = nullptr;
static void* (*RealMemcpy)(void*, const void*, size_t) = nullptr;

void Mem::Init() {
    uintptr_t mallocFn;
    uintptr_t alignedAllocFn;
    uintptr_t reallocFn;
    uintptr_t freeFn;
    uintptr_t memsetFn;
    uintptr_t memcpyFn;

    nn::ro::LookupSymbol(&mallocFn, "malloc");
    nn::ro::LookupSymbol(&alignedAllocFn, "aligned_alloc");
    nn::ro::LookupSymbol(&freeFn, "free");
    nn::ro::LookupSymbol(&reallocFn, "realloc");
    nn::ro::LookupSymbol(&memsetFn, "memset");
    nn::ro::LookupSymbol(&memcpyFn, "memcpy");

    Malloc = reinterpret_cast<void* (*)(size_t)>(mallocFn);
    AlignedAlloc = reinterpret_cast<void* (*)(size_t, size_t)>(alignedAllocFn);
    Free = reinterpret_cast<void (*)(void*)>(freeFn);
    Realloc = reinterpret_cast<void* (*)(void*, size_t)>(reallocFn);
    RealMemset = reinterpret_cast<void* (*)(void*, int, size_t)>(memsetFn);
    RealMemcpy = reinterpret_cast<void* (*)(void*, const void*, size_t)>(memcpyFn);

    Logger::log("Mem initialized\n");
}

void* Mem::Allocate(size_t size) { return (Malloc)(size); }

void* Mem::AllocateAlign(size_t align, size_t size) { return (AlignedAlloc)(align, size); }

void Mem::Deallocate(void* ptr) { (Free)(ptr); }

void* Mem::Reallocate(void* ptr, size_t new_size) { return (Realloc)(ptr, new_size); }

void* Mem::Set(void* dest, int ch, size_t count) { return (RealMemset)(dest, ch, count); }

void* Mem::Copy(void* dest, const void* src, size_t count) { return (RealMemcpy)(dest, src, count); }