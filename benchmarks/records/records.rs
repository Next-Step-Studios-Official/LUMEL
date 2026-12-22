struct Point { x: f64, y: f64 }
fn main() {
    let mut pts: Vec<Point> = Vec::with_capacity(20000);
    for i in 0..20000 {
        pts.push(Point { x: i as f64, y: (i + 1) as f64 });
    }
    let mut total: f64 = 0.0;
    for p in &pts {
        total += p.x + p.y;
    }
    println!("{}", total as i64);
}
