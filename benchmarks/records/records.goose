struct Point { x: f64, y: f64 }
fn main() {
    var pts: Point[>..] = [];
    for i in 20000 {
        pts.push(Point { x: i as f64, y: (i + 1) as f64 });
    }
    var total: f64 = 0.0;
    for p in pts {
        total += p.x + p.y;
    }
    print(total as i64);
}
