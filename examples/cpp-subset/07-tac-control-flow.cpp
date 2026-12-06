int twice(int value) {
    return value * 2;
}

int main() {
    int sum = 0;
    for (int i = 0; i < 5; i++) {
        if (i == 3) continue;
        sum += twice(i);
    }
    while (sum > 0) {
        sum--;
        if (sum == 4) break;
    }
    do {
        sum = sum + 1;
    } while (sum < 5);
    return sum;
}
