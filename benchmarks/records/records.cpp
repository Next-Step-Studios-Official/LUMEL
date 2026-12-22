#include <cstdio>
#include <vector>
struct Point { double x, y; };
int main() {
    std::vector<Point> pts;
    pts.reserve(20000);
    for (int i = 0; i < 20000; i++) pts.push_back(Point{ (double)i, (double)(i + 1) });
    double total = 0.0;
    for (const Point& p : pts) total += p.x + p.y;
    printf("%.0f\n", total);
    return 0;
}
