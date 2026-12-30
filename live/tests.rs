use super::*;
include!("update-tests.rs");
include!("watch-tests.rs");
include!("allocation-tests.rs");
#[cfg(all(windows,gap_admin))]
include!("gap-admin.rs");

#[test]
#[cfg(windows)]
fn windows_storage_is_context_only(){
    let mut data=[0u8;152];
    assert!(system_report(&data).is_none());
    for (at,v) in [(0,0x47504131u64),(8,1),(64,7281311744),(72,6937690112),(112,3906732032)]{
        data[at..at+8].copy_from_slice(&v.to_le_bytes());
    }
    let mut t=Tree::new("C:\\".into());
    assert!(t.apply(&record("test",0,0,128,1,0)));
    t.access.system=system_report(&data).unwrap();
    let f=t.snapshot(ISSUES,0,NONE,1,0);
    assert_eq!(f.info.system,[7,3906732032,7281311744,6937690112]);
    assert_eq!(f.info.total,128);
    data[64..72].fill(0);
    assert_eq!(system_report(&data),Some([3,3906732032,0,0]));
    data[112..120].fill(255);data[48]=5;
    assert_eq!(system_report(&data),Some([1,0,0,0]));
    assert!(system_report(&data[..128]).is_none());
}
#[test]
fn nested_summary_and_retry_stay_in_branch() {
    let mut t=Tree::new("root".into());
    for (name,parent,k,size,key) in [
        ("A",0,1,0,1),("B",0,1,0,2),("deep",1,1,0,3),("file",3,0,900,4),
        ("locked",1,1,0,5),("",5,3,0,0),("",2,3,0,0),("link",3,2,0,8)
    ]{assert!(t.apply(&record(name,parent,k,size,key,0)));}
    let root=t.snapshot(0,0,NONE,1,0);
    assert_eq!(root.info.errors,3);
    let file=root.rows.iter().find(|r|r.level==3&&r.id==4).unwrap();
    assert_eq!((file.branch,file.lo),(1,4));
    assert_eq!(t.snapshot(1,0,NONE,1,0).info.errors,2);
    assert_eq!(t.snapshot(2,0,NONE,1,0).info.errors,1);
    let summary=t.scoped(ISSUES,0,NONE,1,0,1,4,NONE);
    assert_eq!((summary.info.count,summary.info.denied),(2,1));
    let denied=t.scoped(FILTER+3,0,NONE,1,0,1,4,NONE);
    assert_eq!((denied.info.count,denied.rows[1].id),(1,6));
    assert_eq!(t.targets(NONE,1),vec![6]);
    assert!(t.targets(7,1).is_empty());
    t.remove_denial(6);
    assert_eq!(t.snapshot(1,0,NONE,1,0).info.errors,1);
    assert_eq!(t.targets(NONE,0),vec![7]);
    assert_eq!(t.snapshot(0,0,NONE,1,0).info.errors,2);
}

fn native(s:&str)->Vec<u8>{
    #[cfg(windows)]
    {s.encode_utf16().flat_map(u16::to_le_bytes).collect()}
    #[cfg(not(windows))]
    {s.as_bytes().to_vec()}
}
fn record(s:&str,parent:u32,k:u16,size:u64,lo:u64,hi:u64)->Vec<u8>{
    let name=native(s);
    let mut p=Vec::new();
    for v in [size,size,lo,hi]{p.extend(v.to_le_bytes());}
    p.extend(parent.to_le_bytes());p.extend(k.to_le_bytes());
    p.extend((name.len() as u16).to_le_bytes());p.extend(name);p
}
#[test]
fn owner_changes_and_128_bit_id(){
    let mut t=Tree::new("volume".into());
    assert!(t.apply(&record("A",0,1,0,0,0)));
    assert!(t.apply(&record("B",0,1,0,0,0)));
    assert!(t.apply(&record("deep",1,1,0,0,0)));
    assert!(t.apply(&record("a",3,0,900,42,23)));
    assert!(t.apply(&record("b",1,0,900,42,23)));
    assert_eq!(t.size(1|COMMON),900);
    assert!(t.apply(&record("c",2,0,900,42,23)));
    assert!(t.apply(&record("other",3,0,1200,42,24)));
    assert_eq!((t.size(0),t.size(COMMON),t.size(1|COMMON),t.repeats),(2100,900,0,2));
    assert_eq!(t.snapshot(COMMON,0,NONE,1,0).info.count,1);
    assert_eq!(t.snapshot(5,0,NONE,1,0).info.count,3);
    assert_eq!(t.groups[&4].links,vec![4,5,6]);
    assert_eq!(t.path(4),["volume","A","deep","a"].join(std::path::MAIN_SEPARATOR_STR));
}
#[test]
fn compact_names(){
    let mut t=Tree::new("root".into());
    let generate=|i:u32| match i%4{
        0=>format!("a long series - Café_{i}"),
        1=>format!("a long series - name_{i}"),
        2=>format!("a long series - name_{i}🚀"),
        _=>format!("a long series - name_{i}.txt")
    };
    for i in 1..=33000{assert!(t.apply(&record(&generate(i),0,1,0,0,0)));}
    for i in (1..=33000).rev(){assert_eq!(t.name(i),generate(i));}
}
#[test]
fn bad_batch_is_atomic(){
    let mut t=Tree::new("root".into());
    let mut bad=record("valid",0,1,0,0,0);
    bad.extend(record("bad",9,0,55,2,4));
    assert!(!t.apply(&bad));assert_eq!(t.count,1);
    assert!(!t.apply(&bad[..39]));
    assert!(t.apply(&record("denied",0,3,0,0,0)));
    assert_eq!(t.snapshot(ISSUES,0,NONE,1,0).info.count,1);
    assert_eq!(t.denied,1);
}
#[test]
fn sectors_fit(){
    let mut t=Tree::new("root".into());
    for i in 1..=2000{assert!(t.apply(&record("a",0,0,i,i,1)));}
    let frame=t.snapshot(0,48,NONE,1,0);
    let arcs=frame.rows.iter().filter(|a|a.level==1).collect::<Vec<_>>();
    assert!((arcs.last().unwrap().b-1.).abs()<1e-8);
    for a in arcs.windows(2){assert_eq!(a[0].b,a[1].a);}
    assert_eq!(frame.info.count,2000);
    assert_eq!(frame.rows[1].size,1952);
}



#[test]
fn conflicts_ignore_arrival_order(){
    for (sizes,previous) in [([100,200,200],2),([200,100,200],2),([200,200,100],1)]{
        let mut t=Tree::new("root".into());
        assert!(t.apply(&record("dir",0,1,0,0,0)));
        assert!(t.apply(&record("nested",1,1,0,0,0)));
        for (j,size) in sizes.into_iter().enumerate(){
            assert!(t.apply(&record(&format!("file {j}"),if j==0{2}else{1},0,size,9,12)));
        }
        t.replay();
        assert_eq!(t.verify.replay,[previous,2,1]);
        assert_eq!(t.snapshot(ISSUES,0,NONE,1,0).info.errors,1);
        assert_eq!(t.size(0),0);
        t.confirm(3,Err(3));
        assert_eq!(t.snapshot(3,0,NONE,1,0).rows[0].extra,4);
        assert_eq!(t.snapshot(FILTER+8,0,NONE,1,0).info.count,1);
        t.confirm(3,Ok(175));t.confirm(3,Ok(175));
        assert_eq!(t.size(0),175);
        assert_eq!(t.size(1|COMMON),175);
        assert_eq!(t.size(2),0);
        assert_eq!(t.snapshot(ISSUES,0,NONE,1,0).info.errors,0);
        assert_eq!(t.verify.checked,1);
        assert_eq!(t.requests().len(),0);
    }
}
#[test]
fn reason_counts_and_paths(){
    let mut t=Tree::new("test".into());
    assert!(t.apply(&record("Path",0,1,0,0,0)));
    for k in 2..=7{
        for _ in 0..k{
            assert!(t.apply(&record("child",1,k,0,0,0)));
        }
        let f=t.snapshot(FILTER+k as u32,0,NONE,1,0);
        assert_eq!(f.info.count,k as u32);
        assert_eq!(f.info.parent,ISSUES);
    }
    let f=t.snapshot(ISSUES,0,NONE,1,0);
    assert_eq!((f.info.errors,f.info.denied,f.info.count),(27,3,6));
    assert_eq!(f.rows[1].id,FILTER+3);
    assert_eq!(t.relative(2),native(&format!("Path{}child",std::path::MAIN_SEPARATOR)));
    assert!(t.apply(&record("",1,3,0,0,0)));
    assert_eq!(t.path(t.count-1),t.path(1));
}
#[test]
fn separate_groups_sorted_by_bytes(){
    let mut t=Tree::new("root".into());
    for (i,v) in [5,9,5,9,5].into_iter().enumerate(){
        assert!(t.apply(&record(&format!("file {i}"),0,0,v,v,13)));
    }
    let f=t.snapshot(COMMON,0,NONE,1,0);
    assert_eq!(f.info.count,2);
    assert_eq!(f.info.size,14);
    assert_eq!((f.rows[1].size,f.rows[1].extra),(9,2));
    assert_eq!((f.rows[3].size,f.rows[3].extra),(5,3));
}
#[test]
fn retry_one_then_remaining(){
    let Some(exe)=std::env::var_os("DISK_TEST_READER") else{return};
    use std::fs;
    let dir=std::env::temp_dir().join(format!("disk-access-{}",std::process::id()));
    fs::create_dir(&dir).unwrap();
    let dir=fs::canonicalize(dir).unwrap();
    #[cfg(windows)] let dir=std::path::PathBuf::from(dir.to_str().unwrap().trim_start_matches(r"\\?\"));
    let mut t=Tree::new(dir.to_string_lossy().into_owned());
    for name in ["one","two","three"]{fs::create_dir(dir.join(name)).unwrap();}
    // Get the real folder identities, then reproduce the original empty denial records.
    let mut child=Command::new(exe).arg("--reader").arg(&dir).stdin(Stdio::piped()).stdout(Stdio::piped()).spawn().unwrap();
    let mut r=child.stdout.take().unwrap();let mut head=[0;48];r.read_exact(&mut head).unwrap();
    t.access.device=Some((u64at(&head,0),u64at(&head,8)));
    loop{
        let mut h=[0;16];r.read_exact(&mut h).unwrap();
        let mut data=vec![0;u32at(&h,8)as usize];
        if data.is_empty(){break}
        r.read_exact(&mut data).unwrap();assert!(t.apply(&data));
    }
    assert!(child.wait().unwrap().success());
    assert_eq!(t.count,4);
    for id in 1..4{assert!(t.apply(&record("",id,3,0,0,0)));}
    let folder=|id:u32|dir.join(t.name(id));
    let a=folder(1);let b=folder(2);let c=folder(3);
    fs::write(a.join("number"),[7u8;8192]).unwrap();
    fs::create_dir(b.join("sub")).unwrap();
    fs::hard_link(a.join("number"),b.join("sub").join("alias")).unwrap();
    fs::rename(&c,dir.join("old")).unwrap();fs::create_dir(&c).unwrap();
    #[cfg(target_os="macos")] let s=Session::new(false);
    #[cfg(not(target_os="macos"))] let s=Session::new();
    t.index.clear();
    retry(&s,&mut t,dir.as_os_str(),4,false,0);
    assert_eq!((t.access.status,t.denied,t.files,t.access.recovered),(2,2,1,1));
    assert_eq!((t.access.attempted,t.access.new_denied),(1,0));
    let before=t.size(0);assert!(before>0);
    assert_eq!((t.access.before,t.access.after),(0,before));
    retry(&s,&mut t,dir.as_os_str(),NONE,false,0);
    assert_eq!((t.denied,t.files,t.repeats,t.size(0)),(1,2,1,before));
    assert_eq!((t.access.before,t.access.after),(before,before));
    assert_eq!(t.access.failed[&6],0xffff0001);
    assert_eq!(t.issues[3],vec![6]);
    assert_eq!((t.access.attempted,t.access.recovered,t.access.new_denied),(2,1,0));
    #[cfg(target_os="macos")]
    {
        use std::os::unix::fs::PermissionsExt;
        let mut nested=Tree::new(dir.to_string_lossy().into_owned());
        nested.access.device=t.access.device;
        let (lo,hi)=t.identity(1);
        assert!(nested.apply(&record(&t.name(1),0,1,0,lo,hi)));
        assert!(nested.apply(&record("",1,3,0,13,0)));
        let hidden=a.join("nested-denied");
        fs::create_dir(&hidden).unwrap();
        fs::set_permissions(&hidden,fs::Permissions::from_mode(0)).unwrap();
        retry(&s,&mut nested,dir.as_os_str(),2,false,0);
        fs::set_permissions(&hidden,fs::Permissions::from_mode(0o700)).unwrap();
        let info=nested.snapshot(ISSUES,0,NONE,1,0).info;
        assert_eq!((info.retry,info.retry_count,info.recovered,info.new_denied,info.denied),(2,1,1,1,1));
        retry(&s,&mut nested,dir.as_os_str(),NONE,false,0);
        fs::remove_dir(hidden).unwrap();
        assert_eq!((nested.access.recovered,nested.access.new_denied,nested.denied),(1,0,0));
    }
    #[cfg(windows)]
    {
        // Exercise both pipe buffers using synthetic denials of a single real directory.
        let mut many=Tree::new(dir.to_string_lossy().into_owned());
        many.access.device=t.access.device;
        let name=t.name(1);
        let (lo,hi)=t.identity(1);
        for _ in 0..2048{
            let parent=many.count;
            assert!(many.apply(&record(&name,0,1,0,lo,hi)));
            assert!(many.apply(&record("",parent,3,0,0,0)));
        }
        retry(&s,&mut many,dir.as_os_str(),NONE,false,0);
        assert_eq!((many.access.status,many.access.recovered,many.denied,many.size(0)),(2,2048,0,before));
    }
    for file in [a.join("number"),b.join("sub").join("alias")]{fs::remove_file(file).unwrap();}
    for child in [a,b.join("sub"),b,c,dir.join("old"),dir]{fs::remove_dir(child).unwrap();}
}
#[test]
fn rings_follow_the_window(){
    // Eight folders one inside another, with a file at the bottom.
    let mut t=Tree::new("root".into());
    for i in 0..8{assert!(t.apply(&record("d",i,1,0,100+i as u64,0)));}
    assert!(t.apply(&record("f",8,0,512,1,0)));
    let deepest=|rings|t.scoped(0,0,NONE,1,0,0,rings,NONE).rows.iter().filter(|r|(1..=RINGS).contains(&r.level)).map(|r|r.level).max().unwrap();
    assert_eq!((deepest(4),deepest(5),deepest(6),deepest(9),deepest(0)),(4,5,6,6,1));
    assert_eq!(t.snapshot(0,0,NONE,1,0).info.rings,4);
    let f=t.scoped(0,0,NONE,1,0,0,6,NONE);
    assert_eq!(f.info.rings,6);
    // The other rows keep away from the levels of the rings.
    assert!(f.rows.iter().any(|r|r.level==PATH_ROW)&&f.rows.iter().any(|r|r.level==TRAIL_ROW));
    assert!(f.rows.iter().all(|r|r.level<=RINGS||r.level>=PATH_ROW));
}
#[test]
fn unreadable_folders_are_marked_and_counted(){
    let mut t=Tree::new("root".into());
    for (name,parent,k,size,key) in [
        ("A",0,1,0,1),("B",0,1,0,2),("inner",1,1,0,3),("a.bin",3,0,900,4),("b.bin",1,0,100,5),
        ("locked",3,1,0,6),("",6,3,0,0),("c.bin",2,0,50,7),("one",2,0,300,9),("two",2,0,300,9)
    ]{assert!(t.apply(&record(name,parent,k,size,key,0)));}
    let mark=|f:&Frame,id:u32|f.rows.iter().find(|r|r.id==id&&(1..=RINGS).contains(&r.level)).map(|r|r.extra&4);
    // The folder under the pointer tells its files, shared ones too, and what could not be read in it.
    let f=t.scoped(0,0,NONE,1,0,0,6,1);
    assert_eq!((mark(&f,1),mark(&f,3),mark(&f,2)),(Some(4),Some(4),Some(0)));
    assert_eq!((f.info.spot,f.info.spot_files,f.info.spot_blocked),(1,2,1));
    let f=t.scoped(0,0,NONE,1,0,0,6,2);
    assert_eq!((f.info.spot,f.info.spot_files,f.info.spot_blocked),(2,3,0));
    // So does a folder that has no sector of its own on the map.
    let f=t.scoped(0,0,NONE,1,0,0,6,6);
    assert_eq!((mark(&f,6),f.info.spot,f.info.spot_files,f.info.spot_blocked),(None,6,0,1));
    // A file, nothing at all and a report have no such numbers, and a sector kept on the map is not a folder to count.
    for (root,anchor,spot) in [(0,NONE,4),(0,NONE,NONE),(0,NONE,0),(ISSUES,NONE,1),(0,1,NONE)]{
        assert_eq!(t.scoped(root,0,anchor,1,0,0,6,spot).info.spot,NONE);
    }
    // During a scan the files of the same folder are not counted again at once.
    assert_eq!(t.scoped(0,0,NONE,0,0,0,6,1).info.spot_files,2);
    assert!(t.apply(&record("late",1,0,10,11,0)));
    assert_eq!(t.scoped(0,0,NONE,0,0,0,6,1).info.spot_files,2);
    assert_eq!(t.scoped(0,0,NONE,1,0,0,6,1).info.spot_files,3);
    // Once the folder is read, the mark goes away.
    t.remove_denial(7);
    let f=t.scoped(0,0,NONE,1,0,0,6,1);
    assert_eq!((mark(&f,1),mark(&f,3),f.info.spot_blocked),(Some(0),Some(0),0));
}
