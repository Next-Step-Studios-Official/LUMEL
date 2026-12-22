#include <cstdio>
int main() {
    double n = 20000000.0;
    double state = 12345.0;
    double j = 12345.0;
    double total = 0.0;
    for (double i = 1.0; i <= n; i += 1.0) {
        j += 1.0;
        if (j > 100000.0) j = 1.0;
        state *= 2.0;
        if (state >= 1000000000.0) state -= 1000000000.0;
        state += j;
        if (state >= 1000000000.0) state -= 1000000000.0;
        total += state;
        if (total >= 1000000000000.0) total -= 1000000000000.0;
    }
    printf("%.0f\n", total);
    return 0;
}
