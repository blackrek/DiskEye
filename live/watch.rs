use std::collections::{HashSet,VecDeque};
use std::ffi::c_void;
type Identity=(u64,u64);
const WINDOW:Duration=Duration::from_millis(300);
const MAX_DIRTY:usize=4096;
const MAX_DIRTY_BYTES:usize=1024*1024;
const MAX_BATCH:usize=48;
const MAX_FAILED:usize=1024;
const FAILED_PAUSE:Duration=Duration::from_secs(10);
// A backlog larger than one portion is read without the pause between portions.
// The worker still spends at most BUDGET on a portion and rests a quarter of that time after it.
const MAX_CATCHUP:usize=1024;
const BUDGET:Duration=Duration::from_millis(150);

// Bound the delay from the first event. A cluster of notifications for
// a single operation must not slow down the next independent change.
#[derive(Default)]
struct Pace {
    last:Option<Instant>, streak:u32,
    failed_until:HashMap<u32,Instant>,
}
impl Pace {
    fn level(&self,first:Instant,sustained:bool)->u32{
        if sustained&&self.last.is_some_and(|t|first.saturating_duration_since(t)<WINDOW){
            (self.streak+1).min(4)
        }else{1}
    }
    fn consumed(&mut self,first:Instant,now:Instant,sustained:bool){
        self.streak=if sustained{self.level(first,true)}else{0};
        self.last=Some(now);
    }
    fn failed(&mut self,id:u32,now:Instant){
        if self.failed_until.len()>=MAX_FAILED{self.failed_until.retain(|_,until|*until>now);}
        if self.failed_until.len()<MAX_FAILED{self.failed_until.insert(id,now+FAILED_PAUSE);}
    }
    fn ready(&mut self,id:u32,now:Instant,delay:&mut Option<Duration>)->bool{
        if let Some(&until)=self.failed_until.get(&id){
            if until>now{
                *delay=Some(delay.unwrap_or(Duration::MAX).min(until-now));
                return false
            }
            self.failed_until.remove(&id);
        }
        true
    }
}

#[repr(C)]
#[derive(Default,Clone,Copy)]
struct WatchInfo{status:u32,reads:u32,batches:u32,changes:u32,behind:u32}

// The folder above in a native path. The source itself is the empty path.
fn above(path:&[u8])->Option<&[u8]>{
    const UNIT:usize=if cfg!(windows){2}else{1};
    if path.is_empty(){return None}
    let mut at=path.len()-path.len()%UNIT;
    while at>=UNIT{
        at-=UNIT;
        if path[at]==std::path::MAIN_SEPARATOR as u8&&(UNIT==1||path[at+1]==0){return Some(&path[..at])}
    }
    Some(&[])
}
// Changed folders collected between two reads. `true` marks a branch:
// anything below that folder may have changed as well.
#[derive(Default)]
struct Dirty{paths:HashMap<Vec<u8>,bool>,first:Option<Instant>,sustained:bool,failed:bool,branches:bool,bytes:usize}
impl Dirty{
    fn add(&mut self,path:&[u8],branch:bool){
        let first=self.first.get_or_insert_with(Instant::now);
        self.sustained|=first.elapsed()>=Duration::from_millis(100);
        if !self.place(path,branch){self.fold();self.place(path,branch);}
    }
    fn covered(&self,mut path:&[u8])->bool{
        if !self.branches{return false}
        while let Some(up)=above(path){
            if self.paths.get(up)==Some(&true){return true}
            path=up;
        }
        false
    }
    // False when there is no room left.
    fn place(&mut self,path:&[u8],branch:bool)->bool{
        if let Some(known)=self.paths.get_mut(path){
            if branch&&!*known{*known=true;self.cover();}
            return true
        }
        if self.covered(path){return true}
        if self.paths.len()>=MAX_DIRTY||self.bytes+path.len()>MAX_DIRTY_BYTES{return false}
        self.bytes+=path.len();self.paths.insert(path.to_vec(),branch);
        if branch{self.cover();}
        true
    }
    // Drop the folders that a branch already includes.
    fn cover(&mut self){
        self.branches=true;
        let inside:Vec<Vec<u8>>=self.paths.keys().filter(|p|self.covered(p)).cloned().collect();
        for path in inside{self.bytes-=path.len();self.paths.remove(&path);}
    }
    // Too many folders changed at once. Replace the densest group with the folder
    // that holds it, to be read again as a branch, until half of the room is free.
    // Changes are never dropped: a burst costs a wider read instead.
    fn fold(&mut self){
        while self.paths.len()>MAX_DIRTY/2||self.bytes>MAX_DIRTY_BYTES/2{
            let group={
                let mut below:HashMap<&[u8],usize>=HashMap::new();
                for path in self.paths.keys(){
                    let mut at=&path[..];
                    while let Some(up)=above(at){*below.entry(up).or_default()+=1;at=up;}
                }
                // The deepest folder that still holds a quarter of the entries.
                let enough=(self.paths.len()/4).max(2);
                below.into_iter().filter(|&(_,n)|n>=enough).max_by_key(|&(p,n)|(p.len(),n)).map(|(p,_)|p.to_vec()).unwrap_or_default()
            };
            if let Some(known)=self.paths.get_mut(&group){*known=true;}
            else{self.bytes+=group.len();self.paths.insert(group,true);}
            self.cover();
        }
    }
}
// `mode` 0: entries of this folder changed. 1: anything in the source may have changed.
// 2: anything below this folder may have changed. 3: notifications stopped for good.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_dirty(p:*const Session,raw:*const u8,len:u32,mode:u32){
    let s=unsafe{&*p};
    if s.closed.load(Acquire){return}
    let mut q=s.changes.lock().unwrap();
    if q.failed{return}
    let wake=q.first.is_none();
    if mode==3{q.failed=true}
    else if mode==1||len>131072{q.add(&[],true)}
    else if len==0{q.add(&[],mode==2)}
    else{q.add(unsafe{std::slice::from_raw_parts(raw,len as usize)},mode==2)}
    if wake||q.failed{if let Some(t)=s.wake.get(){t.unpark()}}
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_hold(p:*const Session,hold:u32){
    let s=unsafe{&*p};s.hold.store(hold!=0,Release);
    if let Some(t)=s.wake.get(){t.unpark()}
}
#[cfg(not(test))]
unsafe extern "C"{
    #[cfg(windows)]
    fn watch_named(root:*const u8,n:u32,rel:*const u8,m:u32,lo:u64,hi:u64)->u64;
    fn watch_begin(session:*const c_void,root:*const u8,n:u32)->*mut c_void;
    fn watch_end(w:*mut c_void);
    fn watch_list(root:*const u8,n:u32,rel:*const u8,m:u32,key:*const u64,stats:*mut u64,
                  buf:*mut c_void,receive:extern "C" fn(*mut c_void,*const u8,u32))->u32;
}
#[cfg(test)]
unsafe fn watch_begin(_s:*const c_void,_p:*const u8,_n:u32)->*mut c_void{std::ptr::null_mut()}
#[cfg(test)]
unsafe fn watch_end(_p:*mut c_void){}
fn native_bytes(name:&std::ffi::OsStr)->Vec<u8>{
    #[cfg(windows)]{use std::os::windows::ffi::OsStrExt;name.encode_wide().flat_map(u16::to_le_bytes).collect()}
    #[cfg(not(windows))]{use std::os::unix::ffi::OsStrExt;name.as_bytes().to_vec()}
}
struct ReadDir{id:u32,branch:bool,key:[u64;4],rel:Vec<u8>,data:Vec<u8>,code:u32}
struct StreamCheck{
    key:Identity,
    #[cfg_attr(any(not(windows),test),allow(dead_code))]
    path:Vec<u8>,
    bytes:u64,
}
struct Work{epoch:u64,dirs:Vec<ReadDir>,streams:Vec<StreamCheck>,stats:[u64;5]}
#[cfg(not(test))]
fn read_one(root:&[u8],item:&mut ReadDir,stats:&mut [u64;5],limited:bool){
    extern "C" fn receive(dst:*mut c_void,data:*const u8,n:u32){
        unsafe{(*dst.cast::<Vec<u8>>()).extend_from_slice(std::slice::from_raw_parts(data,n as usize))}
    }
    let [device,source,lo,hi]=item.key;
    let request=[device,source,lo,hi,u64::from(limited)];
    item.code=unsafe{watch_list(root.as_ptr(),root.len() as u32,item.rel.as_ptr(),item.rel.len() as u32,
        request.as_ptr(),stats.as_mut_ptr(),std::ptr::addr_of_mut!(item.data).cast(),receive)};
}
// Tests read folders from a table: source, then folder path, then its records.
#[cfg(test)]
static DISK:Mutex<Option<HashMap<Vec<u8>,HashMap<Vec<u8>,Vec<u8>>>>>=Mutex::new(None);
#[cfg(test)]
fn read_one(root:&[u8],d:&mut ReadDir,_:&mut [u64;5],_:bool){
    let _=&d.key;
    match DISK.lock().unwrap().as_ref().and_then(|all|all.get(root)).and_then(|source|source.get(&d.rel)){
        Some(records)=>d.data=records.clone(),
        None=>d.code=1,
    }
}
struct Watcher {
    handle:*mut c_void,epoch:u64,
    work:mpsc::Sender<Work>,results:mpsc::Receiver<Work>,busy:Option<Instant>,
    // Folders waiting to be read. `true` asks for every folder below as well.
    pending:VecDeque<u32>,queued:HashMap<u32,bool>,retry:HashSet<u32>,
    next:Instant,initial_count:u32,pace:Pace,catching:bool,
}
impl Drop for Watcher{fn drop(&mut self){self.close()}}
impl Watcher{
    fn begin(s:&Arc<Session>,path:&std::ffi::OsStr)->Self{
        let root=native_bytes(path);
        let handle=unsafe{watch_begin(Arc::as_ptr(s).cast(),root.as_ptr(),root.len() as u32)};
        Self::attach(s,handle,root)
    }
    fn attach(s:&Arc<Session>,handle:*mut c_void,root:Vec<u8>)->Self{
        let (work,rx)=mpsc::channel::<Work>();let (tx,results)=mpsc::channel();
        if !handle.is_null(){
            #[cfg(target_os="macos")] let limited=s.limited;
            #[cfg(not(target_os="macos"))] let limited=false;
            let session=Arc::downgrade(s);
            thread::spawn(move||{
                while let Ok(mut w)=rx.recv(){
                    let mut bytes=0;
                    let started=Instant::now();
                    for (n,d) in w.dirs.iter_mut().enumerate(){
                        if session.upgrade().is_none_or(|s|s.closed.load(Acquire)){return}
                        if bytes>=16*1024*1024||(n>0&&started.elapsed()>=BUDGET){d.code=3;continue}
                        read_one(&root,d,&mut w.stats,limited);
                        bytes+=d.data.len();
                    }
                    #[cfg(all(windows,not(test)))]
                    for check in &mut w.streams{
                        if session.upgrade().is_none_or(|s|s.closed.load(Acquire)){return}
                        check.bytes=unsafe{watch_named(root.as_ptr(),root.len()as u32,check.path.as_ptr(),
                            check.path.len()as u32,check.key.0,check.key.1)};
                    }
                    if tx.send(w).is_err(){return}
                    if let Some(s)=session.upgrade(){if let Some(t)=s.wake.get(){t.unpark()}}
                }
            });
        }
        Self{handle,work,results,epoch:0,busy:None,pending:VecDeque::new(),queued:HashMap::new(),
             retry:HashSet::new(),next:Instant::now(),initial_count:0,pace:Pace::default(),catching:false}
    }
    fn active(&self)->bool{!self.handle.is_null()}
    fn close(&mut self){
        if self.active(){unsafe{watch_end(self.handle)};self.handle=std::ptr::null_mut();}
    }
    // `first` keeps a branch together: its folders are read before older requests.
    fn enqueue(&mut self,id:u32,branch:bool,first:bool){
        if let Some(known)=self.queued.get_mut(&id){*known|=branch;return}
        self.queued.insert(id,branch);
        if first{self.pending.push_front(id)}else{self.pending.push_back(id)}
    }
    fn stop(&mut self,t:&mut Tree,status:u32)->(bool,Option<Duration>){
        self.close();t.watch.status=status;t.watch.behind=0;
        t.index=vec![];t.overflow.clear();
        self.pending.clear();self.queued.clear();self.retry.clear();self.catching=false;
        (true,None)
    }
    fn caught_up(&mut self,t:&mut Tree)->bool{
        if !self.catching||!self.pending.is_empty(){return false}
        self.catching=false;t.watch.behind=0;true
    }
    fn pump(&mut self,s:&Session,t:&mut Tree)->(bool,Option<Duration>){
        if !self.active()||s.hold.load(Acquire){return (false,None)}
        if self.initial_count==0{self.initial_count=t.count}
        if s.changes.lock().unwrap().failed{return self.stop(t,3)}
        let mut draw=false;
        if let Some(start)=self.busy{
            let Ok(batch)=self.results.try_recv() else{
                let timeout=Duration::from_secs(8).saturating_sub(start.elapsed());
                if timeout.is_zero(){return self.stop(t,4)}
                return (false,Some(timeout))
            };
            self.busy=None;
            if self.catching{self.next=self.next.max(Instant::now()+start.elapsed().min(BUDGET)/4);}
            if self.epoch!=batch.epoch{
                for d in batch.dirs.into_iter().rev(){self.enqueue(d.id,d.branch,true)}
            }else{
                let mut valid=vec![];
                let mut skipped=vec![];
                let mut branches=vec![];
                let mut unread=vec![];
                for d in batch.dirs{
                    if d.code==3{unread.push((d.id,d.branch));continue}
                    t.watch.reads+=1;
                    if d.code==2{return self.stop(t,4)}
                    if d.code!=0{
                        if self.retry.insert(d.id){self.enqueue(d.id,d.branch,false);}
                        else{skipped.push(d.id);}
                    }else{
                        self.retry.remove(&d.id);
                        if d.branch{branches.push(d.id);}
                        valid.push(d);
                    }
                }
                for (id,branch) in unread.into_iter().rev(){self.enqueue(id,branch,true)}
                let affected=t.detail.state==2&&valid.iter().any(|d|t.under(d.id,t.detail.scope)||
                    t.under(t.detail.scope,d.id));
                for check in batch.streams{
                    if check.bytes==u64::MAX{t.detail.state=5;draw=true;continue}
                    if check.bytes==0{t.named.remove(&check.key);}else{t.named.insert(check.key,check.bytes);}
                }
                t.watch.batches+=1;
                match t.reconcile(valid){
                    Ok((modified,dirs))=>{
                        for dir in dirs{self.enqueue(dir,false,false)}
                        for id in branches.into_iter().rev(){
                            if t.kind(id)!=DIR{continue}
                            let mut i=t.get(id).child;
                            while i!=0{
                                if t.kind(i)==DIR{self.enqueue(i,true,true)}
                                i=t.get(i).next;
                            }
                        }
                        if modified{
                            if affected{t.detail.state=5;}
                            t.watch.changes+=1;
                            if batch.stats[2]|batch.stats[3]!=0{t.access.occupied=batch.stats[2];t.access.available=batch.stats[3];t.access.reserve=batch.stats[4];}
                            draw=true;
                        }
                    }
                    Err(())=>return self.stop(t,3),
                }
                for id in skipped{
                    if t.kind(id)!=DIR{continue}
                    if id==0{return self.stop(t,4)}
                    self.pace.failed(id,Instant::now());
                    let mut i=t.get(id).child;
                    while i!=0{
                        if matches!(t.kind(i),3|6)&&t.raw_name(i).0.is_empty(){break}
                        i=t.get(i).next;
                    }
                    if i==0{
                        // Keep the last good children. Mark only this branch as incomplete.
                        let mut record=[0;40];record[32..36].copy_from_slice(&id.to_le_bytes());record[36]=6;
                        if !t.apply(&record){return self.stop(t,3)}
                        draw=true;
                    }
                }
            }
        }
        let mut delay=None;
        let dirty={
            let mut q=s.changes.lock().unwrap();
            if let Some(first)=q.first{
                let now=Instant::now();
                let wait=(WINDOW*self.pace.level(first,q.sustained)).saturating_sub(now-first);
                if wait.is_zero(){
                    self.pace.consumed(first,now,q.sustained);
                    std::mem::take(&mut *q).paths
                }else{delay=Some(wait);HashMap::new()}
            }else{HashMap::new()}
        };
        if !dirty.is_empty(){
            for (id,branch) in t.find_dirs(dirty){self.enqueue(id,branch,false)}
        }
        // Removed entries keep their records, so a long session with many changes only grows.
        if t.count-self.initial_count>self.initial_count.max(250000){return self.stop(t,3)}
        if self.pending.is_empty(){
            draw|=self.caught_up(t);
            return (draw,delay)
        }
        let wait=self.next.saturating_duration_since(Instant::now());
        if !wait.is_zero(){return (draw,Some(delay.map_or(wait,|d|d.min(wait))))}
        let Some((dev,root))=t.access.device else{return self.stop(t,4)};
        // A branch is read level by level, so it is a backlog from its first folder.
        if !self.catching&&(self.pending.len()>MAX_BATCH||self.queued.values().any(|&branch|branch)){
            self.catching=true;draw=true;
        }
        let limit=if self.catching{MAX_CATCHUP}else{MAX_BATCH};
        let mut dirs=vec![];
        let now=Instant::now();
        for _ in 0..self.pending.len(){
            if dirs.len()==limit{break}
            let Some(id)=self.pending.pop_front() else{break};
            if !self.pace.ready(id,now,&mut delay){self.pending.push_back(id);continue}
            let branch=self.queued.remove(&id).unwrap_or(false);
            if t.kind(id)!=DIR{continue}
            let (lo,hi)=if id==0{(root,0)}else{t.identity(id)};
            dirs.push(ReadDir{id,branch,key:[dev,root,lo,hi],rel:t.relative(id),data:vec![],code:0});
        }
        if dirs.is_empty(){
            draw|=self.caught_up(t);
            return (draw,delay)
        }
        if self.catching{t.watch.behind=(self.pending.len()+dirs.len())as u32;}
        let mut streams=vec![];
        if !t.named.is_empty(){
            let mut keys=HashSet::new();
            for d in &dirs{
                let mut i=t.get(d.id).child;
                while i!=0{
                    if matches!(t.kind(i),0|SHARED){
                        let key=t.identity(i);
                        if t.named.contains_key(&key)&&keys.insert(key){
                            if streams.len()>=128{t.detail.state=5;draw=true;break}
                            streams.push(StreamCheck{key,path:t.relative(i),bytes:u64::MAX});
                        }
                    }
                    i=t.get(i).next;
                }
            }
        }
        if self.work.send(Work{dirs,streams,epoch:self.epoch,stats:[0;5]}).is_err(){return self.stop(t,4)}
        self.busy=Some(Instant::now());
        self.next=Instant::now()+if self.catching{Duration::ZERO}else{WINDOW};
        (draw,Some(Duration::from_secs(8)))
    }
}
include!("reconcile.rs");
