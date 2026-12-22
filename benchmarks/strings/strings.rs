fn main() {
    let mut parts: Vec<String> = Vec::with_capacity(20000);
    for i in 1..=20000 {
        parts.push(format!("item-{}-value", i));
    }
    let joined = parts.join(",");
    println!("{}", joined.len());
}
