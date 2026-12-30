// APFS identifies a shared data fork separately from the file identity.
// Keep the inode tree intact for updates. Apply only the confirmed overlap
// to the display, including the common sector at the lowest common ancestor.
#[derive(Clone,Copy,PartialEq,Eq,Default)]
struct Fork {clone:u64,data:u64,refs:u32,flags:u32}
impl Fork{
    fn read(p:&[u8])->Option<Self>{
        if u32at(p,36) as u16!=256{return None}
        Some(Self{clone:u64at(p,40),data:u64at(p,48),refs:u32at(p,56),flags:u32at(p,60)})
    }
}
fn name_offset(p:&[u8])->usize{if u32at(p,36) as u16==256{64}else{40}}
#[derive(Default)]
struct Clones {
    meta:HashMap<u32,Fork>,dirty:bool,incomplete:bool,
    minus:HashMap<u32,u64>,plus:HashMap<u32,u64>,
    streams:HashMap<u32,Group>, // representative ID -> shared data and names
    shared:HashMap<u32,u32>, // row ID -> representative
    saved:u64,possible:u32,
}
impl Tree{
    fn set_fork(&mut self,id:u32,f:Option<Fork>)->bool{
        if f.is_some_and(|v|v.flags==2){self.clones.incomplete=true;}
        if self.clones.meta.is_empty()&&f.is_none(){return false}
        let f=f.filter(|v|v.flags==1);
        if self.clones.meta.get(&id).copied()==f{return false}
        if let Some(f)=f{self.clones.meta.insert(id,f);}else{self.clones.meta.remove(&id);}
        self.clones.dirty=true;true
    }
    fn project(&mut self){
        if !self.clones.dirty{return}
        let mut c=std::mem::take(&mut self.clones);
        c.dirty=false;c.saved=0;c.possible=0;
        c.minus.clear();c.plus.clear();c.streams.clear();c.shared.clear();
        let mut all=Vec::with_capacity(c.meta.len());
        for (&id,f) in &c.meta{
            if f.refs>1&&f.clone!=0&&f.data!=0{all.push((f.clone,id));}
            else{c.possible+=1;}
        }
        all.sort_unstable();
        for slice in all.chunk_by(|a,b|a.0==b.0){
            if slice.len()<2{c.possible+=1;continue}
            let rep=slice[0].1;
            let f=c.meta[&rep];
            let mut files=vec![];
            let mut names=vec![];
            let mut good=true;
            for &(_,id) in slice{
                if c.meta[&id]!=f||self.get(id).size<f.data||self.identity(id)==(0,0){
                    good=false;break
                }
                names.push(id);
                if self.kind(id)==SHARED{
                    let first=self.get(id).child;
                    let g=&self.groups[&first];
                    if self.verify.pending.contains_key(&first)||g.bytes<f.data||
                       !g.links.iter().all(|j|c.meta.get(j)==Some(&f)){good=false;break}
                    if first==id{files.push((first,g.owner,true));}
                }else{files.push((id,self.get(id).parent,false));}
            }
            if !good||files.len()<2||files.len()>f.refs as usize{c.possible+=1;continue}
            let owner=files.iter().skip(1).fold(files[0].1,|a,v|self.lca(a,v.1));
            for &(id,p,hard) in &files{
                let leaf=if hard{COMMON|p}else{id};
                *c.minus.entry(leaf).or_default()+=f.data;
                let mut at=p;
                while at!=owner{
                    *c.minus.entry(at).or_default()+=f.data;
                    at=self.get(at).parent;
                }
            }
            let duplicate=f.data*(files.len() as u64-1);
            c.saved+=duplicate;
            let mut at=owner;
            loop{
                *c.minus.entry(at).or_default()+=duplicate;
                if at==0{break}at=self.get(at).parent;
            }
            *c.plus.entry(owner).or_default()+=f.data;
            for &id in &names{c.shared.insert(id,rep);}
            c.streams.insert(rep,Group{owner,bytes:f.data,links:names});
        }
        self.clones=c;
    }
    fn hard_display(&self,id:u32)->u64{
        let bytes=self.groups[&id].bytes;
        if self.clones.shared.contains_key(&id){bytes-self.clones.meta[&id].data}else{bytes}
    }
    fn common_item(&self,id:u32)->u64{
        if id&COMMON!=0{self.clones.streams[&(id&!COMMON)].bytes}else{self.hard_display(id)}
    }
}
