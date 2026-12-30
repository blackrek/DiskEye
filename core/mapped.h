#pragma once
#include <new>
#include <cstddef>
#include <limits>
extern "C" void* map_block(size_t);
extern "C" void free_block(void*,size_t);

// Alternate allocator for the three vectors in the macOS experiment only.
template<class T> struct Mapped {
    using value_type=T;
    static_assert(alignof(T)<=4096);
    Mapped()=default;
    template<class U> Mapped(const Mapped<U>&) noexcept {}
    T* allocate(size_t n){
        if(n>std::numeric_limits<size_t>::max()/sizeof(T))throw std::bad_alloc();
        auto p=map_block(n*sizeof(T));
        if(!p)throw std::bad_alloc();
        return static_cast<T*>(p);
    }
    void deallocate(T* p,size_t n)noexcept{free_block(p,n*sizeof(T));}
    bool operator==(const Mapped&)const noexcept{return true;}
};
