#[derive(Default)]
struct Access {
    #[cfg(windows)] system:[u64;4],
    snapshots:u64,before:u64,after:u64,
    occupied:u64,available:u64,reserve:u64,device:Option<(u64,u64)>,status:u32,recovered:u32,attempted:u32,new_denied:u32,
    done:std::collections::HashSet<u32>,failed:HashMap<u32,u32>,
}
#[cfg(windows)]
fn system_report(data:&[u8])->Option<[u64;4]>{
    if data.len()!=152||u64at(data,0)!=0x47504131{return None}
    let (allocated,used)=(u64at(data,64),u64at(data,72));
    let mft=u64at(data,112);
    // 1 = queried, 2 = measured MFT, 4 = VSS storage query succeeded.
    let mut values=[1,0,0,0];
    if u64at(data,8)==1{
        if mft!=u64::MAX&&mft>0{values[0]|=2;values[1]=mft;}
        if u64at(data,48)==0&&used<=allocated{values[0]|=4;values[2]=allocated;values[3]=used;}
    }
    Some(values)
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_retry(p:*const Session,id:u32,admin:u32){
    let s=unsafe{&*p};
    let mut job=s.retry.lock().unwrap();
    if job.is_some(){return}
    s.stop.store(false,Release);*job=Some((id,admin!=0,s.scope.load(Acquire)));
    s.revision.fetch_add(1,Release);
    if let Some(t)=s.wake.get(){t.unpark();}
}
impl Tree{
    fn reindex(&mut self){
        if !self.index.is_empty(){return}
        self.index=vec![0;((self.files as usize*2).clamp(4096,SLOTS)).next_power_of_two()];
        for i in 1..self.count{
            let k=self.kind(i);
            if k==0||(k==SHARED&&self.get(i).child==i){
                let lo=self.get(i).key;let hi=self.high.get(&i).copied().unwrap_or(0);
                if lo|hi!=0{self.lookup(i,lo,hi);}
            }
        }
    }
    fn remove_denial(&mut self,i:u32){
        if self.access.done.insert(i){
            let parent=self.get(i).parent;
            self.edit(parent).child=0;
            self.issues[3].retain(|&id|id!=i);
            self.denied-=1;self.mark_issue(parent,false);
            self.access.failed.remove(&i);
            self.access.recovered+=1;
        }
    }
    fn targets(&mut self,id:u32,scope:u32)->Vec<u32>{
        let mut targets=Vec::new();
        for &i in &self.issues[3]{
            if !self.under(i,scope)||(id!=NONE&&id!=i){continue}
            let p=self.get(i).parent;
            if self.get(p).child!=i||self.get(i).next!=0||!self.raw_name(i).0.is_empty(){
                self.access.failed.insert(i,0xffff0002);
            }else{targets.push(i);}
        }
        targets
    }
    fn request_bytes(&self,ids:&[u32],path:&std::ffi::OsStr)->Vec<u8>{
        #[cfg(windows)]
        let raw={use std::os::windows::ffi::OsStrExt;path.encode_wide().flat_map(u16::to_le_bytes).collect::<Vec<_>>()};
        #[cfg(not(windows))]
        let raw={use std::os::unix::ffi::OsStrExt;path.as_bytes().to_vec()};
        let (volume,root)=self.access.device.unwrap();
        let mut out=Vec::new();
        for v in [volume,root,self.count as u64,ids.len()as u64,raw.len()as u64]{out.extend(v.to_le_bytes())}
        out.extend(raw);
        for &id in ids{
            let p=self.get(id).parent;
            let rel=self.relative(p);
            for v in [p as u64,self.get(p).key,self.high.get(&p).copied().unwrap_or(0),rel.len()as u64]{out.extend(v.to_le_bytes())}
            out.extend(rel);
        }
        out
    }
}
fn retry(s:&Session,t:&mut Tree,path:&std::ffi::OsStr,id:u32,admin:bool,scope:u32){
    t.project();
    t.access.before=t.size(0);t.access.after=t.access.before;
    let jobs=t.targets(id,scope);
    let first_new=t.count;
    t.access.attempted=jobs.len()as u32;t.access.new_denied=0;
    t.access.recovered=0;t.access.status=1;
    if jobs.is_empty()||t.access.device.is_none(){t.access.status=6;return}
    queue_frame(s,t,0);
    #[cfg(not(test))]
    let mut cmd=Command::new(std::env::current_exe().unwrap());
    #[cfg(test)]
    let mut cmd=Command::new(std::env::var_os("DISK_TEST_READER").unwrap());
    cmd.arg(if admin{"--request-access"}else{"--retry"}).stdin(Stdio::piped()).stdout(Stdio::piped());
    #[cfg(target_os="macos")]
    if s.limited{cmd.arg("--limited");}
    #[cfg(windows)]{use std::os::windows::process::CommandExt;cmd.creation_flags(0x08000000);}
    let Ok(mut child)=cmd.spawn() else{t.access.status=4;return};
    PID.store(child.id(),Release);s.pid.store(child.id(),Release);
    let mut writer=child.stdin.take().unwrap();let mut reader=child.stdout.take().unwrap();
    let request=t.request_bytes(&jobs,path);
    #[cfg(windows)]
    let counters=admin&&id==NONE&&scope==0&&path.len()==3&&t.access.occupied!=0;
    #[cfg(windows)]
    let request={
        let mut message=request;
        if counters{message[31]|=128;t.access.system=[0;4];}
        message
    };
    #[cfg(windows)]
    let (report,reported)=mpsc::channel();
    let (tx,rx)=mpsc::sync_channel(4);
    // A worker may fill the return pipe before reading the next directory.
    // Keep draining replies even when the request exceeds the pipe capacity.
    thread::spawn(move||{let _=writer.write_all(&request);});
    thread::spawn(move||{
        #[cfg(windows)]
        if counters{
            let mut header=[0;152];
            if reader.read_exact(&mut header).is_err(){return}
            let Some(values)=system_report(&header)else{return};
            #[cfg(all(test,gap_admin))]
            tests::log_counters(&header);
            let _=report.send(values);
        }
        let mut seq=0;
        loop{
            let mut h=[0u8;16];
            if reader.read_exact(&mut h).is_err()||u32at(&h,0)!=0x31445347||u32at(&h,4)!=seq{return}
            seq+=1;
            let n=u32at(&h,8)as usize;
            if n>LIMIT{return}
            let mut data=vec![0;n];
            if reader.read_exact(&mut data).is_err()||tx.send((u32at(&h,12),data)).is_err(){return}
        }
    });
    let mut rev=s.revision.load(Acquire);let mut updated=Instant::now();
    let mut pos=0;
    let mut started=false;
    let mut first=t.count;
    while pos<jobs.len()&&!s.closed.load(Acquire)&&!s.stop.load(Acquire){
        let issue=jobs[pos];let parent=t.get(issue).parent;
        match rx.recv_timeout(Duration::from_millis(12)){
            Ok((code,data)) if data.is_empty()=>{
                if code!=0&&!started{t.access.failed.insert(issue,code);}
                else if code==0{t.remove_denial(issue);}
                else{break}
                pos+=1;first=t.count;started=false;
            }
            Ok((_,data))=>{
                // Reject cross-branch references. A retry can only append
                // to its selected folder or directories just added to it.
                let mut p=&data[..];
                while p.len()>=40{
                    let n=40+(u32at(p,36)>>16)as usize;let dst=u32at(p,32);
                    if n>p.len()||(dst!=parent&&dst<first){break}
                    p=&p[n..];
                }
                if !p.is_empty(){break}
                if !started{t.reindex();t.remove_denial(issue);started=true;}
                if !t.apply(&data){break}
            }
            Err(mpsc::RecvTimeoutError::Disconnected)=>break,
            Err(_)=>{}
        }
        let v=s.revision.load(Acquire);
        if rev!=v||((started||pos>0)&&updated.elapsed().as_millis()>=125){
            rev=v;updated=Instant::now();queue_frame(s,t,0);
        }
    }
    drop(rx);
    if s.closed.load(Acquire)||s.stop.load(Acquire)||started{let _=child.kill();}
    let exit=child.wait().ok().and_then(|r|r.code());
    let _=PID.compare_exchange(child.id(),0,Relaxed,Relaxed);s.pid.store(0,Release);
    if t.watch.status!=1{t.index=vec![];t.overflow=HashMap::new();}
    t.access.status=if s.stop.load(Acquire){5}else{match exit{
        Some(0) if pos==jobs.len()=>2,Some(8)=>3,Some(7)=>7,Some(11)=>8,_=>4,
    }};
    #[cfg(windows)]
    if t.access.status==2&&let Ok(values)=reported.try_recv(){t.access.system=values;}
    if started{
        // The interruption happened after some records were received.
        let parent=t.get(jobs[pos]).parent;
        let mut p=[0u8;40];p[32..36].copy_from_slice(&parent.to_le_bytes());p[36]=6;
        t.apply(&p);
    }
    if !s.closed.load(Acquire)&&!s.stop.load(Acquire)&&!t.verify.pending.is_empty(){
        t.verify.replay=[0;3];t.verify.old_min=0;
        check_sizes(s,t,path);
    }
    // Exclude pre-existing denials, including unrelated branches, from the new count.
    t.access.new_denied=t.issues[3].iter().filter(|&&i|i>=first_new).count()as u32;
    t.project();t.access.after=t.size(0);
}
