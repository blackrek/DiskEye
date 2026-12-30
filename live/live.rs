#![deny(unsafe_op_in_unsafe_fn)]
#[cfg(target_os="macos")]
#[path="../core/mapped.rs"]
mod mapped;

use std::{collections::HashMap,io::{Read,Write},process::{Command,Stdio},sync::{Arc, Mutex,atomic::{AtomicBool,AtomicU32, Ordering::*},mpsc},thread,time::{Instant,Duration}};
static PID:AtomicU32=AtomicU32::new(0);
static WORKERS:AtomicU32=AtomicU32::new(0);
static LOW:AtomicBool=AtomicBool::new(false);
// Reduced load: scans started from now on read with one thread.
#[unsafe(no_mangle)]
pub extern "C" fn live_load(low:u32){LOW.store(low!=0,Relaxed)}
#[unsafe(no_mangle)]
pub extern "C" fn live_pid()->u32{PID.load(Relaxed)}
#[unsafe(no_mangle)]
pub extern "C" fn live_workers()->u32{WORKERS.load(Relaxed)}
const NONE:u32=u32::MAX;
const COMMON:u32=0x80000000;
const ISSUES:u32=0xfffffffe;
const FILTER:u32=0xffffffc0;
fn category(id:u32)->bool{(FILTER+2..=FILTER+8).contains(&id)}
include!("allocation.rs");
include!("detail.rs");
include!("verify.rs");
include!("retry.rs");
include!("update.rs");
include!("watch.rs");
const LIMIT:usize=65536;
const BLOCK:usize=32768;
const SLOTS:usize=1<<22;
const DIR:u16=1;
// The mark of a file that cannot have a second name, beside its kind in a packet of the reader.
const ONE_NAME:u32=512;
const SHARED:u16=8;
const GROUP:u16=9;
// The level of a row tells what it is: 0 is a line of the list, 1 to RINGS a sector of that ring of the map,
// then the full path of a line, the folder that owns shared data, and a step of the path to the open folder.
const RINGS:u32=6;
const PATH_ROW:u32=16;
const OWNER_ROW:u32=17;
const TRAIL_ROW:u32=18;

struct Node {size:u64,key:u64,parent:u32,next:u32,child:u32,offset:u32}
struct Group {owner:u32,bytes:u64,links:Vec<u32>}
struct Tree {
    nodes:Vec<Vec<Node>>, text:Vec<Vec<u8>>, count:u32, index:Vec<u32>, high:HashMap<u32,u64>,overflow:HashMap<(u64,u64),u32>,
    watch:WatchInfo,clones:Clones,detail:DetailInfo,named:HashMap<Identity,u64>,
    updates:Updates,
    groups:HashMap<u32,Group>, common:HashMap<u32,u64>, issues:[Vec<u32>;8], missed:HashMap<u32,u32>, verify:Verification,access:Access,
    files:u32, folders:u32, logical:u64, repeats:u32, denied:u32, label:String, previous:Vec<u8>,
    // The last folder whose files were counted for the pointer: its number, the count and the time.
    spotted:std::cell::Cell<(u32,u32,Option<Instant>)>,
}
#[repr(C)]
#[derive(Clone,Copy,Default)]
pub struct Row {size:u64,a:f64,b:f64,id:u32,kind:u32,level:u32,pos:u32,len:u32,extra:u32,lo:u64,hi:u64,missed:u32,branch:u32}
#[repr(C)]
#[derive(Default)]
pub struct Info {total:u64,logical:u64,size:u64,files:u32,folders:u32,errors:u32,denied:u32,links:u32,repeats:u32,root:u32,parent:u32,page:u32,count:u32,state:u32,pid:u32,version:u32,
    checking:u32,checked:u32,uncertain:u32,by_kind:[u32;8],replay:[u32;3],added:u64,old_min:u64,retry:u32,recovered:u32,occupied:u64,available:u64,device:u64,source:u64,watch:WatchInfo,seeking:u32,clone_bytes:u64,clone_groups:u32,partial:u32,file_length:u64,clone_detail:u64,detail:DetailInfo,reserve:u64,snapshots:u64,retry_before:u64,retry_after:u64,retry_count:u32,new_denied:u32,
    // The folder under the pointer, the files in it with everything below, and the entries in it that could not be read.
    // Then the number of rings the frame was built for.
    spot:u32,spot_files:u32,spot_blocked:u32,rings:u32,#[cfg(windows)] system:[u64;4]}
const _: () = assert!(std::mem::size_of::<Info>() == if cfg!(windows){368}else{336});
#[derive(Default)]
struct Frame {requested:u32,info:Info,rows:Vec<Row>,text:Vec<u8>}
impl Frame{
    fn add(&mut self,mut row:Row,label:&str){
        row.pos=self.text.len() as u32;row.len=label.len() as u32;
        self.text.extend_from_slice(label.as_bytes());self.rows.push(row);
    }
}
fn display(buf:&[u8])->String {
    #[cfg(windows)]
    {String::from_utf16_lossy(&buf.chunks_exact(2).map(|b|u16::from_le_bytes([b[0],b[1]])).collect::<Vec<_>>())}
    #[cfg(not(windows))]
    {String::from_utf8_lossy(buf).into_owned()}
}
fn u32at(p:&[u8],i:usize)->u32{u32::from_le_bytes(p[i..i+4].try_into().unwrap())}
fn u64at(p:&[u8],i:usize)->u64{u64::from_le_bytes(p[i..i+8].try_into().unwrap())}
impl Tree{
    fn new(label:String)->Self{
        let mut t=Self{nodes:vec![],text:vec![],count:0,index:vec![0;SLOTS],high:HashMap::new(),overflow:HashMap::new(),
            watch:WatchInfo::default(),clones:Clones::default(),detail:Default::default(),named:HashMap::new(),updates:Updates::default(),groups:HashMap::new(),common:HashMap::new(),issues:Default::default(),missed:HashMap::new(),verify:Default::default(),access:Default::default(),files:0,folders:0,
            logical:0,repeats:0,denied:0,label,previous:Vec::new(),spotted:Default::default()};
        t.insert(Node{size:0,key:0,parent:0,next:0,child:0,offset:0},DIR,&[]);t
    }
    fn insert(&mut self,mut e:Node,kind:u16,name:&[u8])->u32{
        let i=self.count;self.count+=1;
        if i as usize%BLOCK==0{
            // On Mac shrinking copies the mapped names into the retained malloc heap.
            #[cfg(windows)]
            if let Some(old)=self.text.last_mut(){old.shrink_to_fit();}
            self.nodes.push(Vec::with_capacity(BLOCK));self.text.push(Vec::with_capacity(1048576));
        }
        #[cfg(windows)]
        let mut short=[0u8;2048];
        #[cfg(windows)]
        let (name,compact)=if name.chunks_exact(2).all(|p|p[1]==0&&p[0]<128){
            for (j,x) in name.chunks_exact(2).enumerate(){short[j]=x[0];}
            (&short[..name.len()/2],0x8000u16)
        }else{(name,0u16)};
        #[cfg(not(windows))]
        let compact=0u16;
        let prefix=if i%8==0{0}else{self.previous.iter().zip(name).take(255).take_while(|(a,b)|a==b).count()};
        let bytes=self.text.last_mut().unwrap();
        e.offset=bytes.len() as u32;
        let tail=&name[prefix..];
        bytes.extend_from_slice(&(tail.len() as u16|compact).to_le_bytes());bytes.push(kind as u8);
        bytes.push(prefix as u8);bytes.extend_from_slice(tail);
        self.previous.clear();self.previous.extend_from_slice(name);
        self.nodes.last_mut().unwrap().push(e);i
    }
    fn get(&self,i:u32)->&Node{&self.nodes[i as usize/BLOCK][i as usize%BLOCK]}
    fn edit(&mut self,i:u32)->&mut Node{&mut self.nodes[i as usize/BLOCK][i as usize%BLOCK]}
    fn kind(&self,i:u32)->u16{
        if i&COMMON!=0 {return GROUP}
        self.text[i as usize/BLOCK][self.get(i).offset as usize+2] as u16
    }
    fn alias(&mut self,i:u32,first:u32){
        if self.kind(i)==0{
            let value=self.logical_size(i);
            self.updates.lengths.insert(i,value);
        }
        let pos=self.get(i).offset as usize;
        self.text[i as usize/BLOCK][pos+2]=SHARED as u8;
        let n=self.edit(i);n.child=first;
    }
    // Only files and folders have names. The reports, the shared files and the clones get theirs
    // in the window, in its language, by the kind and the number of the row.
    fn name(&self,i:u32)->String {
        if i==0{return self.label.clone()}
        if i&COMMON!=0{return String::new()}
        let (raw,compact)=self.raw_name(i);
        if compact{String::from_utf8_lossy(&raw).into_owned()}else{display(&raw)}
    }
    fn raw_name(&self,i:u32)->(Vec<u8>,bool){
        if let Some(name)=self.updates.moved.get(&i).or_else(||self.updates.renamed.get(&i)){return (name.clone(),false)}
        let mut raw=Vec::new();let mut compact=false;
        for at in (i&!7)..=i{
            let p=&self.text[at as usize/BLOCK][self.get(at).offset as usize..];
            let n=u16::from_le_bytes([p[0],p[1]]) as usize;
            compact=n&0x8000!=0;
            raw.truncate(p[3]as usize);raw.extend_from_slice(&p[4..4+(n&0x7fff)]);
        }
        (raw,compact)
    }
    fn path(&self,mut i:u32)->String{
        if i&COMMON!=0{return self.name(i)}
        let mut names=vec![];
        while i>0{let s=self.name(i);if !s.is_empty(){names.push(s)}i=self.get(i).parent;}
        let mut p=self.label.clone();
        for s in names.iter().rev(){if !p.ends_with(std::path::MAIN_SEPARATOR){p.push(std::path::MAIN_SEPARATOR)}p.push_str(s);}
        p
    }
    fn adjust(&mut self,mut id:u32,bytes:u64,add:bool){
        loop{let d=self.edit(id);if add{d.size+=bytes}else{d.size-=bytes}
            if id==0{break} id=d.parent;}
    }
    fn lca(&self,mut a:u32,mut b:u32)->u32{
        // After a move into the bin, a parent may have a larger ID.
        if !self.updates.moved.is_empty()||!self.updates.renamed.is_empty(){
            let depth=|mut x:u32|{let mut d=0;while x!=0{x=self.get(x).parent;d+=1}d};
            let (da,db)=(depth(a),depth(b));
            for _ in db..da{a=self.get(a).parent}
            for _ in da..db{b=self.get(b).parent}
            while a!=b{a=self.get(a).parent;b=self.get(b).parent}
            return a
        }
        while a!=b{if a>b{a=self.get(a).parent}else{b=self.get(b).parent}}a
    }
    // A file that cannot have a second name is not compared with the others: its number may be not unique.
    fn file(&mut self,i:u32,hi:u64,one_name:bool){
        let (lo,size,parent)={let e=self.get(i);(e.key,e.size,e.parent)};
        if hi!=0{self.high.insert(i,hi);}
        if one_name||(lo==0&&hi==0){self.adjust(parent,size,true);return;}
        let first=self.lookup(i,lo,hi);
        if first==0{self.adjust(parent,size,true);return;}
        self.merge(i,first,parent,size)
    }
    fn index_pos(&self,lo:u64,hi:u64)->usize{
        let mut x=lo^hi.rotate_left(7);x=(x^(x>>33)).wrapping_mul(0xff51afd7ed558ccd);x^=x>>33;
        x as usize&(self.index.len()-1)
    }
    fn replace_key(&mut self,id:u32,other:u32){
        if self.index.is_empty(){return}
        let (lo,hi)=self.identity(id);
        if (lo|hi)==0{return}
        let mut pos=self.index_pos(lo,hi);
        for _ in 0..128{
            if self.index[pos]==id{self.index[pos]=other;return}
            if self.index[pos]==0{break}
            pos=(pos+1)&(self.index.len()-1);
        }
        if other==NONE{self.overflow.remove(&(lo,hi));}else{self.overflow.insert((lo,hi),other);}
    }
    fn lookup(&mut self,i:u32,lo:u64,hi:u64)->u32{
        let mut pos=self.index_pos(lo,hi);
        let mut tomb=None;
        for _ in 0..128{
            let id=self.index[pos];
            if id==0{self.index[tomb.unwrap_or(pos)]=i;return 0}
            if id==NONE{tomb=Some(pos);}
            else if self.identity(id)==(lo,hi){return id}
            pos=(pos+1)&(self.index.len()-1);
        }
        if let Some(&old)=self.overflow.get(&(lo,hi)){return old}
        if let Some(slot)=tomb{self.index[slot]=i;}else{self.overflow.insert((lo,hi),i);}
        0
    }
    fn merge(&mut self,i:u32,first:u32,parent:u32,size:u64){
        if self.clones.meta.contains_key(&first){self.clones.dirty=true;}
        let mut g=if let Some(group)=self.groups.remove(&first){
            *self.common.get_mut(&group.owner).unwrap()-=group.bytes;
            self.adjust(group.owner,group.bytes,false);group
        }else{
            let orig=self.get(first);
            let g=Group{owner:orig.parent,bytes:orig.size,links:vec![first]};
            self.adjust(g.owner,g.bytes,false);self.alias(first,first);g
        };
        g.owner=self.lca(g.owner,parent);
        if g.bytes!=size||self.verify.pending.contains_key(&first){
            self.verify.pending.entry(first).or_insert(0);g.bytes=0;
        }
        self.alias(i,first);g.links.push(i);self.repeats+=1;
        *self.common.entry(g.owner).or_default()+=g.bytes;
        self.adjust(g.owner,g.bytes,true);self.groups.insert(first,g);
    }
    fn apply(&mut self,mut buf:&[u8])->bool{
        // Check the entire packet before publishing any of it.
        let mut p=buf;let mut room=u64::MAX-self.get(0).size;let mut logical=u64::MAX-self.logical;
        while !p.is_empty(){
            if p.len()<40{return false}
            let parent=u32at(p,32);let k=u32at(p,36)&65535;let n=(u32at(p,36)>>16)as usize;
            if (k>7&&k!=256&&k!=ONE_NAME)||(k==256&&n<=24)||n>4096+name_offset(p)-40||40+n>p.len()||parent>=self.count||self.kind(parent)!=DIR||
               (cfg!(windows)&&n%2!=0)||self.count>=0x7ffff000{return false}
            if k&255==0{let s=u64at(p,0);let l=u64at(p,8);if s>room||l>logical{return false}room-=s;logical-=l;}
            p=&p[40+n..];
        }
        while !buf.is_empty(){
            let size=u64at(buf,0);let value=u64at(buf,8);let lo=u64at(buf,16);let hi=u64at(buf,24);
            let parent=u32at(buf,32);let kind=(u32at(buf,36)&255)as u16;let one_name=u32at(buf,36)&65535==ONE_NAME;let n=(u32at(buf,36)>>16)as usize;
            let next=self.get(parent).child;
            let i=self.insert(Node{parent,size:if kind==0{size}else{0},key:if kind<=2{lo}else{value},next,child:0,offset:0},kind,&buf[name_offset(buf)..40+n]);
            self.edit(parent).child=i;
            match kind{
                0=>{self.files+=1;self.logical+=value;self.record_length(i,value);self.file(i,hi,one_name);if let Some(f)=Fork::read(buf){self.set_fork(i,Some(f));}}
                DIR=>{self.folders+=1;if hi!=0{self.high.insert(i,hi);}},
                _=>{
                    if kind==2&&hi!=0{self.high.insert(i,hi);}
                    if kind==3{self.denied+=1}
                    self.issues[kind as usize].push(i);
                    self.mark_issue(parent,true);
                }
            }
            buf=&buf[40+n..];
        }
        true
    }
    // The folder with this full path, or the nearest known folder above it.
    fn locate(&self,path:&str)->(u32,bool){
        let Ok(rest)=std::path::Path::new(path).strip_prefix(&self.label) else{return (0,true)};
        let mut at=0;
        for part in rest.components(){
            let Some(name)=part.as_os_str().to_str() else{return (at,false)};
            let mut i=self.get(at).child;
            while i!=0&&(self.kind(i)!=DIR||self.name(i)!=name){i=self.get(i).next}
            if i==0{return (at,false)}
            at=i;
        }
        (at,true)
    }
    fn under(&self,mut id:u32,scope:u32)->bool{
        if scope==0{return true}
        while id!=0&&id!=scope{id=self.get(id).parent}
        id==scope
    }
    // Folders holding cloud files, other volumes or personal folders left unread.
    // Moving such a folder would affect more than the map shows.
    fn external(&self)->HashSet<u32>{
        let mut all=HashSet::new();
        let unread=self.issues[7].iter().filter(|&&i|self.get(i).key==0xffff0010);
        for &i in self.issues[4].iter().chain(&self.issues[5]).chain(unread){
            let mut p=self.get(i).parent;
            while p!=0&&all.insert(p){p=self.get(p).parent;}
        }
        all
    }
    // Folders with something inside that could not be read: no access, or an error of the disk.
    // The map shows them smaller than they are.
    fn blocked(&self)->HashSet<u32>{
        let mut all=HashSet::new();
        for &i in self.issues[3].iter().chain(&self.issues[6]){
            let mut p=self.get(i).parent;
            while p!=0&&all.insert(p){p=self.get(p).parent;}
        }
        all
    }
    // Files in a folder with everything below it. The tree keeps no such number, so they are counted on request.
    fn files_under(&self,folder:u32)->u32{
        let mut n=0;let mut open=vec![folder];
        while let Some(d)=open.pop(){
            let mut c=self.get(d).child;
            while c!=0{
                match self.kind(c){0|SHARED=>n+=1,DIR=>open.push(c),_=>{}}
                c=self.get(c).next;
            }
        }
        n
    }
    // Numbers about the folder under the pointer: its files and the entries in it that could not be read.
    // The folder may be too small for a sector of the map. During a scan the files of the same folder
    // are counted at most twice a second.
    fn spot(&self,id:u32,state:u32)->(u32,u32,u32){
        if id==0||id>=self.count||self.kind(id)!=DIR{return (NONE,0,0)}
        let (last,known,when)=self.spotted.get();
        let files=if state==0&&last==id&&when.is_some_and(|t|t.elapsed()<Duration::from_millis(500)){known}else{
            let n=self.files_under(id);self.spotted.set((id,n,Some(Instant::now())));n
        };
        let blocked=self.issues[3].iter().chain(&self.issues[6]).filter(|&&i|self.under(i,id)).count() as u32;
        (id,files,blocked)
    }
    fn mark_issue(&mut self,mut p:u32,add:bool){
        loop{
            let count=self.missed.entry(p).or_default();
            if add{*count+=1}else{*count-=1}
            if p==0{break}
            p=self.get(p).parent;
        }
    }
    fn raw_size(&self,id:u32)->u64{
        if id&COMMON!=0{self.common.get(&(id&!COMMON)).copied().unwrap_or(0)}else if self.kind(id)==SHARED{0}else{self.get(id).size}
    }
    fn size(&self,id:u32)->u64{
        let raw=self.raw_size(id);
        if self.clones.streams.is_empty(){return raw}
        if id&COMMON!=0{
            if let Some(g)=self.clones.streams.get(&(id&!COMMON)){return g.bytes}
        }
        let base=raw-self.clones.minus.get(&id).copied().unwrap_or(0);
        if id&COMMON!=0{base+self.clones.plus.get(&(id&!COMMON)).copied().unwrap_or(0)}else{base}
    }
    fn children(&self,id:u32)->Vec<u32>{
        let mut list=vec![];
        let mut p=self.get(id).child;
        while p!=0{list.push(p);p=self.get(p).next;}
        if self.size(id|COMMON)>0{list.push(id|COMMON);}
        list
    }
    fn rings(&self,f:&mut Frame,id:u32,level:u32,a:f64,b:f64,anchor:u32,depth:u32){
        if level>depth||self.size(id)==0||self.kind(id)!=DIR{return}
        let mut children=self.children(id);
        let factor=(b-a)/self.size(id)as f64;
        children.retain(|&c| self.size(c)>0&&(self.size(c)as f64*factor>=0.0006||c==anchor));
        children.sort_unstable_by_key(|&c|c);
        let mut start=a;
        for c in children{
            let end=start+self.size(c)as f64*factor;
            f.add(Row{id:c,kind:self.kind(c) as u32,extra:u32::from(self.clones.shared.contains_key(&c)),size:self.size(c),a:start,b:end,level,..Row::default()},
                &self.path(if c&COMMON!=0{id}else{c}));
            self.rings(f,c,level+1,start,end,anchor,depth);start=end;
        }
        if b-start>0.0006{
            // What is too small for a sector of its own. The row names the folder these entries are in.
            f.add(Row{id:NONE,kind:10,extra:id,size:((b-start)/factor)as u64,a:start,b,level,..Row::default()},&self.path(id));
        }
    }


    #[cfg(test)]
    fn snapshot(&self,root:u32,page:u32,anchor:u32,state:u32,pid:u32)->Frame{
        self.scoped(root,page,anchor,state,pid,0,4,NONE)
    }
    // `anchor` is the sector under the pointer: it stays on the map however small it is.
    // `rings` is how many rings of the map the window shows, `spot` the folder under the pointer to count the files of.
    fn scoped(&self,root:u32,page:u32,anchor:u32,state:u32,pid:u32,scope:u32,rings:u32,spot:u32)->Frame{
        let mut f=Frame{requested:root,..Frame::default()};
        let root=self.resolve_view(root);
        let scope=self.live_parent(scope);
        let summary=root==ISSUES;
        let filter=category(root);
        let clone_view=(root&COMMON!=0&&!summary&&!filter).then(||self.clones.streams.get(&(root&!COMMON))).flatten();
        let group=root&COMMON!=0&&!summary&&!filter&&clone_view.is_none();
        let base=if let Some(g)=clone_view{g.owner}else if group{root&!COMMON}else{root};
        let folder=root<COMMON&&self.kind(root)==DIR;
        let member=root<COMMON&&self.kind(root)==SHARED;
        let scope=if folder{root}else{scope};
        let by_kind=std::array::from_fn(|k|{
            if scope==0{self.issues[k].len() as u32}
            else if summary||filter||!folder{self.issues[k].iter().filter(|&&i|self.under(i,scope)).count() as u32}
            else{0}
        });
        let in_scope=|i:&u32|self.under(self.groups[i].owner,scope);
        let pending=self.verify.pending.keys().filter(|i|in_scope(i)).count()as u32;
        let mut ids=if summary{
            [3,6,8,4,2,5,7].into_iter().filter(|&k|if k==8{pending>0}else{by_kind[k as usize]>0}).map(|k|FILTER+k).collect()
        }else if filter{
            if root==FILTER+8{let mut v:Vec<_>=self.verify.pending.keys().filter(|i|in_scope(i)).copied().collect();v.sort_unstable();v}
            else{self.issues[(root-FILTER)as usize].iter().copied().filter(|&i|self.under(i,scope)).collect()}
        }else if let Some(g)=clone_view{g.links.clone()}
        else if group{
            self.groups.iter().filter(|(i,g)|g.owner==base&&self.hard_display(**i)>0).map(|(&id,_)|id)
                .chain(self.clones.streams.iter().filter(|(_,g)|g.owner==base).map(|(&i,_)|COMMON|i)).collect()
        }else if member{self.groups[&self.get(root).child].links.clone()}
        else if folder{self.children(root)}else{vec![root]};
        let count=ids.len();let page=(page as usize).min(count.saturating_sub(1));
        let stop=(page+if folder{96}else{48}).min(count);
        if folder||group{
            let order=|&i:&u32|(std::cmp::Reverse(if group{self.common_item(i)}else{self.size(i)}),i);
            if stop<count{ids.select_nth_unstable_by_key(stop,order);}
            if page>0{ids[..stop].select_nth_unstable_by_key(page,order);}
            ids[page..stop].sort_unstable_by_key(order);
        }
        let parent=if summary{0}else if filter{ISSUES}else if clone_view.is_some(){base|COMMON}else if group{base}else{self.get(root).parent};
        let title=self.path(if clone_view.is_some()||group{base}else{root});
        let size=if summary||filter{0}else if member{self.groups[&self.get(root).child].bytes}else if root<COMMON&&self.kind(root)==0{self.get(root).size}else{self.size(root)};
        let errors=self.missed.get(&scope).copied().unwrap_or(0)+pending;
        let (device,source)=self.access.device.unwrap_or_default();
        let rings=rings.clamp(1,RINGS);
        let (spot,spot_files,spot_blocked)=if folder{self.spot(spot,state)}else{(NONE,0,0)};
        f.info=Info{spot,spot_files,spot_blocked,rings,total:self.size(0),logical:self.logical,size,files:self.files,folders:self.folders,
            errors,denied:by_kind[3],device,source,links:self.groups.len() as u32,repeats:self.repeats,
            root,parent,page:page as u32,count:count as u32,state,pid,version:self.updates.version,by_kind,
            checking:self.verify.checking as u32,checked:self.verify.checked,uncertain:pending,
            replay:self.verify.replay,added:self.verify.added,old_min:self.verify.old_min,retry:self.access.status,recovered:self.access.recovered,occupied:self.access.occupied,available:self.access.available,watch:self.watch,seeking:0,clone_bytes:self.clones.saved,clone_groups:self.clones.streams.len()as u32,
            partial:self.clones.possible+u32::from(self.clones.incomplete),
            file_length:if root<COMMON&&matches!(self.kind(root),0|SHARED){self.logical_size(root)}else{0},
            reserve:self.access.reserve,snapshots:self.access.snapshots,retry_before:self.access.before,retry_after:self.access.after,retry_count:self.access.attempted,new_denied:self.access.new_denied,#[cfg(windows)] system:self.access.system,detail:self.detail,clone_detail:self.clones.shared.get(&root).map_or(0,|r|self.clones.streams[r].bytes)};
        let kind=if clone_view.is_some(){15}else if folder{1}else if summary{12}else if filter{14}else if group{13}else if member{8}else{11};
        let extra=if member{self.verify.pending.get(&self.get(root).child).map_or(0,|&c|c+1)}
                  else if kind==11&&self.access.done.contains(&root){15}
                  else if kind==11{self.kind(root)as u32}else{0};
        f.add(Row{id:root,kind,extra,size,..Row::default()},&title);
        if member{
            f.add(Row{level:OWNER_ROW,id:self.groups[&self.get(root).child].owner,..Row::default()},
                &self.path(self.groups[&self.get(root).child].owner));
        }
        for &i in &ids[page..stop]{
            if summary{
                let k=i-FILTER;
                let n=if k==8{pending}else{by_kind[k as usize]};
                f.add(Row{id:i,kind:12,extra:n,..Row::default()},"");
                f.add(Row{id:i,level:PATH_ROW,..Row::default()},"");
                continue
            }
            if group&&i&COMMON!=0{
                let g=&self.clones.streams[&(i&!COMMON)];
                f.add(Row{id:i,kind:15,size:g.bytes,extra:g.links.len()as u32,..Row::default()},"");
                f.add(Row{id:i,level:PATH_ROW,..Row::default()},&self.path(i&!COMMON));continue
            }
            let k=self.kind(i);
            let first=if k==SHARED{self.get(i).child}else{0};
            let size=if group{self.common_item(i)}else if k==SHARED{self.groups[&first].bytes}else{self.size(i)};
            let name=if group||folder{self.name(i)}else{self.path(i)};
            let extra=if k==3{self.access.failed.get(&i).copied().unwrap_or(self.get(i).key as u32)}
                else if k==SHARED{self.groups[&first].links.len() as u32}
                else if k==6||k==7{self.get(i).key as u32}else if self.clones.shared.contains_key(&i){1}else{0};
            f.add(Row{id:i,kind:k as u32,size,extra,..Row::default()},&name);
            let (kind,full)=if i&COMMON!=0{(GROUP as u32,self.path(root))}else{(0,self.path(i))};
            f.add(Row{id:i,kind,level:PATH_ROW,..Row::default()},&full);
        }
        if !summary&&!filter{
            let mut trail=Vec::new();
            let mut i=base;
            while i!=0{
                if self.kind(i)!=3&&self.kind(i)!=6||!self.name(i).is_empty(){trail.push(i);}
                i=self.get(i).parent;
            }
            f.add(Row{level:TRAIL_ROW,id:0,..Row::default()},&self.label);
            for &id in trail.iter().rev(){f.add(Row{level:TRAIL_ROW,id,..Row::default()},&self.name(id));}
            if clone_view.is_some(){f.add(Row{level:TRAIL_ROW,id:root,kind:15,..Row::default()},"");}
            if group{f.add(Row{level:TRAIL_ROW,id:root,kind:GROUP as u32,..Row::default()},"");}
        }
        if folder{self.rings(&mut f,root,1,0.,1.,anchor,rings);}
        let mut branch=0;
        let external=self.external();
        let blocked=if folder{self.blocked()}else{HashSet::new()};
        for row in &mut f.rows{
            if (1..=RINGS).contains(&row.level){
                if row.level==1{branch=row.id}
                row.branch=branch;
            }
            if row.id<self.count && row.level<=RINGS{
                let node=self.get(row.id);
                row.lo=node.key;row.hi=self.high.get(&row.id).copied().unwrap_or(0);
                if !self.updates.moved.is_empty()&&self.in_bin(row.id){row.lo=0;row.hi=0;}
                if self.kind(row.id)==DIR{
                    row.missed=self.missed.get(&row.id).copied().unwrap_or(0);
                    if external.contains(&row.id){row.extra|=2;}
                    if blocked.contains(&row.id){row.extra|=4;}
                }
            }
        }
        f
    }
}

pub struct Session {
    #[cfg(target_os="macos")] limited:bool,
    wake:std::sync::OnceLock<thread::Thread>,stop:AtomicBool,closed:AtomicBool,root:AtomicU32,page:AtomicU32,anchor:AtomicU32,
    changes:Mutex<Dirty>,hold:AtomicBool,detail:AtomicU32,
    // Whether the map follows the changes after the scan.
    auto:AtomicBool,
    update:Mutex<Option<Removal>>,scope:AtomicU32,retry:Mutex<Option<(u32,bool,u32)>>,revision:AtomicU32,pid:AtomicU32,latest:Mutex<Option<Frame>>,
    // Full path of a folder to open once the map has it, and the first row to show there.
    seek:Mutex<Option<(String,u32)>>,
    // A fresh measurement of the disk: occupied, available and reserved bytes.
    space:Mutex<Option<[u64;3]>>,
    // How many rings of the map the window shows, and the folder under the pointer.
    rings:AtomicU32,spot:AtomicU32,
}
impl Session{
    fn new(#[cfg(target_os="macos")] limited:bool)->Self{
        Self{#[cfg(target_os="macos")] limited,wake:Default::default(),stop:false.into(),closed:false.into(),root:0.into(),page:0.into(),anchor:NONE.into(),
            changes:Mutex::default(),hold:false.into(),detail:NONE.into(),auto:true.into(),update:Mutex::new(None),scope:0.into(),retry:Mutex::new(None),revision:0.into(),pid:0.into(),latest:Mutex::new(None),
            seek:Mutex::new(None),space:Mutex::new(None),rings:4.into(),spot:NONE.into()}
    }
}
// Move the view towards the folder asked by live_seek. While its path is not on the map,
// the view stays in the nearest known folder. `last` gives up waiting for the rest of the path.
// True while the search goes on.
fn follow_seek(s:&Session,t:&Tree,last:bool)->bool{
    let mut seek=s.seek.lock().unwrap();
    let Some((path,page))=seek.as_ref() else{return false};
    let (id,exact)=t.locate(path);
    if id!=s.root.load(Acquire)||exact{
        s.scope.store(id,Release);s.page.store(if exact{*page}else{0},Relaxed);s.root.store(id,Release);
    }
    if exact||last{*seek=None;}
    seek.is_some()
}
fn queue_frame(s:&Session,t:&mut Tree,state:u32){
    t.project();
    let id=s.root.load(Acquire);
    if id!=ISSUES&&!category(id)&&(id&!COMMON)>=t.count{return}
    let scope=s.scope.load(Acquire);
    if scope>=t.count{return}
    let mut frame=t.scoped(id,s.page.load(Relaxed),s.anchor.load(Relaxed),state,s.pid.load(Relaxed),scope,s.rings.load(Relaxed),s.spot.load(Relaxed));
    frame.info.seeking=u32::from(s.seek.lock().unwrap().is_some());
    *s.latest.lock().unwrap()=Some(frame);
}
// The output of the reader, taken in large pieces. The reader sends a packet for almost every folder. On a Mac
// a process that wakes up for each of them slows the reading threads down by a third, so after a short piece
// the next one is given a millisecond to gather. On Windows the same wait makes a scan longer.
struct Gather<R>{from:R,block:Vec<u8>,at:usize,end:usize}
impl<R:Read> Gather<R>{
    fn new(from:R)->Self{Self{from,block:vec![0;65536],at:0,end:0}}
}
impl<R:Read> Read for Gather<R>{
    fn read(&mut self,to:&mut [u8])->std::io::Result<usize>{
        if self.at==self.end{
            if cfg!(target_os="macos")&&self.end>0&&self.end<self.block.len()/2{thread::sleep(Duration::from_millis(1));}
            self.at=0;self.end=0;self.end=self.from.read(&mut self.block)?;
        }
        let n=to.len().min(self.end-self.at);
        to[..n].copy_from_slice(&self.block[self.at..self.at+n]);self.at+=n;
        Ok(n)
    }
}
fn collect(s:Arc<Session>,path:std::ffi::OsString){
    let _=s.wake.set(thread::current());
    let mut tree=Tree::new(path.to_string_lossy().into_owned());
    let mut watcher=Watcher::begin(&s,&path);
    let mut cmd=Command::new(std::env::current_exe().unwrap());
    cmd.arg("--reader").arg(&path).stdin(Stdio::piped()).stdout(Stdio::piped());
    if LOW.load(Relaxed){cmd.env("DISKEYE_LOW","1");}else{cmd.env_remove("DISKEYE_LOW");}
    #[cfg(target_os="macos")]
    if s.limited{cmd.arg("--limited");}
    #[cfg(windows)]{
        use std::os::windows::process::CommandExt;
        cmd.creation_flags(0x08000000);
    }
    let mut child=match cmd.spawn(){Ok(p)=>p,Err(_)=>{queue_frame(&s,&mut tree,3);return}};
    s.pid.store(child.id(),Release);PID.store(child.id(),Release);
    let mut input=child.stdin.take().unwrap();let mut output=Gather::new(child.stdout.take().unwrap());
    let (send,recv)=mpsc::sync_channel(8);
    thread::spawn(move||{
        let mut identity=vec![0;48];
        if output.read_exact(&mut identity).is_err()||send.send(identity).is_err(){return}
        let mut seq=0;
        loop{
            let mut h=[0;16];
            if output.read_exact(&mut h).is_err()||u32at(&h,0)!=0x31445347||u32at(&h,4)!=seq{break}
            if seq==0{WORKERS.store(u32at(&h,12),Relaxed);}
            seq+=1;let n=u32at(&h,8)as usize;if n>LIMIT{break}
            let mut data=vec![0;n];
            if output.read_exact(&mut data).is_err()||send.send(data).is_err()||n==0{break}
        }
    });
    let mut state;let mut changed=false;
    let mut version=0;let mut previous=0;let mut last=Instant::now();let mut initial=true;
    let began=Instant::now();
    // The reader takes the open folder first. A folder asked by path opens as soon as it is read;
    // a short wait at the start avoids flashing the folders above it.
    let mut show=|tree:&mut Tree,previous:&mut u32|{
        let seeking=follow_seek(&s,tree,false);
        let id=s.root.load(Acquire);
        if id!=*previous&&id<tree.count&&tree.kind(id)==DIR{let _=input.write_all(&id.to_le_bytes());*previous=id;}
        if !seeking||began.elapsed()>=Duration::from_millis(400){queue_frame(&s,tree,0);}
    };
    loop{
        if s.closed.load(Acquire){state=2;break}
        if s.stop.load(Acquire){state=2;break}
        let revision=s.revision.load(Acquire);
        if version!=revision {
            version=revision;
            show(&mut tree,&mut previous);last=Instant::now();changed=false;
        }
        match recv.recv_timeout(Duration::from_millis(12)){
            Ok(data) if tree.access.device.is_none()=>{
                tree.access.device=Some((u64at(&data,0),u64at(&data,8)));
                tree.access.occupied=u64at(&data,16);tree.access.available=u64at(&data,24);tree.access.reserve=u64at(&data,32);tree.access.snapshots=u64at(&data,40);
            },
            Ok(data) if data.is_empty()=>{state=1;break}
            Ok(data)=>{if !tree.apply(&data){state=3;break}changed=true;}
            Err(mpsc::RecvTimeoutError::Disconnected)=>{state=3;break}
            Err(_)=>{}
        }
        if changed&&((initial&&tree.get(0).size>0)||last.elapsed().as_millis()>=125){
            show(&mut tree,&mut previous);last=Instant::now();changed=false;initial=tree.get(0).size==0;
        }
    }
    follow_seek(&s,&tree,true);
    if state!=1{let _=child.kill();}
    drop(recv);
    let reader=child.id();
    if state==2{
        // A process that waits for a silent server ends only when the system gives up on the server.
        thread::spawn(move||{let _=child.wait();});
    }else{
        match child.wait().ok().and_then(|e|e.code()){
            Some(7)=>state=4,
            Some(5)=>state=5,
            Some(0) if state==1=>{},
            _=>state=3,
        }
    }
    drop(input);
    let _=PID.compare_exchange(reader,0,Relaxed,Relaxed);s.pid.store(0,Release);
    if s.closed.load(Acquire){return}
    if state!=1{watcher.close();}
    if !watcher.active()||tree.files<262144 {
        tree.index=vec![];tree.overflow=HashMap::new();
        if watcher.active(){tree.reindex();}
    }
    if state==1&&!check_sizes(&s,&mut tree,&path){state=2}
    if s.closed.load(Acquire){return}
    if state!=1{watcher.close();}
    tree.watch.status=if watcher.active(){1}else{2};
    // Updates turned off by the user. Turning them on subscribes again.
    let mut paused=false;
    let mut published=None;
    // While a backlog is read, results arrive many times a second. Show them at a steady pace.
    let mut shown=Instant::now();let mut owed=false;
    loop{
        let v=s.revision.load(Acquire);
        let mut draw=published!=Some(v);
        if s.seek.lock().unwrap().is_some(){follow_seek(&s,&tree,true);draw=true;}
        let change=s.update.lock().unwrap().take();
        if let Some(change)=change{
            tree.detail=Default::default();
            watcher.epoch+=1;draw=true;
            tree.updates.version=if state==1&&tree.apply_removal(&change){change.serial}else{NONE};
        }
        if let Some(space)=s.space.lock().unwrap().take(){tree.measured(space);}
        let pending=s.retry.lock().unwrap().take();
        if let Some((id,admin,scope))=pending{
            watcher.epoch+=1;draw=true;
            tree.detail=Default::default();
            if state==1{retry(&s,&mut tree,&path,id,admin,scope);}
            if s.closed.load(Acquire){return}
        }
        if s.closed.load(Acquire){return}
        let detail=s.detail.swap(NONE,AcqRel);
        if detail!=NONE&&state==1{
            watcher.epoch+=1;draw=true;
            refine(&s,&mut tree,&path,detail);
            if s.closed.load(Acquire){return}
        }
        let auto=s.auto.load(Acquire);
        if !auto&&watcher.active(){
            watcher.stop(&mut tree,2);paused=true;draw=true;
        }else if auto&&paused&&state==1{
            paused=false;draw=true;
            *s.changes.lock().unwrap()=Dirty::default();
            watcher=Watcher::begin(&s,&path);
            if watcher.active(){
                tree.reindex();tree.watch.status=1;
                // What changed while updates were off is unknown: read the source again in place.
                s.changes.lock().unwrap().add(&[],true);
            }
        }
        let (redraw,mut timeout)=watcher.pump(&s,&mut tree);
        owed|=redraw;
        if owed&&!draw{
            let wait=Duration::from_millis(250).saturating_sub(shown.elapsed());
            if wait.is_zero(){draw=true}else{timeout=Some(timeout.map_or(wait,|t|t.min(wait)));}
        }
        if draw{queue_frame(&s,&mut tree,state);published=Some(v);shown=Instant::now();owed=false;}
        if !s.closed.load(Acquire)&&s.revision.load(Acquire)==v{
            if let Some(wait)=timeout{thread::park_timeout(wait)}else{thread::park()}
        }
        if s.closed.load(Acquire){return}
    }
}

// The reading process may end just before the program writes to it, and by default such a write closes the whole
// program without a word. Ignored, it is an ordinary error. A child process starts with the default again.
#[cfg(unix)]
fn survive_closed_pipes(){
    unsafe extern "C"{fn signal(number:i32,handler:usize)->usize;}
    const SIGPIPE:i32=13;const SIG_IGN:usize=1;
    unsafe{signal(SIGPIPE,SIG_IGN);}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_start(path:*const u8,len:u32,#[cfg(target_os="macos")] limited:u32)->*const Session {
    let bytes=unsafe{std::slice::from_raw_parts(path,len as usize)};
    #[cfg(windows)]
    let path={use std::os::windows::ffi::OsStringExt;
        std::ffi::OsString::from_wide(&bytes.chunks_exact(2).map(|b|u16::from_le_bytes([b[0],b[1]])).collect::<Vec<_>>())};
    #[cfg(not(windows))]
    let path={use std::os::unix::ffi::OsStringExt;std::ffi::OsString::from_vec(bytes.to_vec())};
    #[cfg(target_os="macos")] let s=Arc::new(Session::new(limited!=0));
    #[cfg(not(target_os="macos"))] let s=Arc::new(Session::new());
    #[cfg(unix)] survive_closed_pipes();
    let worker=s.clone();thread::spawn(move||collect(worker,path));
    Arc::into_raw(s)
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_close(p:*const Session){
    let s=unsafe{Arc::from_raw(p)};s.closed.store(true,Release);if let Some(t)=s.wake.get(){t.unpark();}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_choose(p:*const Session,id:u32,page:u32,scope:u32){
    let s=unsafe{&*p};
    *s.seek.lock().unwrap()=None;
    s.scope.store(scope,Release);s.page.store(page,Relaxed);s.root.store(id,Release);s.revision.fetch_add(1,Release);if let Some(t)=s.wake.get(){t.unpark();}
}
// Open the folder with this full path, in UTF-8, as soon as the map has it. Any live_choose cancels the request.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_seek(p:*const Session,path:*const u8,len:u32,page:u32){
    let s=unsafe{&*p};
    let path=String::from_utf8_lossy(unsafe{std::slice::from_raw_parts(path,len as usize)}).into_owned();
    *s.seek.lock().unwrap()=Some((path,page));
    s.revision.fetch_add(1,Release);if let Some(t)=s.wake.get(){t.unpark();}
}
// What the pointer is over: a sector of the map, and a folder on the map or in the list, or nothing.
// The next frame keeps the sector on the map however small it is and tells the numbers of the folder.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_spot(p:*const Session,anchor:u32,spot:u32){
    let s=unsafe{&*p};
    s.anchor.store(anchor,Relaxed);s.spot.store(spot,Relaxed);
    s.revision.fetch_add(1,Release);if let Some(t)=s.wake.get(){t.unpark();}
}
// How many rings of the map the window shows, from 1 to 6.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_rings(p:*const Session,count:u32){
    let s=unsafe{&*p};
    if s.rings.swap(count,Relaxed)!=count{s.revision.fetch_add(1,Release);if let Some(t)=s.wake.get(){t.unpark();}}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_stop(p:*const Session){unsafe{&*p}.stop.store(true,Release)}
// Follow the changes after the scan, or leave the map as it is until a manual refresh.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_watch(p:*const Session,on:u32){
    let s=unsafe{&*p};
    s.auto.store(on!=0,Release);s.revision.fetch_add(1,Release);if let Some(t)=s.wake.get(){t.unpark();}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_poll(p:*const Session,anchor:u32,info:*mut Info,
        context:*mut std::ffi::c_void,receive:extern "C" fn(*mut std::ffi::c_void,*const Row,u32,*const u8))->u32{
    let s=unsafe{&*p};s.anchor.store(anchor,Relaxed);
    let f=match s.latest.try_lock(){Ok(mut g)=>g.take(),_=>None};
    if let Some(frame)=f{
        // A frame made before the view was sent elsewhere, to a folder or to a path, answers nothing.
        // The core draws another one for that request.
        if frame.requested!=s.root.load(Acquire)||(frame.info.seeking==0&&s.seek.lock().unwrap().is_some()){return 0}
        unsafe{info.write(frame.info);}
        receive(context,frame.rows.as_ptr(),frame.rows.len()as u32,frame.text.as_ptr());1
    }else{0}
}

#[cfg(test)]
mod tests;
