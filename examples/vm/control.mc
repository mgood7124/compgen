int main() {
    int total = 0;
    int done = 0;
    while (done == 0) {
        total = total + 7;
        done = done + 1;
    }
    if (total == 7) {
        return total * 6;
    } else {
        return 1;
    }
}
