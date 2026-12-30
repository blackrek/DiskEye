use std::alloc::{GlobalAlloc,Layout,System};
unsafe extern "C" {
    fn map_block(n:usize)->*mut u8;
    fn free_block(p:*mut u8,n:usize);
}
struct Mapped;
fn large(layout:Layout)->bool {layout.size()>=1048576 && layout.align()<=4096}
// macOS-only probe. Large buffers receive zeroed, page-aligned anonymous
// mappings. The original allocation layout determines the matching release.
unsafe impl GlobalAlloc for Mapped {
    unsafe fn alloc(&self,layout:Layout)->*mut u8 {
        if large(layout) {unsafe{map_block(layout.size())}}
        else {unsafe{System.alloc(layout)}}
    }
    unsafe fn dealloc(&self,p:*mut u8,layout:Layout) {
        if large(layout) {unsafe{free_block(p,layout.size())}}
        else {unsafe{System.dealloc(p,layout)}}
    }
}
#[global_allocator]
static ALLOC:Mapped=Mapped;
