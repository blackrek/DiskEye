fn cloned(name:&str,parent:u32,id:u64,allocated:u64,data:u64,refs:u32)->Vec<u8>{
    let mut r=record(name,parent,256,allocated,id,0);
    let n=(r.len()-40+24) as u16;
    r[38..40].copy_from_slice(&n.to_le_bytes());
    let path=r.split_off(40);
    r.extend(777u64.to_le_bytes());r.extend(data.to_le_bytes());
    r.extend(refs.to_le_bytes());r.extend(1u32.to_le_bytes());r.extend(path);r
}
#[test]
fn clone_data_once_resource_per_inode(){
    let mut t=Tree::new("root".into());
    for r in [record("A",0,1,0,1,0),record("B",0,1,0,2,0),
              cloned("a",1,30,104,100,2),cloned("b",2,40,108,100,2),
              cloned("second",1,30,104,100,2)]{assert!(t.apply(&r));}
    t.project();
    assert_eq!((t.size(0),t.size(1),t.size(2),t.size(COMMON),t.size(COMMON|1)),(112,4,8,100,4));
    assert_eq!(t.snapshot(COMMON,0,NONE,1,0).info.count,1);
    let f=t.snapshot(COMMON|3,0,NONE,1,0);
    assert_eq!((f.info.count,f.info.size,f.info.parent,f.rows[0].kind),(3,100,COMMON,15));
    assert_eq!(t.logical,316);
    assert!(t.detach(3,None,true));t.project();
    assert_eq!((t.size(0),t.size(1),t.size(2),t.size(COMMON)),(112,4,8,100));
    assert!(t.detach(2,None,true));t.project();
    assert_eq!((t.size(0),t.size(1),t.size(COMMON),t.size(5)),(104,104,0,104));
}
#[test]
fn clone_reject_inconsistent_and_split_on_edit(){
    let mut t=Tree::new("root".into());
    assert!(t.apply(&cloned("a",0,1,100,100,2)));
    assert!(t.apply(&cloned("b",0,2,100,96,2)));
    t.project();assert_eq!(t.size(0),200);
    let listing=|b|ReadDir{id:0,branch:false,key:[0;4],rel:vec![],data:[cloned("a",0,1,100,100,2),b].concat(),code:0};
    assert!(t.reconcile(vec![listing(cloned("b",0,2,100,100,2))]).unwrap().0);
    t.project();assert_eq!(t.size(0),100);
    assert!(t.reconcile(vec![listing(record("b",0,0,100,2,0))]).unwrap().0);
    t.project();assert_eq!(t.size(0),200);
    assert_eq!(t.resolve_view(COMMON|1),1);
    assert!(!t.apply(&record("x",0,256,100,12,0)));
}
#[test]
fn clone_across_moved_folder_rehomes_common_data(){
    let mut t=Tree::new("root".into());
    for r in [record("A",0,1,0,1,0),record("B",0,1,0,2,0),
              cloned("x",1,10,64,64,2),cloned("y",2,20,64,64,2)]{assert!(t.apply(&r));}
    t.project();assert_eq!(t.size(COMMON),64);
    assert!(t.detach(2,Some((1,native("inside"))),true));t.project();
    assert_eq!((t.size(0),t.size(1),t.size(2),t.size(COMMON|1),t.size(COMMON)),(64,64,0,64,0));
}
