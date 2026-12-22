import std;
fn main() {
    var total: i64 = 0;
    for i in 1..20001 {
        var s: u8[>..] = [];
        format(s, "prefix-", i, "-suffix");
        var t = str(s, "!");
        total += t.len as i64;
    }
    print(total);
}
