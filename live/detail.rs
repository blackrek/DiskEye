// Slow path for the selected branch only. The helper never reads file data.
// Jobs are bounded so the UI can keep navigating, stop or switch sources.
#[repr(C)]
#[derive(Default,Clone,Copy)]
struct DetailInfo{extra:u64,scope:u32,state:u32,checked:u32,failed:u32,count:u32,skipped:u32}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn live_detail(p:*const Session,id:u32){
    let s=unsafe{&*p};
    s.stop.store(false,Release);
    s.detail.store(id,Release);
    s.revision.fetch_add(1,Release);
    if let Some(t)=s.wake.get(){t.unpark()}
}
fn refine(s:&Session,t:&mut Tree,root:&std::ffi::OsStr,id:u32){
    if id>=t.count||!matches!(t.kind(id),DIR|0|SHARED){return}
    #[cfg(not(windows))]
    if t.kind(id)==DIR{return}
    t.access.status=0;
    t.detail=DetailInfo{scope:id,state:1,skipped:t.missed.get(&id).copied().unwrap_or(0),..Default::default()};
    queue_frame(s,t,0);
    let mut cmd=Command::new(std::env::current_exe().unwrap());
    cmd.arg("--details").arg(root).stdin(Stdio::piped()).stdout(Stdio::piped());
    #[cfg(windows)]{
        use std::os::windows::process::CommandExt;cmd.creation_flags(0x08000000);
    }
    let Ok(mut child)=cmd.spawn()else{t.detail.state=4;return};
    PID.store(child.id(),Release);s.pid.store(child.id(),Release);
    let mut input=child.stdin.take().unwrap();let mut output=child.stdout.take().unwrap();
    let (tx,rx)=mpsc::sync_channel::<(u32,Vec<u8>)>(32);
    let (answer,results)=mpsc::sync_channel(32);
    thread::spawn(move||{
        for (i,q) in rx{
            let mut data=[0;32];
            if input.write_all(&q).is_err()||output.read_exact(&mut data).is_err()||answer.send((i,data)).is_err(){return}
        }
    });
    let mut seen=HashSet::new();
    let mut cursor=Some(id);
    let mut outstanding=0;
    let mut rev=s.revision.load(Acquire);
    let mut last=Instant::now();let mut updated=last;
    let mut state=2;
    'scan:while cursor.is_some()||outstanding>0{
        if s.closed.load(Acquire)||s.stop.load(Acquire){state=3;break}
        for _ in 0..512{
            if outstanding>=32{break}
            let Some(i)=cursor else{break};
            let k=t.kind(i);
            cursor=if k==DIR&&t.get(i).child!=0{Some(t.get(i).child)}else{
                let mut at=i;
                while at!=id&&t.get(at).next==0{at=t.get(at).parent;}
                if at==id{None}else{Some(t.get(at).next)}
            };
            if !matches!(k,0|SHARED){continue}
            if k==SHARED{
                let first=t.get(i).child;
                if !seen.insert(first){continue}
                if t.verify.pending.contains_key(&first){t.detail.failed+=1;continue}
            }
            let (lo,hi)=t.identity(i);
            if lo|hi==0{t.detail.failed+=1;continue}
            let rel=t.relative(i);
            let mut q=Vec::with_capacity(24+rel.len());
            for x in [lo,hi,rel.len()as u64]{q.extend(x.to_le_bytes());}
            q.extend(rel);
            if tx.send((i,q)).is_err(){state=4;break 'scan}
            if outstanding==0{last=Instant::now()}
            outstanding+=1;
        }
        if outstanding>0{
            match results.recv_timeout(Duration::from_millis(15)){
                Ok((i,data))=>{
                    outstanding-=1;last=Instant::now();
                    let allocated=u64at(&data,0);let extra=u64at(&data,8);let length=u64at(&data,16);
                    let mut valid=u32at(&data,24)==0&&length==t.logical_size(i);
                    #[cfg(windows)]
                    if valid{
                        valid=extra<=allocated&&t.resize_entry(i,allocated,length).is_ok();
                        if valid{
                            let key=t.identity(i);
                            if extra>0{t.named.insert(key,extra);}else{t.named.remove(&key);}
                        }
                    }
                    #[cfg(not(windows))]
                    {valid&=allocated==t.get(i).size;}
                    if valid{
                        t.detail.checked+=1;t.detail.extra=t.detail.extra.saturating_add(extra);
                        t.detail.count=t.detail.count.saturating_add(u32at(&data,28));
                    }else{t.detail.failed+=1;}
                }
                Err(mpsc::RecvTimeoutError::Disconnected)=>{state=4;break}
                Err(_)=>if last.elapsed()>=Duration::from_secs(5){state=4;break},
            }
        }
        let v=s.revision.load(Acquire);
        if v!=rev||updated.elapsed()>=Duration::from_millis(180){
            rev=v;updated=Instant::now();queue_frame(s,t,0);
        }
    }
    drop(tx);drop(results);
    if state!=2{let _=child.kill();}
    if !child.wait().is_ok_and(|x|x.success())&&state==2{state=4}
    let _=PID.compare_exchange(child.id(),0,Relaxed,Relaxed);s.pid.store(0,Release);
    t.detail.state=state;
}
