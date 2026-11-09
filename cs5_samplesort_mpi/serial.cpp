#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>

uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

int main(int argc, char *argv[]) {
    size_t N = 100000000;
    if (argc > 1) N = atol(argv[1]);

    std::vector<uint32_t> arr(N);
    uint32_t seed = 1337;
    for (size_t i = 0; i < N; i++) {
        arr[i] = xorshift32(&seed);
    }

    auto t_start = std::chrono::high_resolution_clock::now();
    std::sort(arr.begin(), arr.end());
    auto t_end = std::chrono::high_resolution_clock::now();

    double elapsed = std::chrono::duration<double>(t_end - t_start).count();
    std::cout << "CS5_SERIAL,N=" << N << ",time=" << elapsed << std::endl;
    return 0;
}
