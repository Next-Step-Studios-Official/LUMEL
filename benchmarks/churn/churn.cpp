#include <cstdio>
#include <string>
struct Rec { std::string text; long long n; };
int main() {
    long long total = 0;
    for (int i = 1; i <= 20000; i++) {
        std::string s = "prefix-" + std::to_string(i) + "-suffix";
        Rec r{ s, i };
        std::string t = r.text + "!";
        total += (long long)t.size();
    }
    printf("%lld\n", total);
    return 0;
}
