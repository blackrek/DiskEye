fn remove(t:&mut Tree,id:u32,bin:&str)->bool{
    let r=Removal{id,serial:1,lo:t.get(id).key,hi:t.high.get(&id).copied().unwrap_or(0),
        occupied:1000,available:125,destination:bin.to_owned()};
    t.apply_removal(&r)
}

#[test]
fn deletion_only_changes_one_branch_and_related_links(){
    let mut t=Tree::new("root".into());
    for (name,parent,k,size,key) in [
        ("A",0,1,0,1),("B",0,1,0,2),("child",1,1,0,3),("only",3,0,700,4),
        ("first",3,0,300,5),("other",2,0,300,5),("unrelated",2,0,100,7),
        ("second",1,0,300,5),("local",3,0,50,9),("local2",1,0,50,9)
    ]{assert!(t.apply(&record(name,parent,k,size,key,42)));}
    let before=t.path(7);
    assert_eq!((t.size(0),t.size(1),t.size(2),t.files,t.repeats),(1150,750,100,7,3));
    assert!(!t.apply_removal(&Removal{id:1,lo:1,hi:41,..Default::default()}));
    assert!(remove(&mut t,1,""));
    assert_eq!((t.size(0),t.size(2),t.files,t.folders,t.repeats,t.logical),(400,400,2,1,0,400));
    assert_eq!(t.resolve_view(4),0);
    assert_eq!(t.resolve_view(COMMON),0);
    assert_eq!(t.groups.len(),0);
    assert_eq!(t.kind(6),0);
    assert_eq!(t.path(7),before);
    assert!(!remove(&mut t,1,""));
    t.reindex();
    assert!(t.apply(&record("rediscovered",2,0,300,5,42)));
    assert_eq!(t.size(0),400);
    assert_eq!(t.groups[&6].links,vec![6,11]);
}
#[test]
fn a_remaining_group_can_change_owner_and_key(){
    let mut t=Tree::new("root".into());
    for (s,p,k,n,key) in [("A",0,1,0,1),("B",0,1,0,2),("a",1,0,80,7),("b",2,0,80,7),("c",2,0,80,7)]{
        assert!(t.apply(&record(s,p,k,n,key,3)));
    }
    assert!(remove(&mut t,3,""));
    assert_eq!((t.size(0),t.size(COMMON),t.size(2|COMMON),t.repeats),(80,0,80,1));
    assert_eq!(t.groups[&4].links,vec![4,5]);
    assert_eq!(t.snapshot(5,0,NONE,1,0).info.count,2);
    assert!(remove(&mut t,4,""));
    assert_eq!((t.kind(5),t.size(5),t.size(2),t.size(0)),(0,80,80,80));
    assert!(remove(&mut t,5,""));
    assert_eq!((t.size(0),t.logical,t.files),(0,0,0));
}
#[test]
fn recycle_preserves_volume_and_shared_owner(){
    let mut t=Tree::new("root".into());
    t.access.occupied=1000;t.access.available=100;
    for (s,p,k,n,key) in [("A",0,1,0,1),("deep",1,1,0,2),("a",2,0,80,7),("b",1,0,80,7),
        ("nested",2,0,600,8),("bin",0,1,0,6)]{
        assert!(t.apply(&record(s,p,k,n,key,0)));
    }
    let moved=["root","bin","saved"].join(std::path::MAIN_SEPARATOR_STR);
    assert!(remove(&mut t,2,&moved));
    assert_eq!(t.path(2),moved);
    assert!(t.under(5,6)&&!t.under(5,1));
    assert_eq!((t.size(0),t.size(1),t.size(6),t.size(COMMON)),(680,0,600,80));
    assert_eq!(t.access.available,125);
    assert!(!remove(&mut t,5,""));
    assert_eq!(t.snapshot(6,0,NONE,1,0).rows[1].lo,0);
}
#[test]
fn link_removal_and_variable_logical_lengths(){
    let mut t=Tree::new("root".into());
    assert!(t.apply(&record("A",0,1,0,1,0)));
    assert!(t.apply(&record("pointer",1,2,0,2,0)));
    let mut big=record("sparse",1,0,4096,3,0);
    big[8..16].copy_from_slice(&(1u64<<40).to_le_bytes());
    assert!(t.apply(&big));
    assert!(remove(&mut t,2,""));
    assert_eq!((t.snapshot(1,0,NONE,1,0).info.errors,t.size(0),t.logical),(0,4096,1<<40));
    assert!(remove(&mut t,1,""));
    assert_eq!((t.logical,t.size(0),t.files),(0,0,0));
}
#[test]
fn a_folder_with_links_and_denials_is_removed_whole(){
    let mut t=Tree::new("root".into());
    for (s,p,k,n,key) in [("A",0,1,0,1),("B",0,1,0,2),("sub",1,1,0,3),("link",3,2,0,4),("file",3,0,70,5),("keep",2,0,30,6),("other",2,2,0,7)]{
        assert!(t.apply(&record(s,p,k,n,key,0)));
    }
    let mut denied=[0u8;40];denied[32..36].copy_from_slice(&3u32.to_le_bytes());denied[36]=3;
    assert!(t.apply(&denied));
    assert_eq!((t.missed[&0],t.missed[&1],t.denied),(3,2,1));
    assert!(remove(&mut t,1,""));
    assert_eq!((t.size(0),t.files,t.folders,t.denied,t.missed[&0]),(30,1,1,0,1));
    assert!(t.issues[3].is_empty());
    assert_eq!(t.issues[2],vec![7]);
}
#[test]
fn only_folders_with_outside_content_are_marked(){
    let mut t=Tree::new("root".into());
    for (s,p,k,key) in [("A",0,1,1),("B",0,1,2),("deep",1,1,3),("cloud",3,4,4),("link",2,2,5)]{
        assert!(t.apply(&record(s,p,k,0,key,0)));
    }
    let f=t.snapshot(0,0,NONE,1,0);
    let mark=|id|f.rows.iter().find(|r|r.id==id&&r.level==0).unwrap().extra&2;
    assert_eq!((mark(1),mark(2)),(2,0));
}
#[test]
fn measured_disk_updates_its_balance_only(){
    let mut t=Tree::new("root".into());
    t.measured([900,100,5]);
    assert_eq!((t.access.occupied,t.access.available,t.access.reserve),(0,0,0));
    t.access.occupied=1000;t.access.available=100;
    t.measured([900,200,5]);
    assert_eq!((t.access.occupied,t.access.available,t.access.reserve),(900,200,5));
}
