use std::cell::RefCell;
use std::rc::Rc;
struct Node { id: u64, other: Option<Rc<RefCell<Node>>> }
fn main() {
    let mut checksum: u64 = 0;
    for i in 0..100000u64 {
        let a = std::hint::black_box(Rc::new(RefCell::new(Node { id: i, other: None })));
        let b = std::hint::black_box(Rc::new(RefCell::new(Node { id: i + 1, other: None })));
        a.borrow_mut().other = Some(b.clone());
        b.borrow_mut().other = Some(a.clone());
        checksum += a.borrow().id + b.borrow().id;
    }
    println!("{}", checksum);
}
