#pragma once

/** Counts what its thread allocates while it exists. It works on macOS only, and only one
 *  can exist at a time.
 */
class ScopedAllocationCounter
{
public:
    ScopedAllocationCounter();
    ~ScopedAllocationCounter();

    int getNumAllocations() const;
};
