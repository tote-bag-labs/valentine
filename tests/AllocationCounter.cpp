#include "AllocationCounter.h"

#if defined(__APPLE__)

    #include <atomic>
    #include <cstdint>
    #include <pthread.h>

// The system calls this function, if there is one, for each use of malloc and free. It sees
// the memory of JUCE's buffers, which do not use operator new.
using MallocLogger = void (std::uint32_t type,
                           std::uintptr_t,
                           std::uintptr_t,
                           std::uintptr_t,
                           std::uintptr_t,
                           std::uint32_t);
extern "C" MallocLogger* malloc_logger;

static std::atomic<pthread_t> countedThread {nullptr};
static std::atomic<int> numAllocations {0};

static void countAllocation (std::uint32_t type,
                             std::uintptr_t,
                             std::uintptr_t,
                             std::uintptr_t,
                             std::uintptr_t,
                             std::uint32_t)
{
    constexpr std::uint32_t allocationFlag = 2;

    if ((type & allocationFlag) != 0 && pthread_self() == countedThread)
    {
        ++numAllocations;
    }
}

ScopedAllocationCounter::ScopedAllocationCounter()
{
    countedThread = pthread_self();
    numAllocations = 0;
    malloc_logger = countAllocation;
}

ScopedAllocationCounter::~ScopedAllocationCounter()
{
    malloc_logger = nullptr;
}

int ScopedAllocationCounter::getNumAllocations() const
{
    return numAllocations;
}

#endif
