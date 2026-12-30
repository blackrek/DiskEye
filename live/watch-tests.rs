fn sample_dir(id:u32,children:&[(&str,u16,u64,u64)])->ReadDir{
    let mut data=vec![];
    for &(name,kind,size,lo) in children{data.extend(record(name,0,kind,size,lo,1));}
    ReadDir{id,branch:false,key:[0;4],rel:vec![],data,code:0}
}
#[test]
fn watch_moves_keep_descendants_and_identity(){
    let mut t=Tree::new("root".into());
    for (name,p,k,n,key) in [("A",0,1,0,1),("deep",1,1,0,2),("file",2,0,400,3),("B",0,1,0,4)]{
        assert!(t.apply(&record(name,p,k,n,key,1)));
    }
    let (changed,new)=t.reconcile(vec![sample_dir(1,&[]),sample_dir(4,&[("naïve",1,0,2)])]).unwrap();
    assert!(changed&&new.is_empty());
    assert_eq!((t.size(1),t.size(4),t.size(0)),(0,400,400));
    assert_eq!(t.path(3),["root","B","naïve","file"].join(std::path::MAIN_SEPARATOR_STR));
    assert_eq!(t.find_dir(&native(&["B","naïve"].join(std::path::MAIN_SEPARATOR_STR))),Some(2));
    assert_eq!(t.count,5);
    assert!(!t.reconcile(vec![sample_dir(4,&[("naïve",1,0,2)])]).unwrap().0);
}
#[test]
fn watch_shared_resize_and_reused_ids(){
    let mut t=Tree::new("root".into());
    t.index=vec![0;4096];
    assert!(t.apply(&record("A",0,1,0,1,1)));
    assert!(t.apply(&record("B",0,1,0,2,1)));
    for size in 1..=100{
        t.reconcile(vec![sample_dir(1,&[("x",0,size,55)]),sample_dir(2,&[("y",0,size,55)])]).unwrap();
        assert_eq!((t.groups.len(),t.files,t.logical,t.size(0)),(1,2,2*size,size));
        t.reconcile(vec![sample_dir(1,&[("x",0,size+1,55)])]).unwrap();
        assert_eq!(t.size(COMMON),size+1);
        t.reconcile(vec![sample_dir(1,&[])]).unwrap();
        assert_eq!((t.size(2),t.files,t.repeats),(size+1,1,0));
        t.reconcile(vec![sample_dir(2,&[])]).unwrap();
        assert_eq!((t.size(0),t.files,t.logical,t.repeats),(0,0,0,0));
    }
}
#[test]
fn watch_rename_replace_and_unknown_sizes(){
    let mut t=Tree::new("root".into());
    assert!(t.apply(&record("folder",0,1,0,1,1)));
    assert!(t.apply(&record("link",1,2,0,2,1)));
    assert!(t.apply(&record("file",1,0,400,3,1)));
    t.reconcile(vec![sample_dir(1,&[("file",0,400,4)])]).unwrap();
    assert_eq!((t.kind(3),t.size(0),t.files,t.snapshot(1,0,NONE,1,0).info.errors),(REMOVED,400,1,0));
    t.reconcile(vec![sample_dir(0,&[("folder",1,0,5)])]).unwrap();
    assert_eq!(t.resolve_view(3),0);
    assert_eq!((t.files,t.folders,t.size(0)),(0,1,0));
}
#[test]
fn watch_limits_and_duplicate_events(){
    let mut q=Dirty::default();
    for _ in 0..10000{q.add(&native("same"),false)}
    assert_eq!(q.paths.len(),1);
}
#[test]
fn watch_pace_recovers_after_a_quiet_interval(){
    let mut pace=Pace::default();
    let mut t=Instant::now();
    for level in [1,2,3,4,4,4]{
        assert_eq!(pace.level(t,true),level);
        let end=t+WINDOW*level;
        pace.consumed(t,end,true);
        t=end+Duration::from_millis(5);
    }
    assert_eq!(pace.level(t+WINDOW,true),1);
    assert_eq!(pace.level(t,false),1);
    pace.consumed(t,t+WINDOW,false);
    assert_eq!(pace.level(t+WINDOW,true),1);
    let mut q=Dirty::default();
    q.add(b"A",false);
    q.first=Some(Instant::now()-Duration::from_millis(150));
    q.add(b"A",false);
    assert!(q.sustained&&q.paths.len()==1);
}
#[test]
fn watch_failure_delay_is_local_and_bounded(){
    let mut pace=Pace::default();
    let now=Instant::now();
    let mut delay=None;
    pace.failed(7,now);
    assert!(pace.ready(1,now,&mut delay));
    assert_eq!(delay,None);
    assert!(!pace.ready(7,now,&mut delay));
    assert_eq!(delay,Some(FAILED_PAUSE));
    delay=Some(WINDOW);
    assert!(!pace.ready(7,now,&mut delay));
    assert_eq!(delay,Some(WINDOW));
    assert!(pace.ready(7,now+FAILED_PAUSE,&mut delay));
    assert!(pace.failed_until.is_empty());
    for id in 0..2048{pace.failed(id,now);}
    assert_eq!(pace.failed_until.len(),MAX_FAILED);
}
#[test]
fn watch_user_removal_does_not_duplicate_data(){
    let mut t=Tree::new("root".into());
    assert!(t.apply(&record("file",0,0,400,1,1)));
    assert!(t.apply(&record("bin",0,1,0,2,1)));
    assert!(remove(&mut t,1,&["root","bin","saved"].join(std::path::MAIN_SEPARATOR_STR)));
    assert!(!t.reconcile(vec![sample_dir(2,&[("saved",0,400,1)])]).unwrap().0);
    t.reconcile(vec![sample_dir(2,&[]),sample_dir(0,&[("bin",1,0,2),("file",0,400,1)])]).unwrap();
    assert_eq!((t.files,t.size(0),t.size(2),t.name(1),t.in_bin(1)),(1,400,0,"file".into(),false));
}
#[test]
fn watch_many_changes_fold_into_a_branch(){
    let sep=std::path::MAIN_SEPARATOR_STR;
    let mut q=Dirty::default();
    q.add(&native(&["quiet","one"].join(sep)),false);
    for i in 0..6000{
        q.add(&native(&["project".into(),"modules".into(),format!("package{i}"),"lib".into()].join(sep)),false);
    }
    assert!(q.paths.len()<=MAX_DIRTY&&!q.failed);
    assert_eq!(q.paths.get(&native(&["project","modules"].join(sep))),Some(&true));
    assert_eq!(q.paths.get(&native(&["quiet","one"].join(sep))),Some(&false));
    // Later changes inside the branch add nothing.
    let before=(q.paths.len(),q.bytes);
    q.add(&native(&["project","modules","late","deep"].join(sep)),false);
    assert_eq!((q.paths.len(),q.bytes),before);
    // A lost notification covers everything.
    q.add(&[],true);
    assert_eq!((q.paths.len(),q.bytes,q.paths.get(&vec![])),(1,0,Some(&true)));
}
// A table of folders stands in for the disk. Every entry has its own identity.
#[derive(Default)]
struct Disk{source:Vec<u8>,folders:HashMap<String,Vec<(String,u16,u64,u64)>>,serial:u64}
impl Disk{
    fn add(&mut self,folder:&str,name:&str,kind:u16,size:u64){
        self.serial+=1;
        self.folders.entry(folder.into()).or_default().push((name.into(),kind,size,self.serial));
        if kind==1{self.folders.entry(Self::join(folder,name)).or_default();}
    }
    fn join(folder:&str,name:&str)->String{
        if folder.is_empty(){name.into()}else{[folder,name].join(std::path::MAIN_SEPARATOR_STR)}
    }
    fn remove(&mut self,folder:&str,name:&str){
        self.folders.get_mut(folder).unwrap().retain(|entry|entry.0!=name);
        let gone=Self::join(folder,name);
        let below=gone.clone()+std::path::MAIN_SEPARATOR_STR;
        self.folders.retain(|path,_|*path!=gone&&!path.starts_with(&below));
    }
    fn publish(&self){
        let table=self.folders.iter().map(|(path,entries)|{
            (native(path),entries.iter().flat_map(|(name,kind,size,key)|record(name,0,*kind,*size,*key,1)).collect())
        }).collect();
        DISK.lock().unwrap().get_or_insert_default().insert(self.source.clone(),table);
    }
    fn totals(&self)->(u32,u32,u64){
        let all=||self.folders.values().flatten();
        (all().filter(|e|e.1==0).count()as u32,all().filter(|e|e.1==1).count()as u32,all().filter(|e|e.1==0).map(|e|e.2).sum())
    }
}
fn settle(w:&mut Watcher,s:&Session,t:&mut Tree){
    let end=Instant::now()+Duration::from_secs(30);
    loop{
        w.pump(s,t);
        if w.busy.is_none()&&w.pending.is_empty()&&s.changes.lock().unwrap().first.is_none(){return}
        assert!(w.active()&&Instant::now()<end,"status {}",t.watch.status);
        thread::sleep(Duration::from_millis(2));
    }
}
#[test]
fn watch_burst_and_lost_notifications_are_read_in_place(){
    let sep=std::path::MAIN_SEPARATOR_STR;
    let mut disk=Disk{source:native("burst-source"),..Disk::default()};
    for i in 0..40{
        disk.add("",&format!("quiet{i}"),1,0);
        disk.add(&format!("quiet{i}"),"data",0,4096);
    }
    disk.add("","project",1,0);
    disk.publish();
    let s=Arc::new(Session::new(#[cfg(target_os="macos")] false));
    let mut t=Tree::new("burst-source".into());
    t.access.device=Some((1,1));t.watch.status=1;
    let mut w=Watcher::attach(&s,std::ptr::dangling_mut(),disk.source.clone());
    // The first read of the whole source builds the map.
    s.changes.lock().unwrap().add(&[],true);
    settle(&mut w,&s,&mut t);
    assert_eq!((t.files,t.folders,t.size(0)),disk.totals());
    assert_eq!(t.watch.reads,42);

    // A burst: more new folders than the list of changes can hold.
    for i in 0..3000{
        let package=Disk::join("project",&format!("package{i}"));
        disk.add("project",&format!("package{i}"),1,0);
        disk.add(&package,"lib",1,0);
        disk.add(&Disk::join(&package,"lib"),"index",0,100);
    }
    disk.publish();
    {
        let mut q=s.changes.lock().unwrap();
        for i in 0..3000{
            q.add(&native("project"),false);
            q.add(&native(&Disk::join("project",&format!("package{i}"))),false);
            q.add(&native(&["project".into(),format!("package{i}"),"lib".into()].join(sep)),false);
        }
        assert_eq!(q.paths.get(&native("project")),Some(&true));
    }
    settle(&mut w,&s,&mut t);
    assert_eq!((t.files,t.folders,t.size(0)),disk.totals());
    assert_eq!((t.watch.status,t.watch.behind),(1,0));
    // Only the changed branch was read: the project, its packages and their folders.
    let branch=t.watch.reads-42;
    assert!((6001..=6010).contains(&branch),"{branch}");

    // Changes without notifications, then a report that some were lost.
    for i in 0..3000{if i%2==0{disk.remove("project",&format!("package{i}"));}}
    disk.remove("quiet7","data");
    disk.add("quiet7","grown",0,8192);
    disk.add(&["project","package1","lib"].join(sep),"extra",0,50);
    disk.publish();
    let reads=t.watch.reads;
    s.changes.lock().unwrap().add(&[],true);
    settle(&mut w,&s,&mut t);
    assert_eq!((t.files,t.folders,t.size(0)),disk.totals());
    assert_eq!((t.watch.status,t.watch.behind),(1,0));
    assert_eq!(t.watch.reads-reads,1+41+3000);
    assert_eq!(t.snapshot(0,0,NONE,1,0).info.errors,0);
}
#[test]
fn seek_opens_the_folder_when_the_map_has_it(){
    let sep=std::path::MAIN_SEPARATOR_STR;
    let s=Session::new(#[cfg(target_os="macos")] false);
    let mut t=Tree::new("root".into());
    assert!(t.apply(&record("A",0,1,0,1,1)));
    assert!(t.apply(&record("file",1,0,400,2,1)));
    let target=["root","A","B","C"].join(sep);
    assert_eq!(t.locate(&target),(1,false));
    assert_eq!(t.locate(&["root","A","file"].join(sep)),(1,false));
    assert_eq!(t.locate("root"),(0,true));
    assert_eq!(t.locate("elsewhere"),(0,true));
    *s.seek.lock().unwrap()=Some((target.clone(),5));
    // The nearest known folder is shown while the rest of the path is unread.
    assert!(follow_seek(&s,&t,false));
    assert_eq!((s.root.load(Acquire),s.page.load(Relaxed)),(1,0));
    assert!(t.apply(&record("B",1,1,0,3,1)));
    assert!(t.apply(&record("C",3,1,0,4,1)));
    assert!(!follow_seek(&s,&t,false));
    assert_eq!((s.root.load(Acquire),s.scope.load(Acquire),s.page.load(Relaxed)),(4,4,5));
    assert!(s.seek.lock().unwrap().is_none());
    // A folder that is gone leaves the view in the nearest one above.
    *s.seek.lock().unwrap()=Some((["root","A","B","missing"].join(sep),9));
    assert!(!follow_seek(&s,&t,true));
    assert_eq!((s.root.load(Acquire),s.page.load(Relaxed)),(3,0));
}
#[test]
fn a_frame_older_than_the_seek_is_not_its_answer(){
    extern "C" fn take(_:*mut std::ffi::c_void,_:*const Row,_:u32,_:*const u8){}
    let s=Session::new(#[cfg(target_os="macos")] false);
    let mut t=Tree::new("root".into());
    assert!(t.apply(&record("A",0,1,0,1,1)));
    let poll=||{
        let mut info=std::mem::MaybeUninit::<Info>::uninit();
        unsafe{live_poll(&s,NONE,info.as_mut_ptr(),std::ptr::null_mut(),take)}
    };
    queue_frame(&s,&mut t,1);
    assert_eq!(poll(),1);
    queue_frame(&s,&mut t,1);
    let path=["root","A"].join(std::path::MAIN_SEPARATOR_STR);
    unsafe{live_seek(&s,path.as_ptr(),path.len()as u32,0);}
    assert_eq!(poll(),0);
    assert!(!follow_seek(&s,&t,true));
    queue_frame(&s,&mut t,1);
    assert_eq!((poll(),s.root.load(Acquire)),(1,1));
}
