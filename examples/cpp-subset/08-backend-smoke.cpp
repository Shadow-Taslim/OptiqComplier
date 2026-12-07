#include <iostream>

int seed = initialSeed();
int fixed = 0;

int initialSeed() {
    return 40;
}

int add(int first, int second, int third, int fourth, int fifth, int sixth) {
    return first + second + third + fourth + fifth + sixth;
}

double scale(float factor) {
    return factor * 2.0;
}

int main() {
    int answer = add(seed, 1, 0, 0, 0, 2 + fixed) + -9 / 3 + 8 % 3;
    int count = 0;
    while (count < 1) {
        answer += count;
        count++;
    }
    float fraction = 1.5f;
    double total = scale(fraction) - 1.25;
    if (answer == 42 && total > 1.0) {
        std::cout << "answer=" << answer << ":" << total;
    }
    return answer;
}
