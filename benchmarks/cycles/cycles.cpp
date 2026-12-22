#include <cstdio>
#include <cstdint>
#include <memory>
struct Node { uint64_t id; std::shared_ptr<Node> other; };
int main() {
    uint64_t checksum = 0;
    for (uint64_t i = 0; i < 100000; i++) {
        auto a = std::make_shared<Node>();
        auto b = std::make_shared<Node>();
        a->id = i; b->id = i + 1;
        a->other = b;
        b->other = a;
        checksum += a->id + b->id;
    }
    printf("%llu\n", (unsigned long long)checksum);
    return 0;
}
