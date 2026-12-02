#include <iostream>
using namespace std;

int globalValue = 10;
int add(int a, int b);

int add(int a, int b) {
    return a + b;
}

int main() {
    int x = globalValue;
    double total = x;

    {
        int x = 20;
        total += x;
    }

    for (int i = 0; i < 4; i++) {
        if (i == 1) {
            continue;
        }
        if (i == 2) {
            break;
        }
        total += i;
    }

    std::cout << "Result: " << total << std::endl;
    return add(x, 2);
}
