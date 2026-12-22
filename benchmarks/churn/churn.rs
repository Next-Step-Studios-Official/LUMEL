struct Rec { text: String, _n: i64 }
fn main() {
    let mut total: i64 = 0;
    for i in 1..=20000 {
        let s = format!("prefix-{}-suffix", i);
        let r = Rec { text: s, _n: i };
        let t = format!("{}!", r.text);
        total += t.len() as i64;
        std::hint::black_box(&t);
    }
    println!("{}", total);
}
