#include <cstdio>
#include <string>
#include <vector>
int main() {
    std::vector<std::string> parts;
    parts.reserve(20000);
    for (int i = 1; i <= 20000; i++) {
        parts.push_back("item-" + std::to_string(i) + "-value");
    }
    std::string joined;
    for (size_t i = 0; i < parts.size(); i++) {
        if (i) joined.push_back(',');
        joined += parts[i];
    }
    printf("%zu\n", joined.size());
    return 0;
}
