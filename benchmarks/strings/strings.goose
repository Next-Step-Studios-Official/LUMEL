import std;

fn main() {
    var parts: u8[][>..] = [];
    for i in 1..20001 {
        parts.push(str("item-", i, "-value"));
    }
    var joined: u8[>..] = [];
    join(joined, parts, ",");
    print(joined.len);
}
