#[derive(Default)]
struct Verification {
    // A disputed file is absent from totals until the OS confirms its size.
    pending:HashMap<u32,u32>, checked:u32, added:u64, old_min:u64,
    replay:[u32;3], checking:bool,
}

impl Tree {
    fn relative(&self,mut i:u32)->Vec<u8>{
        let mut parts=Vec::new();
        while i!=0{
            let (raw,compact)=self.raw_name(i);
            if compact {parts.push(raw.into_iter().flat_map(|x|[x,0]).collect())}else{parts.push(raw)}
            i=self.get(i).parent;
        }
        #[cfg(windows)] let sep=&[92u8,0][..];
        #[cfg(not(windows))] let sep=&[47u8][..];
        parts.reverse();parts.join(sep)
    }
    fn replay(&mut self){
        // Compare three orders of the same names using the first prototype's rule.
        fn old_count(sizes:&[u64])->u32{
            let mut current=sizes[0];let mut count=0;
            for &v in &sizes[1..]{if v!=current{count+=1;current=current.min(v);}}
            count
        }
        for &id in self.verify.pending.keys(){
            let mut sizes:Vec<_>=self.groups[&id].links.iter().map(|&i|self.get(i).size).collect();
            self.verify.replay[0]+=old_count(&sizes);
            sizes.sort_unstable();
            self.verify.replay[1]+=old_count(&sizes);
            self.verify.old_min+=sizes[0];
            sizes.reverse();
            self.verify.replay[2]+=old_count(&sizes);
        }
    }
    fn confirm(&mut self,id:u32,result:Result<u64,u32>){
        if !self.verify.pending.contains_key(&id){return}
        match result{
            Ok(size) if self.get(0).size.checked_add(size).is_some()=>{
                if self.clones.meta.contains_key(&id){self.clones.dirty=true;}
                let g=self.groups.get_mut(&id).unwrap();
                let owner=g.owner;g.bytes=size;
                *self.common.entry(owner).or_default()+=size;
                self.adjust(owner,size,true);self.verify.pending.remove(&id);
                self.verify.checked+=1;self.verify.added+=size;
            }
            Err(code)=>{self.verify.pending.insert(id,code);}
            _=>{self.verify.pending.insert(id,1);}
        }
    }
    fn requests(&self)->Vec<(u32,u64,u64,Vec<Vec<u8>>)>{
        self.verify.pending.keys().map(|&id|{
            let names=self.groups[&id].links.iter().map(|&i|self.relative(i)).collect();
            (id,self.get(id).key,self.high.get(&id).copied().unwrap_or(0),names)
        }).collect()
    }
}
fn check_sizes(s:&Session,t:&mut Tree,root:&std::ffi::OsStr)->bool{
    t.replay();
    if t.verify.pending.is_empty(){return true}
    t.verify.checking=true;
    queue_frame(s,t,0);
    #[cfg(not(all(test,gap_admin)))]
    let mut cmd=Command::new(std::env::current_exe().unwrap());
    #[cfg(all(test,gap_admin))]
    let mut cmd=Command::new(std::env::var_os("DISK_TEST_READER").unwrap());
    cmd.arg("--verify").arg(root).stdin(Stdio::piped()).stdout(Stdio::piped());
    #[cfg(windows)]{
        use std::os::windows::process::CommandExt;
        cmd.creation_flags(0x08000000);
    }
    let Ok(mut helper)=cmd.spawn() else{t.verify.checking=false;return true};
    s.pid.store(helper.id(),Release);PID.store(helper.id(),Release);
    let mut write=helper.stdin.take().unwrap();let mut read=helper.stdout.take().unwrap();
    let jobs=t.requests();
    let (tx,rx)=mpsc::sync_channel(16);
    thread::spawn(move||{
        for (key,lo,hi,paths) in jobs{
            let mut value=None;
            let mut failure=0;
            let n=paths.len() as u32;
            for path in paths{
                let mut query=Vec::with_capacity(24+path.len());
                for x in [lo,hi,path.len()as u64]{query.extend(x.to_le_bytes())}
                query.extend(path);
                let mut reply=[0u8;16];
                if write.write_all(&query).is_err()||read.read_exact(&mut reply).is_err(){return}
                let code=u32at(&reply,8);
                if code!=0{failure=code;break}
                let size=u64at(&reply,0);
                if u32at(&reply,12)<n||value.is_some_and(|old|old!=size){failure=3;break}
                value=Some(size);
            }
            let result=if failure==0{value.ok_or(1)}else{Err(failure)};
            if tx.send((key,result)).is_err(){return}
        }
    });
    let mut rev=s.revision.load(Acquire);
    let mut last=Instant::now();let mut updated=Instant::now();
    let mut stopped=false;let mut changed=false;
    loop{
        if s.stop.load(Acquire)||s.closed.load(Acquire){stopped=true;break}
        match rx.recv_timeout(Duration::from_millis(10)){
            Ok((id,result))=>{t.confirm(id,result);last=Instant::now();changed=true;}
            Err(mpsc::RecvTimeoutError::Disconnected)=>break,
            Err(_)=>if last.elapsed().as_secs()>=5{break}
        }
        let v=s.revision.load(Acquire);
        if v!=rev||(changed&&updated.elapsed().as_millis()>100){
            rev=v;changed=false;updated=Instant::now();queue_frame(s,t,0);
        }
    }
    drop(rx);
    if stopped||!t.verify.pending.is_empty(){let _=helper.kill();}
    let _=helper.wait();
    let _=PID.compare_exchange(helper.id(),0,Relaxed,Relaxed);s.pid.store(0,Release);
    t.verify.checking=false;
    !stopped
}
