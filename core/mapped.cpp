#include <sys/mman.h>
#include <cstdlib>
extern "C" void* map_block(size_t n){
    void* p=mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_ANON|MAP_PRIVATE,-1,0);
    return p==MAP_FAILED?nullptr:p;
}
extern "C" void free_block(void* p,size_t n){
    if(munmap(p,n)!=0)std::abort();
}
