fn main() {
    let n = 20000000;
    var state: f64 = 12345.0;
    var j: f64 = 12345.0;
    var total: f64 = 0.0;
    for i in n {
        j += 1.0;
        if j > 100000.0 { j = 1.0; }
        state *= 2.0;
        if state >= 1000000000.0 { state -= 1000000000.0; }
        state += j;
        if state >= 1000000000.0 { state -= 1000000000.0; }
        total += state;
        if total >= 1000000000000.0 { total -= 1000000000000.0; }
    }
    print(total as i64);
}
