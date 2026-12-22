fn main() {
    let n: u64 = 20_000_000;
    let mut state: f64 = 12345.0;
    let mut j: f64 = 12345.0;
    let mut total: f64 = 0.0;
    let mut i: f64 = 1.0;
    while i <= n as f64 {
        j += 1.0;
        if j > 100000.0 { j = 1.0; }
        state *= 2.0;
        if state >= 1000000000.0 { state -= 1000000000.0; }
        state += j;
        if state >= 1000000000.0 { state -= 1000000000.0; }
        total += state;
        if total >= 1000000000000.0 { total -= 1000000000000.0; }
        i += 1.0;
    }
    println!("{}", total as i64);
}
