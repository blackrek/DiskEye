// A completed, identity-checked operation is applied by the owner of the tree.
// Existing IDs and the name prefix chain remain valid for navigation and retries.
const REMOVED:u16=16;

#[derive(Default)]
struct Updates {
    version:u32,
    lengths:HashMap<u32,u64>,
    moved:HashMap<u32,Vec<u8>>,
    renamed:HashMap<u32,Vec<u8>>,
}
#[derive(Default)]
struct Removal {
    id:u32, serial:u32, lo:u64, hi:u64,
    occupied:u64, available:u64, destination:String,
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_removed(p:*const Session,id:u32,serial:u32,lo:u64,hi:u64,
    occupied:u64,available:u64,dest:*const u8,len:u32){
    let s=unsafe{&*p};
    let destination=if len==0{String::new()}else{
        String::from_utf8_lossy(unsafe{std::slice::from_raw_parts(dest,len as usize)}).into_owned()
    };
    *s.update.lock().unwrap()=Some(Removal{id,serial,lo,hi,occupied,available,destination});
    s.revision.fetch_add(1,Release);
    if let Some(t)=s.wake.get(){t.unpark();}
}
// The shell measured the disk of the map again.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_space(p:*const Session,occupied:u64,available:u64,reserve:u64){
    let s=unsafe{&*p};
    *s.space.lock().unwrap()=Some([occupied,available,reserve]);
    s.revision.fetch_add(1,Release);
    if let Some(t)=s.wake.get(){t.unpark();}
}
impl Tree{
    // The map of a folder has no balance of a disk and gets none.
    fn measured(&mut self,[occupied,available,reserve]:[u64;3]){
        if self.access.occupied|self.access.available==0{return}
        self.access.occupied=occupied;self.access.available=available;self.access.reserve=reserve;
    }
    // Ordinary files have no children. Reuse that word for lengths below 4 GiB.
    fn record_length(&mut self,id:u32,length:u64){
        self.edit(id).child=u32::try_from(length).unwrap_or(NONE);
        if length>=NONE as u64{self.updates.lengths.insert(id,length);}
    }
    fn logical_size(&self,id:u32)->u64{
        let v=self.get(id).child;
        if self.kind(id)==SHARED||v==NONE{self.updates.lengths[&id]}else{v as u64}
    }
    fn set_kind(&mut self,id:u32,k:u16){
        let at=self.get(id).offset as usize;
        self.text[id as usize/BLOCK][at+2]=k as u8;
    }
    fn live_parent(&self,mut id:u32)->u32{
        while id!=0&&self.kind(id)==REMOVED{id=self.get(id).parent}
        id
    }
    fn resolve_view(&self,id:u32)->u32{
        if id==ISSUES||category(id){return id}
        let base=id&!COMMON;
        if self.kind(base)==REMOVED{return self.live_parent(base)}
        if id&COMMON!=0&&self.size(id)==0{return base}
        id
    }
    fn in_bin(&self,mut id:u32)->bool{
        while id!=0{
            if self.updates.moved.contains_key(&id){return true}
            id=self.get(id).parent;
        }
        false
    }
    // Only place a recycled name in the map if its actual parent was scanned.
    fn destination(&self,path:&str)->Option<(u32,Vec<u8>)>{
        if path.is_empty(){return None}
        let rel=std::path::Path::new(path).strip_prefix(&self.label).ok()?;
        let name=rel.file_name()?.to_str()?;
        let mut p=0;
        for component in rel.parent()?.components(){
            let expected=component.as_os_str().to_str()?;
            let mut i=self.get(p).child;
            while i!=0&&(self.kind(i)!=DIR||self.name(i)!=expected){i=self.get(i).next}
            if i==0{return None}
            p=i;
        }
        let mut child=self.get(p).child;
        while child!=0{
            if (matches!(self.kind(child),3|6)&&self.name(child).is_empty())||self.name(child)==name{return None}
            child=self.get(child).next;
        }
        #[cfg(windows)]
        let raw=name.encode_utf16().flat_map(u16::to_le_bytes).collect();
        #[cfg(not(windows))]
        let raw=name.as_bytes().to_vec();
        Some((p,raw))
    }
    fn apply_removal(&mut self,r:&Removal)->bool{
        let id=r.id;
        if id==0||id>=self.count||!matches!(self.kind(id),0|DIR|2|SHARED)||
           (r.lo|r.hi)==0||self.get(id).key!=r.lo||self.high.get(&id).copied().unwrap_or(0)!=r.hi||
           self.in_bin(id){return false}
        let dest=self.destination(&r.destination).filter(|(p,_)|!self.under(*p,id));
        if !self.detach(id,dest,false){return false}
        self.access.status=0;
        if (self.access.occupied|self.access.available)!=0&&(r.occupied|r.available)!=0{
            self.access.occupied=r.occupied;self.access.available=r.available;
        }
        true
    }
    fn detach(&mut self,id:u32,dest:Option<(u32,Vec<u8>)>,external:bool)->bool{
        let mut prev=0;
        let mut at=self.get(self.get(id).parent).child;
        while at!=id{
            if at==0{return false}
            prev=at;at=self.get(at).next;
        }
        self.detach_at(id,prev,dest,external)
    }
    // `prev` stands before `id` in the list of its folder, 0 when `id` is the first.
    fn detach_at(&mut self,id:u32,prev:u32,dest:Option<(u32,Vec<u8>)>,external:bool)->bool{
        let parent=self.get(id).parent;
        if id==0||dest.as_ref().is_some_and(|(p,_)|self.under(*p,id)){return false}
        let mut touched=std::collections::HashSet::new();
        let mut nodes=vec![id];
        let mut cursor=0;
        while cursor<nodes.len(){
            let i=nodes[cursor];cursor+=1;
            if self.clones.meta.contains_key(&i){self.clones.dirty=true;}
            match self.kind(i){
                DIR=>{
                    let mut child=self.get(i).child;
                    while child!=0{nodes.push(child);child=self.get(child).next;}
                }
                SHARED=>{
                    let first=self.get(i).child;
                    if self.verify.pending.contains_key(&first){return false}
                    touched.insert(first);
                }
                0|2..=7=>{},
                _=>return false,
            }
        }
        // Remove each affected shared allocation once, even if many names disappear.
        for first in &touched{
            let g=&self.groups[first];
            *self.common.get_mut(&g.owner).unwrap()-=g.bytes;
            self.adjust(g.owner,g.bytes,false);
        }
        let next=self.get(id).next;
        if prev==0{self.edit(parent).child=next}else{self.edit(prev).next=next}
        let bytes=self.raw_size(id);
        self.adjust(parent,bytes,false);
        let misses=self.missed.get(&id).copied().unwrap_or(0)+u32::from((2..=7).contains(&self.kind(id)));
        for _ in 0..misses{self.mark_issue(parent,false);}
        if let Some((bin,name))=dest{
            self.updates.moved.remove(&id);self.updates.renamed.remove(&id);
            if external{self.updates.renamed.insert(id,name);}else{self.updates.moved.insert(id,name);}
            let next=self.get(bin).child;
            let entry=self.edit(id);entry.parent=bin;entry.next=next;
            self.edit(bin).child=id;
            self.adjust(bin,bytes,true);
            for _ in 0..misses{self.mark_issue(bin,true);}
        }else{
            for i in nodes{
                match self.kind(i){
                    DIR=>{self.folders-=1;self.missed.remove(&i);},
                    0|SHARED=>{
                        if self.kind(i)==0{self.named.remove(&self.identity(i));self.replace_key(i,NONE);}
                        self.files-=1;
                        self.logical-=self.logical_size(i);
                        self.updates.lengths.remove(&i);
                        self.clones.meta.remove(&i);
                    }
                    k @ 2..=7=>{
                        if k==3{self.denied-=1;self.access.failed.remove(&i);}
                        self.issues[k as usize].retain(|&link|link!=i);
                    }
                    _=>unreachable!(),
                }
                if !touched.contains(&i){self.high.remove(&i);}
                self.updates.renamed.remove(&i);self.updates.moved.remove(&i);
                self.set_kind(i,REMOVED);
            }
        }
        for first in touched{
            let mut g=self.groups.remove(&first).unwrap();
            self.repeats-=g.links.len() as u32-1;
            g.links.retain(|&i|self.kind(i)!=REMOVED);
            if self.kind(first)==REMOVED{
                if g.links.is_empty(){self.named.remove(&self.identity(first));}
                self.replace_key(first,g.links.first().copied().unwrap_or(NONE));
                self.high.remove(&first);
            }
            if g.links.is_empty(){continue}
            let key=g.links[0];
            g.owner=g.links.iter().skip(1).fold(self.get(key).parent,|a,&i|self.lca(a,self.get(i).parent));
            if g.links.len()==1{
                let length=self.updates.lengths.remove(&key).unwrap();
                self.set_kind(key,0);
                self.edit(key).size=g.bytes;
                self.record_length(key,length);
            }else{
                self.repeats+=g.links.len() as u32-1;
                for &i in &g.links{self.edit(i).child=key}
                *self.common.entry(g.owner).or_default()+=g.bytes;
            }
            self.adjust(g.owner,g.bytes,true);
            if g.links.len()>1{self.groups.insert(key,g);}
        }
        true
    }
}
