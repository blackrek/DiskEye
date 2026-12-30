// Compare one level at a time. An unchanged subdirectory carries its original subtree.
struct Addition{parent:u32,kind:u16,key:Identity,record:Vec<u8>}
impl Tree{
    fn identity(&self,id:u32)->Identity{
        (self.get(id).key,self.high.get(&id).copied().unwrap_or(0))
    }
    fn bytes_name(&self,id:u32)->Vec<u8>{
        let (raw,compact)=self.raw_name(id);
        if compact{raw.into_iter().flat_map(|v|[v,0]).collect()}else{raw}
    }
    // Folders on the map for a set of changed paths. Each folder on the way is listed
    // once, however many paths pass through it. A path that is not on the map yet gives
    // its nearest known folder without the branch mark: reading that folder finds the
    // new entries, and new folders are read in full anyway.
    fn find_dirs(&self,paths:HashMap<Vec<u8>,bool>)->Vec<(u32,bool)>{
        #[derive(Default)]
        struct Step{mark:Option<bool>,below:HashMap<String,Step>}
        let mut top=Step::default();
        for (raw,branch) in paths{
            let path=display(&raw);
            if path.contains('\u{fffd}'){continue}
            let names:Vec<&str>=if raw.is_empty(){vec![]}else{path.split(std::path::MAIN_SEPARATOR).collect()};
            if names.iter().any(|&name|name.is_empty()||name=="."||name==".."){continue}
            let mut at=&mut top;
            for name in names{at=at.below.entry(name.to_string()).or_default();}
            at.mark=Some(at.mark.unwrap_or(false)|branch);
        }
        let mut found=vec![];
        let mut open=vec![(0,top)];
        while let Some((id,mut step))=open.pop(){
            if let Some(branch)=step.mark{found.push((id,branch));}
            let mut i=self.get(id).child;
            while i!=0&&!step.below.is_empty(){
                let kind=self.kind(i);
                if kind!=0&&kind!=SHARED{
                    if let Some(next)=step.below.remove(&self.name(i)){
                        // Redirects, offline entries and other volumes are not traversed.
                        if kind==DIR{open.push((i,next));}
                    }
                }
                i=self.get(i).next;
            }
            if !step.below.is_empty()&&step.mark.is_none(){found.push((id,false));}
        }
        found
    }
    #[cfg(test)]
    fn find_dir(&self,raw:&[u8])->Option<u32>{
        self.find_dirs(HashMap::from([(raw.to_vec(),false)])).first().map(|found|found.0)
    }
    // Unlink many entries with one pass over the list of each folder.
    fn detach_all(&mut self,entries:Vec<(u32,Option<(u32,Vec<u8>)>)>)->bool{
        let mut folders:HashMap<u32,HashMap<u32,Option<(u32,Vec<u8>)>>>=HashMap::new();
        for (id,dest) in entries{folders.entry(self.get(id).parent).or_default().insert(id,dest);}
        for (folder,mut leaving) in folders{
            let mut prev=0;
            let mut at=self.get(folder).child;
            while at!=0&&!leaving.is_empty(){
                let next=self.get(at).next;
                match leaving.remove(&at){
                    // Already gone together with a folder above it.
                    Some(_) if self.kind(at)==REMOVED=>prev=at,
                    Some(dest)=>if !self.detach_at(at,prev,dest,true){return false},
                    None=>prev=at,
                }
                at=next;
            }
        }
        true
    }
    fn resize_entry(&mut self,id:u32,allocated:u64,length:u64)->Result<bool,()>{
        let shared=self.kind(id)==SHARED;
        if self.clones.meta.contains_key(&id){self.clones.dirty=true;}
        let first=self.get(id).child;
        let (owner,old)=if shared{
            if self.verify.pending.contains_key(&first){return Err(())}
            let group=&self.groups[&first];(group.owner,group.bytes)
        }else{(self.get(id).parent,self.get(id).size)};
        if old==allocated&&self.logical_size(id)==length{return Ok(false)}
        if self.raw_size(0).checked_sub(old).and_then(|v|v.checked_add(allocated)).is_none(){return Err(())}
        let links=if shared{self.groups[&first].links.clone()}else{vec![id]};
        let mut logical=self.logical;
        for &link in &links{logical=logical.checked_sub(self.logical_size(link)).ok_or(())?;}
        logical=logical.checked_add(length.checked_mul(links.len() as u64).ok_or(())?).ok_or(())?;
        self.adjust(owner,old,false);self.adjust(owner,allocated,true);
        self.logical=logical;
        for link in links{
            self.edit(link).size=allocated;
            if shared{self.updates.lengths.insert(link,length);}
            else{self.updates.lengths.remove(&link);self.record_length(link,length);}
        }
        if shared{
            let common=self.common.get_mut(&owner).unwrap();*common=*common-old+allocated;
            self.groups.get_mut(&first).unwrap().bytes=allocated;
        }
        Ok(true)
    }
    fn reconcile(&mut self,dirs:Vec<ReadDir>)->Result<(bool,Vec<u32>),()>{
        let mut missing:HashMap<(u16,Identity),Vec<u32>>=HashMap::new();
        let mut additions=vec![];
        let mut updates=vec![];
        let mut metadata=vec![];
        let normalize=|k|if k==SHARED{0}else{k};
        for d in dirs{
            let mut names=HashMap::new();
            let mut i=self.get(d.id).child;
            while i!=0{
                let raw=self.bytes_name(i);
                if !raw.is_empty()||matches!(self.kind(i),3|6){names.insert(raw,i);}
                i=self.get(i).next;
            }
            let mut buf=&d.data[..];
            while !buf.is_empty(){
                if buf.len()<40{return Err(())}
                let header=u32at(buf,36);
                let n=40+(header>>16)as usize;
                let raw=header as u16;let kind=raw&255;
                if n<=name_offset(buf)||n>buf.len()||(raw>7&&raw!=256&&raw as u32!=ONE_NAME){return Err(())}
                let key=(u64at(buf,16),u64at(buf,24));
                let name=&buf[name_offset(buf)..n];
                let old=names.get(name).copied();
                if let Some(id)=old.filter(|&id|normalize(self.kind(id))==kind&&(kind>2||self.identity(id)==key)){
                    names.remove(name);
                    if kind==0&&(raw==256||self.clones.meta.contains_key(&id)){metadata.push((id,Fork::read(buf)));}
                    if kind==0{
                        let allocated=u64at(buf,0).checked_add(self.named.get(&key).copied().unwrap_or(0)).ok_or(())?;
                        if self.get(id).size!=allocated||self.logical_size(id)!=u64at(buf,8){
                            updates.push((id,allocated,u64at(buf,8)));
                        }
                    }
                }else{
                    let mut record=buf[..n].to_vec();
                    record[32..36].copy_from_slice(&d.id.to_le_bytes());
                    additions.push(Addition{parent:d.id,kind,key,record});
                }
                buf=&buf[n..];
            }
            for id in names.into_values(){
                missing.entry((normalize(self.kind(id)),self.identity(id))).or_default().push(id);
            }
        }
        let mut modified=false;
        for (id,f) in metadata{modified|=self.set_fork(id,f);}
        for (id,size,length) in updates{modified|=self.resize_entry(id,size,length)?;}
        let mut insert=vec![];
        let mut moves=vec![];
        let mut kept=vec![];
        for a in additions{
            let pair=if a.kind<=2&&a.key!=(0,0){
                missing.get_mut(&(a.kind,a.key)).and_then(|v|v.pop())
            }else{None};
            let Some(id)=pair else{insert.push(a);continue};
            let name=a.record[name_offset(&a.record)..].to_vec();
            if self.get(id).parent==a.parent{
                if let Some(moved)=self.updates.moved.get_mut(&id){*moved=name.clone();}
                self.updates.renamed.insert(id,name);
            }else{moves.push((id,Some((a.parent,name))));}
            if a.kind==0{kept.push((id,a));}
            modified=true;
        }
        // Moves go first: an entry must leave a folder before that folder is removed.
        if !self.detach_all(moves){return Err(())}
        for (id,a) in kept{
            self.set_fork(id,Fork::read(&a.record));
            self.resize_entry(id,u64at(&a.record,0).checked_add(self.named.get(&a.key).copied().unwrap_or(0)).ok_or(())?,u64at(&a.record,8))?;
        }
        let gone:Vec<_>=missing.into_values().flatten().map(|id|(id,None)).collect();
        modified|=!gone.is_empty();
        if !self.detach_all(gone){return Err(())}
        let mut expand=vec![];
        for a in insert{
            if self.kind(a.parent)!=DIR{continue}
            let next=self.count;
            let mut record=a.record;
            if a.kind==0{
                let bytes=u64at(&record,0).checked_add(self.named.get(&a.key).copied().unwrap_or(0)).ok_or(())?;
                record[..8].copy_from_slice(&bytes.to_le_bytes());
            }
            if !self.apply(&record){return Err(())}
            if a.kind==DIR{expand.push(next);}
            if self.kind(next)==SHARED{
                let first=self.get(next).child;
                if self.verify.pending.contains_key(&first){
                    // A new hard name can be the only notification for a size change.
                    let size=u64at(&record,0);
                    self.confirm(first,Ok(size));
                    let length=u64at(&record,8);
                    let ids=self.groups[&first].links.clone();
                    for id in ids{
                        self.logical=self.logical.checked_sub(self.logical_size(id)).and_then(|n|n.checked_add(length)).ok_or(())?;
                        self.edit(id).size=size;self.updates.lengths.insert(id,length);
                    }
                }
            }
            modified=true;
        }
        Ok((modified,expand))
    }
}
